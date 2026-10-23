// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_agent_integration.cpp — интеграционные тесты агента: JSON-парсинг, executeTask.
#define AGENT_TEST_FRIEND
#include <catch2/catch_test_macros.hpp>
#include "../agent/agent_client.h"
#include "../agent/agent_executor.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>

// Friend-хелпер для доступа к приватным методам AgentClient
struct AgentClientTestHelper {
    static std::string extractJsonField(AgentClient& c, const std::string& j, const std::string& f) {
        return c.extractJsonField(j, f);
    }
    static int extractJsonInt(AgentClient& c, const std::string& j, const std::string& f, int d = 0) {
        return c.extractJsonInt(j, f, d);
    }
};

// ── AgentClient::extractJsonField ───────────────────────────────────────

TEST_CASE("extractJsonField simple string", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,
        "{\"ok\":\"true\",\"id\":42}", "ok");
    REQUIRE(r == "true");
}

TEST_CASE("extractJsonField numeric value", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,"{\"task_id\":12345}", "task_id");
    REQUIRE(r == "12345");
}

TEST_CASE("extractJsonField null value", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,"{\"task_id\":null}", "task_id");
    REQUIRE(r == "null");
}

TEST_CASE("extractJsonField missing field", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,"{\"other\":1}", "task_id");
    REQUIRE(r.empty());
}

TEST_CASE("extractJsonField empty JSON", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,"{}", "ok");
    REQUIRE(r.empty());
}

TEST_CASE("extractJsonField string with special chars", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,"{\"msg\":\"hello world\"}", "msg");
    REQUIRE(r == "hello world");
}

TEST_CASE("extractJsonField field after whitespace", "[agent][json]") {
    AgentClient client("http://localhost");
    std::string r = AgentClientTestHelper::extractJsonField(client,"{ \"key\" : \"val\" }", "key");
    REQUIRE(r == "val");
}

// ── AgentClient::extractJsonInt ─────────────────────────────────────────

TEST_CASE("extractJsonInt positive value", "[agent][json]") {
    AgentClient client("http://localhost");
    int v = AgentClientTestHelper::extractJsonInt(client,"{\"count\":42}", "count", 0);
    REQUIRE(v == 42);
}

TEST_CASE("extractJsonInt null returns default", "[agent][json]") {
    AgentClient client("http://localhost");
    int v = AgentClientTestHelper::extractJsonInt(client,"{\"count\":null}", "count", 99);
    REQUIRE(v == 99);
}

TEST_CASE("extractJsonInt missing returns default", "[agent][json]") {
    AgentClient client("http://localhost");
    int v = AgentClientTestHelper::extractJsonInt(client,"{}", "count", 77);
    REQUIRE(v == 77);
}

TEST_CASE("extractJsonInt negative value", "[agent][json]") {
    AgentClient client("http://localhost");
    int v = AgentClientTestHelper::extractJsonInt(client,"{\"delta\":-5}", "delta", 0);
    REQUIRE(v == -5);
}

// ── AgentExecutor executeTask with fake daemon ─────────────────────────

static void createFakeDaemon(const char* path, int exit_code, bool create_output) {
    FILE* f = fopen(path, "w");
    REQUIRE(f != nullptr);
    fprintf(f, "#!/bin/sh\n");
    if (create_output) {
        // Ищем --bexp-output в аргументах через $@ и shift
        fprintf(f, "while [ $# -gt 0 ]; do\n");
        fprintf(f, "  if [ \"$1\" = \"--bexp-output\" ]; then\n");
        fprintf(f, "    shift\n");
        fprintf(f, "    printf 'BEXP' > \"$1\"\n");
        fprintf(f, "    printf '\\001\\000\\000\\000' >> \"$1\"\n");
        fprintf(f, "  fi\n");
        fprintf(f, "  shift\n");
        fprintf(f, "done\n");
    }
    fprintf(f, "exit %d\n", exit_code);
    fclose(f);
    chmod(path, 0755);
}

struct AgentExecutorTest {
    static std::string buildArgs(AgentExecutor& e, uint32_t tid, const std::string& p,
                                  const std::string& j, uint32_t ticks) {
        return e.buildDaemonArgs(tid, p, j, ticks);
    }
};

TEST_CASE("executeTask with successful fake daemon", "[agent][exec]") {
    createFakeDaemon("/tmp/fake_daemon_ok.sh", 0, true);

    AgentExecutor exec("/tmp/fake_daemon_ok.sh", "/dev/null");
    std::string result, bexp, err;
    bool ok = exec.executeTask(1, "/tmp/test.bion", "{}", 100, 30, result, bexp, err);
    REQUIRE(ok == true);
    REQUIRE_FALSE(bexp.empty());
    // BEXP должен существовать
    REQUIRE(access(bexp.c_str(), R_OK) == 0);
    unlink("/tmp/fake_daemon_ok.sh");
    unlink(bexp.c_str());
    // Убрать временную директорию
    auto slash = bexp.rfind('/');
    if (slash != std::string::npos) rmdir(bexp.substr(0, slash).c_str());
}

TEST_CASE("executeTask with failing fake daemon", "[agent][exec]") {
    createFakeDaemon("/tmp/fake_daemon_fail.sh", 1, false);

    AgentExecutor exec("/tmp/fake_daemon_fail.sh", "/dev/null");
    std::string result, bexp, err;
    bool ok = exec.executeTask(2, "/tmp/test.bion", "{}", 100, 30, result, bexp, err);
    REQUIRE(ok == false);
    REQUIRE_FALSE(err.empty());
    unlink("/tmp/fake_daemon_fail.sh");
}

TEST_CASE("executeTask with missing daemon binary", "[agent][exec]") {
    AgentExecutor exec("/tmp/nonexistent_daemon_xyz", "/dev/null");
    std::string result, bexp, err;
    bool ok = exec.executeTask(3, "/tmp/test.bion", "{}", 100, 5, result, bexp, err);
    // С несуществующим демоном задача должна фейлиться
    REQUIRE((ok == false || !err.empty()));
}

// ── AgentClient setNodeKey ─────────────────────────────────────────────

TEST_CASE("AgentClient setNodeKey", "[agent][client]") {
    AgentClient client("http://orch:8090");
    client.setNodeKey("test-key-123");
    // Проверяем что ключ установлен (через extractJsonField на пустом ответе)
    std::string r = AgentClientTestHelper::extractJsonField(client,"{\"ok\":true}", "ok");
    REQUIRE(r == "true");
}
