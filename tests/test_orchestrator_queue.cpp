// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orchestrator_queue.cpp — тесты очереди задач оркестратора
// Использует MockDatabase для юнит-тестов без MySQL
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include "../src/orchestrator_queue.h"
#include "../src/mock_database.h"
#include "../common/orch_protocol.h"
#include "../common/orch_types.h"

TEST_CASE("QueuedTask priority ordering", "[queue][unit]") {
    QueuedTask low_prio;
    low_prio.task_id = 1;
    low_prio.priority = 0;
    low_prio.created_at = 1000;

    QueuedTask high_prio;
    high_prio.task_id = 2;
    high_prio.priority = 10;
    high_prio.created_at = 2000;

    REQUIRE((high_prio < low_prio) == false);
    REQUIRE((low_prio < high_prio) == true);
}

TEST_CASE("QueuedTask same priority time ordering", "[queue][unit]") {
    QueuedTask older;
    older.task_id = 1;
    older.priority = 5;
    older.created_at = 1000;

    QueuedTask newer;
    newer.task_id = 2;
    newer.priority = 5;
    newer.created_at = 2000;

    REQUIRE((newer < older) == true);
}

TEST_CASE("MockDatabase register and lookup node", "[mock][unit]") {
    MockDatabase db;
    db.connect("", "", "", "");

    orch::NodeInfo info;
    strncpy(info.node_key, "test-key-001", sizeof(info.node_key) - 1);
    info.node_type = 1;
    strncpy(info.hostname, "node1", sizeof(info.hostname) - 1);
    info.gpu_count = 1;

    uint32_t node_id = 0;
    REQUIRE(db.registerNode(info, node_id) == true);
    REQUIRE(node_id > 0);

    uint32_t lookup_id = 0;
    uint8_t lookup_type = 0;
    REQUIRE(db.getNodeByKey("test-key-001", lookup_id, lookup_type) == true);
    REQUIRE(lookup_id == node_id);
    REQUIRE(lookup_type == 1);

    REQUIRE(db.getNodeByKey("nonexistent", lookup_id, lookup_type) == false);
}

TEST_CASE("MockDatabase task lifecycle", "[mock][unit]") {
    MockDatabase db;
    db.connect("", "", "", "");

    orch::TaskParams params;
    params.task_type = orch::JOB_PARAMETER_SWEEP;
    params.priority = 5;
    params.redundancy = 1;
    params.timeout_s = 3600;

    uint32_t task_id = 0;
    REQUIRE(db.createTask(params, "{\"seed\":42}", "http://example.com/net.bion", 0, task_id) == true);
    REQUIRE(task_id == 1);

    uint32_t pending = 0;
    REQUIRE(db.getPendingTaskCount(pending) == true);
    REQUIRE(pending == 1);

    uint32_t claimed_id = 0;
    std::string params_json, bion_url;
    REQUIRE(db.claimNextTask(1, 1, claimed_id, params_json, bion_url) == true);
    REQUIRE(claimed_id == task_id);

    REQUIRE(db.submitResult(task_id, 1, orch::TASK_DONE, "{\"result\":true}", "", "") == true);

    db.getPendingTaskCount(pending);
    REQUIRE(pending == 0);
}

TEST_CASE("MockDatabase nonce replay protection", "[mock][unit]") {
    MockDatabase db;
    db.connect("", "", "", "");

    REQUIRE(db.checkAndStoreNonce("nonce-001") == true);
    REQUIRE(db.checkAndStoreNonce("nonce-001") == false);
    REQUIRE(db.checkAndStoreNonce("nonce-002") == true);
}

TEST_CASE("OrchestratorQueue enqueue/dequeue with MockDB", "[queue][unit]") {
    MockDatabase db;
    db.connect("", "", "", "");

    OrchestratorQueue queue(db, 100);

    orch::TaskParams params;
    params.task_type  = orch::JOB_PARAMETER_SWEEP;
    params.priority   = 3;
    params.redundancy = 1;
    params.timeout_s  = 3600;

    uint32_t task_id = 0;
    REQUIRE(queue.enqueue(params, "{\"seed\":1}", "http://example.com/a.bion", 0, task_id) == true);
    REQUIRE(task_id > 0);
    REQUIRE(queue.size() == 1);

    uint32_t dequeued_id = 0;
    std::string params_json, bion_url;
    uint32_t sj_id = 0, sj_idx = 0, dur_ticks = 0;
    REQUIRE(queue.dequeue(1, 1, dequeued_id, params_json, bion_url, sj_id, sj_idx, dur_ticks) == true);
    REQUIRE(dequeued_id == task_id);
    REQUIRE(queue.size() == 0);

    REQUIRE(queue.complete(task_id, 1, orch::TASK_DONE, "{}", "", "") == true);
}

TEST_CASE("OrchestratorQueue priority ordering with MockDB", "[queue][unit]") {
    MockDatabase db;
    db.connect("", "", "", "");

    OrchestratorQueue queue(db, 100);

    orch::TaskParams low;
    low.task_type = orch::JOB_PARAMETER_SWEEP;
    low.priority = 0;
    low.redundancy = 1;
    low.timeout_s = 3600;

    orch::TaskParams high;
    high.task_type = orch::JOB_PARAMETER_SWEEP;
    high.priority = 10;
    high.redundancy = 1;
    high.timeout_s = 3600;

    uint32_t low_id = 0, high_id = 0;
    REQUIRE(queue.enqueue(low, "{}", "url1", 0, low_id) == true);
    REQUIRE(queue.enqueue(high, "{}", "url2", 0, high_id) == true);

    // Высокоприоритетная должна выйти первой
    uint32_t first_id = 0;
    std::string pj, bu;
    uint32_t s_id = 0, s_idx = 0, d_ticks = 0;
    REQUIRE(queue.dequeue(1, 1, first_id, pj, bu, s_id, s_idx, d_ticks) == true);
    REQUIRE(first_id == high_id);
}

TEST_CASE("OrchestratorQueue requeue timeouts with MockDB", "[queue][unit]") {
    MockDatabase db;
    db.connect("", "", "", "");

    OrchestratorQueue queue(db, 100);

    orch::TaskParams params;
    params.task_type = orch::JOB_PARAMETER_SWEEP;
    params.priority = 0;
    params.redundancy = 1;
    params.timeout_s = 0;  // таймаут сразу

    uint32_t task_id = 0;
    REQUIRE(queue.enqueue(params, "{}", "url", 0, task_id) == true);

    uint32_t did = 0, sid = 0, six = 0, dtk = 0;
    std::string pj, bu;
    REQUIRE(queue.dequeue(1, 1, did, pj, bu, sid, six, dtk) == true);

    int requeued = queue.requeueTimeouts();
    CHECK(requeued >= 0);
}

TEST_CASE("Orch protocol constants", "[protocol]") {
    CHECK(orch::API_VERSION == 1);
    CHECK(orch::TASK_PENDING == 0);
    CHECK(orch::TASK_DONE == 3);
    CHECK(orch::NODE_ONLINE == 1);
    CHECK(orch::HEARTBEAT_INTERVAL == 30);
    CHECK(orch::NODE_STALE_TIMEOUT == 90);
}

TEST_CASE("NodeInfo POD size", "[types]") {
    REQUIRE(sizeof(orch::NodeInfo) <= 256);
}

TEST_CASE("GpuDeviceInfo POD size", "[types]") {
    REQUIRE(sizeof(orch::GpuDeviceInfo) <= 256);
}

TEST_CASE("Heartbeat POD size", "[types]") {
    REQUIRE(sizeof(orch::Heartbeat) <= 128);
}
