// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orch_performance.cpp — нагрузочные тесты оркестратора: queue, MockDB.
#include <catch2/catch_test_macros.hpp>
#include "../src/orchestrator_queue.h"
#include "../src/mock_database.h"
#include "../common/orch_protocol.h"
#include "../common/orch_types.h"
#include <chrono>

using Clock = std::chrono::steady_clock;
using Us = std::chrono::microseconds;
using Ms = std::chrono::milliseconds;

TEST_CASE("Perf: queue enqueue x1000 throughput", "[perf][queue]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 10000);

    orch::TaskParams p;
    p.task_type = orch::JOB_PARAMETER_SWEEP;
    p.priority = 0; p.redundancy = 1; p.timeout_s = 3600;

    auto t0 = Clock::now();
    for (int i = 0; i < 1000; i++) {
        uint32_t tid;
        REQUIRE(q.enqueue(p, "{\"seed\":" + std::to_string(i) + "}",
                          "http://ex.com/t" + std::to_string(i) + ".bion", 0, tid));
    }
    auto t1 = Clock::now();
    auto us = std::chrono::duration_cast<Us>(t1 - t0).count();
    float us_per = us / 1000.0f;

    INFO("Enqueue: " << us_per << " µs/op (" << (1000000.0f / us_per) << " ops/s)");
    REQUIRE(us_per < 500.0f);
}

TEST_CASE("Perf: queue dequeue x1000 throughput", "[perf][queue]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 10000);

    orch::TaskParams p;
    p.task_type = orch::JOB_PARAMETER_SWEEP;
    p.priority = 0; p.redundancy = 1; p.timeout_s = 3600;

    for (int i = 0; i < 1000; i++) {
        uint32_t tid; q.enqueue(p, "{}", "url", 0, tid);
    }

    auto t0 = Clock::now();
    for (int i = 0; i < 1000; i++) {
        uint32_t tid; std::string pj, bu; uint32_t _s=0,_x=0,_d=0;
        REQUIRE(q.dequeue(1, 1, tid, pj, bu, _s, _x, _d));
    }
    auto t1 = Clock::now();
    auto us = std::chrono::duration_cast<Us>(t1 - t0).count();
    float us_per = us / 1000.0f;

    INFO("Dequeue: " << us_per << " µs/op (" << (1000000.0f / us_per) << " ops/s)");
    REQUIRE(us_per < 500.0f);
}

TEST_CASE("Perf: queue enqueue/dequeue mixed x500", "[perf][queue]") {
    MockDatabase db; db.connect("", "", "", "");
    OrchestratorQueue q(db, 10000);

    orch::TaskParams p;
    p.task_type = orch::JOB_PARAMETER_SWEEP;
    p.priority = 0; p.redundancy = 1; p.timeout_s = 3600;

    auto t0 = Clock::now();
    for (int i = 0; i < 500; i++) {
        uint32_t tid; q.enqueue(p, "{}", "url", 0, tid);
        std::string pj, bu; uint32_t _s=0,_x=0,_d=0;
        q.dequeue(1, 1, tid, pj, bu, _s, _x, _d);
    }
    auto t1 = Clock::now();
    auto ms = std::chrono::duration_cast<Ms>(t1 - t0).count();

    INFO("Enqueue+Dequeue x500: " << ms << " ms total");
    REQUIRE(ms < 2000);
}

TEST_CASE("Perf: MockDatabase registerNode x100", "[perf][db]") {
    MockDatabase db; db.connect("", "", "", "");

    auto t0 = Clock::now();
    for (int i = 0; i < 100; i++) {
        orch::NodeInfo info;
        memset(&info, 0, sizeof(info));
        char key[65]; snprintf(key, 65, "%064d", i);
        memcpy(info.node_key, key, 64);
        info.node_type = 1; info.gpu_count = 1;
        strcpy(info.hostname, "perf");
        uint32_t nid;
        REQUIRE(db.registerNode(info, nid));
    }
    auto t1 = Clock::now();
    auto us = std::chrono::duration_cast<Us>(t1 - t0).count();
    float us_per = us / 100.0f;

    INFO("registerNode: " << us_per << " µs/op");
    REQUIRE(us_per < 1000.0f);
}

TEST_CASE("Perf: MockDatabase createTask x100", "[perf][db]") {
    MockDatabase db; db.connect("", "", "", "");

    orch::TaskParams p;
    p.task_type = orch::JOB_PARAMETER_SWEEP;
    p.priority = 0; p.redundancy = 1; p.timeout_s = 3600;

    auto t0 = Clock::now();
    for (int i = 0; i < 100; i++) {
        uint32_t tid;
        REQUIRE(db.createTask(p, "{}", "url", 0, tid));
    }
    auto t1 = Clock::now();
    auto us = std::chrono::duration_cast<Us>(t1 - t0).count();
    float us_per = us / 100.0f;

    INFO("createTask: " << us_per << " µs/op");
    REQUIRE(us_per < 1000.0f);
}
