// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_memory_check.cpp — Stage 2: pre-allocation memory check, node capabilities
#include "src/mock_database.h"
#include "src/orchestrator_queue.h"
#include "common/orch_protocol.h"
#include "common/orch_types.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Memory: node capabilities stored and retrieved", "[memory][mock]") {
    MockDatabase db;
    db.connect("", "", "", "");

    orch::NodeInfo info;
    memset(&info, 0, sizeof(info));
    strncpy(info.node_key, "deadbeefdeadbeefdeadbeefdeadbeefdeadbeefdeadbeefdeadbeefdeadbeef", 65);
    info.node_type = orch::NODE_TYPE_USER;
    strncpy(info.hostname, "testbox", 128);
    info.gpu_count = 1;

    uint32_t node_id = 0;
    REQUIRE(db.registerNode(info, node_id) == true);
    REQUIRE(node_id > 0);

    // Сохраняем возможности
    REQUIRE(db.updateNodeCapabilities(node_id, 8ULL * 1024 * 1024 * 1024,
                                       4ULL * 1024 * 1024 * 1024, 8) == true);

    // Читаем обратно
    uint64_t ram = 0, gpu_mem = 0;
    uint32_t cores = 0;
    REQUIRE(db.getNodeCapabilities(node_id, ram, gpu_mem, cores) == true);
    REQUIRE(ram == 8ULL * 1024 * 1024 * 1024);
    REQUIRE(gpu_mem == 4ULL * 1024 * 1024 * 1024);
    REQUIRE(cores == 8);
}

TEST_CASE("Memory: capabilities default to zero for unknown node", "[memory][mock]") {
    MockDatabase db;
    db.connect("", "", "", "");

    uint64_t ram = 999, gpu_mem = 999;
    uint32_t cores = 999;
    REQUIRE(db.getNodeCapabilities(99999, ram, gpu_mem, cores) == false);
    REQUIRE(ram == 0);
    REQUIRE(gpu_mem == 0);
    REQUIRE(cores == 1);
}

TEST_CASE("Memory: task requirements stored", "[memory][mock]") {
    MockDatabase db;
    db.connect("", "", "", "");

    orch::TaskParams tp;
    tp.task_type = orch::JOB_PARAMETER_SWEEP;
    tp.priority = 0;
    tp.redundancy = 1;
    tp.timeout_s = 3600;
    tp.param_count = 0;
    tp.seed_count = 0;

    uint32_t task_id = 0;
    REQUIRE(db.createTask(tp, "{}", "http://example.com/big.bion", 0, task_id) == true);

    // Устанавливаем требования по памяти
    REQUIRE(db.updateTaskRequirements(task_id, 4ULL * 1024 * 1024 * 1024, 2ULL * 1024 * 1024 * 1024) == true);
}

TEST_CASE("Memory: dequeue still works without capabilities", "[memory][queue]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 100);

    orch::TaskParams tp;
    tp.task_type = orch::JOB_PARAMETER_SWEEP;
    tp.priority = 5;
    tp.redundancy = 1;
    tp.timeout_s = 3600;
    tp.param_count = 0;
    tp.seed_count = 0;

    uint32_t task_id = 0;
    REQUIRE(queue.enqueue(tp, "{}", "http://example.com/test.bion", 0, task_id) == true);

    // Без capabilities — dequeue работает как обычно
    uint32_t t = 0, sj = 0, si = 0, dt = 0;
    std::string pj, bu;
    REQUIRE(queue.dequeue(1, 1, t, pj, bu, sj, si, dt) == true);
    REQUIRE(t == task_id);
}
