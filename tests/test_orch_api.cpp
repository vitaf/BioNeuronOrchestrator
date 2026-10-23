// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orch_api.cpp — тесты REST API оркестратора (все 6 эндпоинтов + routing + auth).
#include <catch2/catch_test_macros.hpp>
#include "../src/orchestrator_api.h"
#include "../src/mock_database.h"
#include "../src/orchestrator_queue.h"
#include "../src/orchestrator_crypto.h"
#include "../common/orch_protocol.h"
#include "../common/orch_types.h"
#include <cstring>

// ── Fixture ──────────────────────────────────────────────────────────────
struct APIFixture {
    MockDatabase db;
    OrchestratorQueue queue;
    OrchestratorCrypto crypto;
    OrchestratorAPI api;

    APIFixture() : queue(db, 100), api(db, queue, crypto) {
        db.connect("", "", "", "");
        crypto.init("/tmp/test_orch_api");
    }

    std::string call(const std::string& method, const std::string& path,
                     const std::string& body = "",
                     const std::string& auth = "") {
        int status = 0;
        std::string ct;
        return api.handleRequest(method, path, body, auth, status, ct);
    }

    int callStatus(const std::string& method, const std::string& path,
                   const std::string& body = "",
                   const std::string& auth = "") {
        int status = 0;
        std::string ct;
        api.handleRequest(method, path, body, auth, status, ct);
        return status;
    }

    std::string registerNode(const char* key, const char* host = "testhost",
                              int type = 1, int gpus = 1) {
        char body[512];
        snprintf(body, sizeof(body),
            "{\"node_key\":\"%s\",\"hostname\":\"%s\",\"node_type\":%d,\"gpu_count\":%d}",
            key, host, type, gpus);
        return call("POST", "/api/v1/node/register", body);
    }
};

// ── jsonOk / jsonError ──────────────────────────────────────────────────

TEST_CASE("jsonOk produces valid JSON", "[api][helpers]") {
    auto r = OrchestratorAPI::jsonOk("\"field\":42");
    REQUIRE(r.find("\"ok\":true") != std::string::npos);
    REQUIRE(r.find("\"field\":42") != std::string::npos);
}

TEST_CASE("jsonError produces valid JSON", "[api][helpers]") {
    auto r = OrchestratorAPI::jsonError(5, "test error");
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
    REQUIRE(r.find("\"error_code\":5") != std::string::npos);
}

// ── Routing ─────────────────────────────────────────────────────────────

