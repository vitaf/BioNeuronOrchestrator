// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_agent_executor.cpp — юнит-тесты агента: buildDaemonArgs, collectMetrics, метрики.
#define AGENT_TEST_FRIEND
#include <catch2/catch_test_macros.hpp>
#include "../agent/agent_executor.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>

// Friend struct для доступа к приватным методам
struct AgentExecutorTest {
    static std::string buildDaemonArgs(AgentExecutor& e, uint32_t tid, const std::string& p,
                                        const std::string& j, uint32_t ticks) {
        return e.buildDaemonArgs(tid, p, j, ticks);
    }
    static std::string collectMetrics(AgentExecutor& e, const std::string& path) {
        return e.collectMetrics(path);
    }
};

static void writeFile(const char* path, const void* data, size_t len) {
    FILE* f = fopen(path, "wb");
    REQUIRE(f != nullptr);
    fwrite(data, 1, len, f);
    fclose(f);
}

// ── buildDaemonArgs ──────────────────────────────────────────────────────

TEST_CASE("buildDaemonArgs basic", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string args = AgentExecutorTest::buildDaemonArgs(exec,42, "/tmp/test.bion",
                                             "{}", 1000);
    REQUIRE(args.find("--load-bion /tmp/test.bion") != std::string::npos);
    REQUIRE(args.find("--ticks 1000") != std::string::npos);
    REQUIRE(args.find("--task-id 42") != std::string::npos);
}

TEST_CASE("buildDaemonArgs with seed", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string args = AgentExecutorTest::buildDaemonArgs(exec,1, "/tmp/net.bion",
                                             "{\"seed\":42}", 500);
    REQUIRE(args.find("--seed 42") != std::string::npos);
}

TEST_CASE("buildDaemonArgs without seed", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string args = AgentExecutorTest::buildDaemonArgs(exec,1, "/tmp/net.bion",
                                             "{\"duration\":100}", 500);
    // Без seed не должно быть --seed флага
    REQUIRE(args.find("--seed") == std::string::npos);
}

TEST_CASE("buildDaemonArgs with seed and spaces", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string args = AgentExecutorTest::buildDaemonArgs(exec,1, "/tmp/net.bion",
                                             "{ \"seed\" :  999 }", 100);
    REQUIRE(args.find("--seed 999") != std::string::npos);
}

TEST_CASE("buildDaemonArgs empty params", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string args = AgentExecutorTest::buildDaemonArgs(exec,1, "/tmp/net.bion",
                                             "", 100);
    REQUIRE(args.find("--load-bion") != std::string::npos);
    REQUIRE(args.find("--seed") == std::string::npos);
}

TEST_CASE("buildDaemonArgs seed with comma", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string args = AgentExecutorTest::buildDaemonArgs(exec,1, "/tmp/net.bion",
                                             "{\"seed\":77,\"other\":1}", 100);
    REQUIRE(args.find("--seed 77") != std::string::npos);
}

// ── collectMetrics ───────────────────────────────────────────────────────

TEST_CASE("collectMetrics valid BEXP v1", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    // BEXP v1: сигнатура "BEXP" + version:u32=1
    uint8_t bexp[8] = {'B','E','X','P', 1,0,0,0};
    writeFile("/tmp/test_agent_metrics.bexp", bexp, 8);

    std::string json = AgentExecutorTest::collectMetrics(exec,"/tmp/test_agent_metrics.bexp");
    REQUIRE(json.find("\"format\":\"bexp_v1\"") != std::string::npos);
    REQUIRE(json.find("\"file\":\"/tmp/test_agent_metrics.bexp\"") != std::string::npos);
    REQUIRE(json.find("\"size_bytes\":8") != std::string::npos);
    unlink("/tmp/test_agent_metrics.bexp");
}

TEST_CASE("collectMetrics nonexistent file", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    std::string json = AgentExecutorTest::collectMetrics(exec,"/tmp/nonexistent_agent_test.bexp");
    REQUIRE(json.find("\"error\"") != std::string::npos);
}

TEST_CASE("collectMetrics empty file", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    writeFile("/tmp/test_agent_empty.bexp", "", 0);

    std::string json = AgentExecutorTest::collectMetrics(exec,"/tmp/test_agent_empty.bexp");
    // Должен вернуть валидный JSON (возможно с неполными данными)
    REQUIRE(!json.empty());
    REQUIRE(json.front() == '{');
    unlink("/tmp/test_agent_empty.bexp");
}

// ── isRunning / kill ─────────────────────────────────────────────────────

TEST_CASE("isRunning returns false when no process", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    REQUIRE(exec.isRunning() == false);
}

TEST_CASE("kill does not crash when no process", "[agent][executor]") {
    AgentExecutor exec("/usr/bin/true", "/dev/null");
    exec.kill(); // не должен крашиться
    SUCCEED();
}

// ── Системные метрики ────────────────────────────────────────────────────

TEST_CASE("getCpuLoad returns value", "[agent][metrics]") {
    float load = AgentExecutor::getCpuLoad();
    REQUIRE(load >= 0.0f);
}

TEST_CASE("getMemUsed returns value", "[agent][metrics]") {
    uint64_t mem = AgentExecutor::getMemUsed();
    REQUIRE(mem >= 0);
}

TEST_CASE("getGpuLoad returns value", "[agent][metrics]") {
    float gpu = AgentExecutor::getGpuLoad();
    REQUIRE(gpu >= 0.0f);
}
