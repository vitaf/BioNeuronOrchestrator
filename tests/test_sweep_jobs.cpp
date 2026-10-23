// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_sweep_jobs.cpp — тесты parameter sweep: генерация sub-jobs, claim, lifecycle
#include "src/mock_database.h"
#include "src/orchestrator_queue.h"
#include "common/orch_protocol.h"
#include "common/orch_types.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Sweep: generate linear combinations", "[sweep][queue]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 1000);

    orch::SweepParam params[2];
    strncpy(params[0].name, "g_Na", 32);
    params[0].min_val = 100.0f;
    params[0].max_val = 140.0f;
    params[0].step = 20.0f;
    params[0].log_scale = 0;
    strncpy(params[1].name, "g_K", 32);
    params[1].min_val = 30.0f;
    params[1].max_val = 42.0f;
    params[1].step = 12.0f;
    params[1].log_scale = 0;

    // g_Na: 100, 120, 140 (3 values)
    // g_K: 30, 42 (2 values)
    // Total: 6 combinations
    uint32_t task_id = 0;
    REQUIRE(queue.enqueueSweep(params, 2, "http://example.com/test.bion",
                                0, 5, 3600, 1000, task_id) == true);
    REQUIRE(task_id > 0);

    // Проверяем, что sub_jobs создались
    uint32_t total = 0, completed = 0, failed = 0;
    REQUIRE(db.getSubJobCounts(task_id, total, completed, failed) == true);
    REQUIRE(total == 6);
    REQUIRE(completed == 0);
    REQUIRE(failed == 0);
}

TEST_CASE("Sweep: claim sub-jobs sequentially", "[sweep][queue]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 1000);

    orch::SweepParam param;
    strncpy(param.name, "tau_clearance", 32);
    param.min_val = 5.0f;
    param.max_val = 25.0f;
    param.step = 10.0f;
    param.log_scale = 0;

    uint32_t task_id = 0;
    REQUIRE(queue.enqueueSweep(&param, 1, "http://example.com/test.bion",
                                0, 1, 3600, 500, task_id) == true);
    // 5, 15, 25 → 3 sub-jobs

    // Claim первая
    uint32_t t1 = 0, sj1 = 0, si1 = 0, dt1 = 0;
    std::string p1, b1;
    REQUIRE(queue.dequeue(1, 1, t1, p1, b1, sj1, si1, dt1) == true);
    REQUIRE(t1 == task_id);
    REQUIRE(sj1 > 0);
    REQUIRE(dt1 == 500);

    // Claim вторая
    uint32_t t2 = 0, sj2 = 0, si2 = 0, dt2 = 0;
    std::string p2, b2;
    REQUIRE(queue.dequeue(2, 1, t2, p2, b2, sj2, si2, dt2) == true);
    REQUIRE(t2 == task_id);
    REQUIRE(sj2 > 0);
    REQUIRE(sj2 != sj1); // разные sub_jobs
    REQUIRE(si2 != si1); // разные индексы
}

TEST_CASE("Sweep: complete all sub-jobs → TASK_DONE", "[sweep][queue]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 1000);

    orch::SweepParam param;
    strncpy(param.name, "g_Kv7", 32);
    param.min_val = 0.1f;
    param.max_val = 0.3f;
    param.step = 0.2f;
    param.log_scale = 0;

    uint32_t task_id = 0;
    REQUIRE(queue.enqueueSweep(&param, 1, "http://example.com/test.bion",
                                0, 0, 3600, 100, task_id) == true);
    // 0.1, 0.3 → 2 sub-jobs

    // Claim и завершить оба sub_jobs
    for (int i = 0; i < 2; i++) {
        uint32_t t = 0, sj = 0, si = 0, dt = 0;
        std::string pj, bu;
        REQUIRE(queue.dequeue(i + 1, 1, t, pj, bu, sj, si, dt) == true);
        REQUIRE(queue.complete(t, (uint32_t)(i + 1), orch::TASK_DONE,
                               "{}", "", "", sj) == true);
    }

    // Проверяем, что задача завершена
    orch::TaskStatus status;
    REQUIRE(db.getTaskInfo(task_id, status) == true);
    REQUIRE(status.status == orch::TASK_DONE);
}