TEST_CASE("Unknown path returns 404", "[api][routing]") {
    APIFixture f;
    auto r1 = f.call("GET", "/nonexistent");
    REQUIRE(r1.find("\"ok\":false") != std::string::npos);

    auto r2 = f.call("POST", "/api/v2/whatever");
    REQUIRE(r2.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("Dashboard returns HTML", "[api][routing]") {
    APIFixture f;
    int status = 0; std::string ct;
    auto html = f.api.handleRequest("GET", "/", "", "", status, ct);
    REQUIRE(status == 200);
    REQUIRE(html.find("MindCopy Orchestrator") != std::string::npos);
}

// ── Node Register ───────────────────────────────────────────────────────

TEST_CASE("register valid user node", "[api][register]") {
    APIFixture f;
    auto resp = f.registerNode(
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    REQUIRE(resp.find("\"ok\":true") != std::string::npos);
    REQUIRE(resp.find("\"node_id\":") != std::string::npos);
}

TEST_CASE("register valid server node", "[api][register]") {
    APIFixture f;
    auto resp = f.registerNode(
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaabbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
        "server1", 0, 4);
    REQUIRE(resp.find("\"ok\":true") != std::string::npos);
}

TEST_CASE("register with short node_key fails", "[api][register]") {
    APIFixture f;
    auto resp = f.registerNode("short");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("register with non-hex node_key fails", "[api][register]") {
    APIFixture f;
    auto resp = f.registerNode(
        "gggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggggg");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("register with empty hostname fails", "[api][register]") {
    APIFixture f;
    int status = 0; std::string ct;
    auto resp = f.api.handleRequest("POST", "/api/v1/node/register",
        "{\"node_key\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}",
        "", status, ct);
    REQUIRE(status == 400);
}

TEST_CASE("register with invalid node_type fails", "[api][register]") {
    APIFixture f;
    auto resp = f.registerNode(
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "host", 99, 1);
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("register with negative gpu_count fails", "[api][register]") {
    APIFixture f;
    auto resp = f.registerNode(
        "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "host", 1, -5);
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

// ── Task Claim ──────────────────────────────────────────────────────────

TEST_CASE("claim requires auth", "[api][claim]") {
    APIFixture f;
    REQUIRE(f.call("POST", "/api/v1/task/claim").find("\"ok\":false") != std::string::npos);
}

TEST_CASE("claim with no tasks returns null", "[api][claim]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    f.registerNode(key);
    auto resp = f.call("POST", "/api/v1/task/claim", "",
                        "Bearer " + std::string(key));
    REQUIRE(resp.find("\"task_id\":null") != std::string::npos);
}

TEST_CASE("claim with invalid Bearer token fails", "[api][claim]") {
    APIFixture f;
    auto resp = f.call("POST", "/api/v1/task/claim", "", "Bearer badkey");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

// ── Task Result ─────────────────────────────────────────────────────────

TEST_CASE("result with missing task_id fails", "[api][result]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    f.registerNode(key);
    auto resp = f.call("POST", "/api/v1/task/result", "{}",
                        "Bearer " + std::string(key));
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("result with task_id=0 fails", "[api][result]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    f.registerNode(key);
    auto resp = f.call("POST", "/api/v1/task/result",
                        "{\"task_id\":0,\"status\":3}",
                        "Bearer " + std::string(key));
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("result with invalid status fails", "[api][result]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    f.registerNode(key);
    auto resp = f.call("POST", "/api/v1/task/result",
                        "{\"task_id\":1,\"status\":99}",
                        "Bearer " + std::string(key));
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

// ── Heartbeat ───────────────────────────────────────────────────────────

TEST_CASE("heartbeat requires auth", "[api][heartbeat]") {
    APIFixture f;
    auto resp = f.call("POST", "/api/v1/task/heartbeat");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("heartbeat returns pending count", "[api][heartbeat]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    f.registerNode(key);
    auto resp = f.call("POST", "/api/v1/task/heartbeat", "{}",
                        "Bearer " + std::string(key));
    REQUIRE(resp.find("\"ok\":true") != std::string::npos);
    REQUIRE(resp.find("\"pending_tasks\":") != std::string::npos);
}

// ── Task Status ─────────────────────────────────────────────────────────

TEST_CASE("task status requires auth", "[api][status]") {
    APIFixture f;
    auto resp = f.call("GET", "/api/v1/task/status/1");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("task status for unknown id returns error", "[api][status]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    f.registerNode(key);
    auto resp = f.call("GET", "/api/v1/task/status/99999",
                       "", "Bearer " + std::string(key));
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

// ── Auth edge cases ─────────────────────────────────────────────────────

TEST_CASE("auth with Basic scheme fails", "[api][auth]") {
    APIFixture f;
    auto resp = f.call("POST", "/api/v1/task/claim", "",
            "Basic dGVzdDpwYXNz");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("auth with empty Bearer token fails", "[api][auth]") {
    APIFixture f;
    auto resp = f.call("POST", "/api/v1/task/claim", "", "Bearer ");
    REQUIRE(resp.find("\"ok\":false") != std::string::npos);
}

// ── Full task lifecycle ─────────────────────────────────────────────────

TEST_CASE("full task lifecycle: register→enqueue→claim→complete", "[api][e2e]") {
    APIFixture f;
    auto key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    std::string auth = "Bearer " + std::string(key);

    // Register
    auto reg = f.registerNode(key);
    REQUIRE(reg.find("\"ok\":true") != std::string::npos);

    // Enqueue task
    orch::TaskParams params;
    params.task_type = orch::JOB_PARAMETER_SWEEP;
    params.priority = 5; params.redundancy = 1; params.timeout_s = 3600;
    uint32_t tid = 0;
    REQUIRE(f.queue.enqueue(params, "{\"seed\":1}", "http://ex.com/a.bion", 0, tid));
    REQUIRE(tid > 0);

    // Claim
    auto claim = f.call("POST", "/api/v1/task/claim", "", auth);
    REQUIRE(claim.find("\"ok\":true") != std::string::npos);
    REQUIRE(claim.find("\"task_id\":" + std::to_string(tid)) != std::string::npos);

    // Submit result
    char result_body[256];
    snprintf(result_body, sizeof(result_body),
        "{\"task_id\":%u,\"status\":%d,\"result_data\":\"{}\"}", tid, orch::TASK_DONE);
    auto result = f.call("POST", "/api/v1/task/result", result_body, auth);
    REQUIRE(result.find("\"ok\":true") != std::string::npos);

    // Check status
    auto status = f.call("GET", "/api/v1/task/status/" + std::to_string(tid), "", auth);
    REQUIRE(status.find("\"ok\":true") != std::string::npos);
}
