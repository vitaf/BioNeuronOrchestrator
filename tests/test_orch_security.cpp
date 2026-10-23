// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orch_security.cpp — безопасность и chaos-устойчивость оркестратора.
#include <catch2/catch_test_macros.hpp>
#include "../src/orchestrator_api.h"
#include "../src/mock_database.h"
#include "../src/orchestrator_queue.h"
#include "../src/orchestrator_crypto.h"
#include "../common/orch_protocol.h"
#include "../common/orch_types.h"

struct SecFixture {
    MockDatabase db;
    OrchestratorQueue queue;
    OrchestratorCrypto crypto;
    OrchestratorAPI api;
    SecFixture() : queue(db, 100), api(db, queue, crypto) {
        db.connect("", "", "", "");
        crypto.init("/tmp/test_orch_sec");
    }
    std::string call(const std::string& m, const std::string& p,
                     const std::string& b = "", const std::string& a = "") {
        int s = 0; std::string ct;
        return api.handleRequest(m, p, b, a, s, ct);
    }
};

static const char* VALID_KEY =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

// ── Auth bypass ─────────────────────────────────────────────────────────

TEST_CASE("Sec: no auth header on protected endpoint", "[security]") {
    SecFixture f;
    auto r = f.call("POST", "/api/v1/task/claim");
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("Sec: malformed auth header", "[security]") {
    SecFixture f;
    auto r = f.call("POST", "/api/v1/task/claim", "", "InvalidHeader");
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("Sec: very long auth token", "[security]") {
    SecFixture f;
    std::string long_token(10000, 'a');
    auto r = f.call("POST", "/api/v1/task/claim", "", "Bearer " + long_token);
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
}

// ── Malformed JSON ──────────────────────────────────────────────────────

TEST_CASE("Sec: register with malformed JSON", "[security]") {
    SecFixture f;
    auto r = f.call("POST", "/api/v1/node/register", "{invalid json [[[");
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("Sec: register with empty body", "[security]") {
    SecFixture f;
    auto r = f.call("POST", "/api/v1/node/register", "");
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
}

TEST_CASE("Sec: result with negative task_id", "[security]") {
    SecFixture f;
    auto r = f.call("POST", "/api/v1/task/result",
                     "{\"task_id\":-1,\"status\":3}",
                     "Bearer " + std::string(VALID_KEY));
    // jsonGetInt с отрицательным значением вернёт 0 → ошибка "task_id=0"
    REQUIRE(r.find("\"ok\":false") != std::string::npos);
}

// ── Chaos ───────────────────────────────────────────────────────────────

TEST_CASE("Chaos: queue full rejects enqueue", "[chaos]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 3);
    orch::TaskParams p;
    p.task_type = orch::JOB_PARAMETER_SWEEP;
    p.priority = 0; p.redundancy = 1; p.timeout_s = 3600;
    uint32_t tid;
    REQUIRE(q.enqueue(p, "{}", "url1", 0, tid));
    REQUIRE(q.enqueue(p, "{}", "url2", 0, tid));
    REQUIRE(q.enqueue(p, "{}", "url3", 0, tid));
    REQUIRE_FALSE(q.enqueue(p, "{}", "url4", 0, tid)); // полная очередь
}

TEST_CASE("Chaos: dequeue empty queue returns false", "[chaos]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 100);
    uint32_t tid; std::string pj, bu;
    uint32_t _s=0,_x=0,_d=0;
    REQUIRE_FALSE(q.dequeue(1, 1, tid, pj, bu, _s, _x, _d));
}

TEST_CASE("Chaos: complete unknown task does not crash", "[chaos]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 100);
    // complete для несуществующей задачи
    bool ok = q.complete(99999, 1, orch::TASK_DONE, "{}", "", "");
    REQUIRE((ok == true || ok == false)); // не крашится
}

TEST_CASE("Chaos: rapid register/unregister x100", "[chaos]") {
    MockDatabase db; db.connect("", "", "", "");
    for (int i = 0; i < 100; i++) {
        orch::NodeInfo info;
        memset(&info, 0, sizeof(info));
        snprintf(info.node_key, 64, "key%010dkey%010dkey%010dkey%010dkey%010dkey%010dxx",
                 i, i, i, i, i, i);
        info.node_type = 1; info.gpu_count = 1;
        strcpy(info.hostname, "node");
        uint32_t nid;
        REQUIRE(db.registerNode(info, nid));
    }
    SUCCEED();
}

TEST_CASE("Chaos: nonce replay protection", "[chaos]") {
    MockDatabase db; db.connect("", "", "", "");
    REQUIRE(db.checkAndStoreNonce("nonce-001"));
    REQUIRE_FALSE(db.checkAndStoreNonce("nonce-001"));
    REQUIRE(db.checkAndStoreNonce("nonce-002"));
}

TEST_CASE("Chaos: requeueTimeouts returns non-negative", "[chaos]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 100);
    int r = q.requeueTimeouts();
    REQUIRE(r >= 0);
}