TEST_CASE("Sweep: log-scale parameter generation", "[sweep][queue]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 1000);

    orch::SweepParam param;
    strncpy(param.name, "temperature", 32);
    param.min_val = 1.0f;
    param.max_val = 100.0f;
    param.step = 1.0f;    // log step: 10^0=1, 10^1=10, 10^2=100
    param.log_scale = 1;

    uint32_t task_id = 0;
    REQUIRE(queue.enqueueSweep(&param, 1, "http://example.com/test.bion",
                                0, 0, 3600, 0, task_id) == true);

    uint32_t total = 0, c = 0, f = 0;
    REQUIRE(db.getSubJobCounts(task_id, total, c, f) == true);
    REQUIRE(total == 3); // 1.0, 10.0, 100.0
}

TEST_CASE("Sweep: empty param list rejected", "[sweep][queue]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 1000);

    uint32_t task_id = 0;
    REQUIRE(queue.enqueueSweep(nullptr, 0, "url", 0, 0, 3600, 0, task_id) == false);
    REQUIRE(task_id == 0);
}

TEST_CASE("Sweep: sub_job_id in result submission", "[sweep][mock]") {
    MockDatabase db;
    db.connect("", "", "", "");

    // Создаём sub_job
    uint32_t sj_id = 0;
    REQUIRE(db.createSubJob(42, 3, "{\"g_Na\":120}", sj_id) == true);
    REQUIRE(sj_id > 0);

    // Отправляем результат
    REQUIRE(db.submitSubJobResult(sj_id, 1, orch::SUBJOB_DONE,
                                   "{\"mean_vm\":-65.2}", "") == true);

    // Проверяем счётчики
    uint32_t total = 0, done = 0, failed = 0;
    REQUIRE(db.getSubJobCounts(42, total, done, failed) == true);
    REQUIRE(total == 1);
    REQUIRE(done == 1);
    REQUIRE(failed == 0);
}

TEST_CASE("Sweep: E2E full lifecycle — create → claim → complete → TASK_DONE", "[sweep][e2e]") {
    MockDatabase db;
    db.connect("", "", "", "");
    OrchestratorQueue queue(db, 1000);

    // Создаём sweep: 2 параметра × 2 значения = 4 комбинации
    orch::SweepParam params[2];
    memset(&params[0], 0, sizeof(orch::SweepParam));
    memset(&params[1], 0, sizeof(orch::SweepParam));
    strncpy(params[0].name, "g_Na", 32);
    params[0].min_val = 100.0f; params[0].max_val = 140.0f; params[0].step = 40.0f;
    strncpy(params[1].name, "g_K", 32);
    params[1].min_val = 30.0f; params[1].max_val = 42.0f; params[1].step = 12.0f;

    uint32_t task_id = 0;
    REQUIRE(queue.enqueueSweep(params, 2, "http://example.com/test.bion",
                                0, 5, 3600, 1000, task_id) == true);
    REQUIRE(task_id > 0);

    // Симулируем 2 агента, которые забирают и выполняют sub_jobs
    int completed = 0;
    for (int agent = 1; agent <= 2 && completed < 4; agent++) {
        while (true) {
            uint32_t t = 0, sj = 0, si = 0, dt = 0;
            std::string pj, bu;
            if (!queue.dequeue((uint32_t)agent, 1, t, pj, bu, sj, si, dt))
                break; // нет больше sub_jobs

            REQUIRE(t == task_id);
            // "Выполняем" sub-job
            REQUIRE(queue.complete(t, (uint32_t)agent, orch::TASK_DONE,
                                   "{\"mean_vm\":-65.0}", "", "", sj) == true);
            completed++;
        }
    }

    REQUIRE(completed == 4);

    // Проверяем, что задача завершена
    orch::TaskStatus status;
    REQUIRE(db.getTaskInfo(task_id, status) == true);
    REQUIRE(status.status == orch::TASK_DONE);
}
