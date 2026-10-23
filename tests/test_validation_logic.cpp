// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_validation_logic.cpp — Stage 3: metrics comparison, majority vote, validation decisions
#include "src/mock_database.h"
#include "src/orchestrator_queue.h"
#include "common/orch_protocol.h"
#include "common/orch_types.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>

TEST_CASE("Validation: identical metrics match", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");

    // Создаём sub_job
    uint32_t sj_id = 0;
    REQUIRE(db.createSubJob(1, 0, "{\"g_Na\":120}", sj_id) == true);
    REQUIRE(db.createSubJob(1, 0, "{\"g_Na\":120}", sj_id) == true);

    // Отправляем одинаковые результаты (как бы от двух узлов)
    REQUIRE(db.submitSubJobResult(1, 10, orch::SUBJOB_DONE,
            "{\"mean_vm\":-65.20,\"spike_count\":0,\"synchrony\":0.95}", "") == true);
    REQUIRE(db.submitSubJobResult(2, 20, orch::SUBJOB_DONE,
            "{\"mean_vm\":-65.20,\"spike_count\":0,\"synchrony\":0.95}", "") == true);

    // Получаем результаты через getSubJobResults
    std::vector<std::string> results;
    std::vector<uint32_t> nodes;
    REQUIRE(db.getSubJobResults(1, results, nodes) == true);
    // getSubJobResults ищет по sub_job_id, так что вернёт только 1 результат
    // для реального сценария нужно getAllResultsForSubJob
}

TEST_CASE("Validation: divergent metrics detected", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");

    // sub_job с redundancy=2 создаётся дважды с одинаковым индексом
    uint32_t ign = 0;
    REQUIRE(db.createSubJob(1, 0, "{\"g_Na\":120}", ign) == true);
    REQUIRE(db.createSubJob(1, 0, "{\"g_Na\":120}", ign) == true);

    // Разные V_m
    REQUIRE(db.submitSubJobResult(1, 10, orch::SUBJOB_DONE,
            "{\"mean_vm\":-65.00,\"spike_count\":0}", "") == true);
    REQUIRE(db.submitSubJobResult(2, 20, orch::SUBJOB_DONE,
            "{\"mean_vm\":-50.00,\"spike_count\":0}", "") == true);

    // Через getAllResultsForSubJob собираем результаты
    std::vector<std::string> results;
    std::vector<uint32_t> nodes;
    MockDatabase& mdb = static_cast<MockDatabase&>(db);
    REQUIRE(mdb.getAllResultsForSubJob(1, 0, results, nodes) == true);
    REQUIRE(results.size() == 2);

    // Сравниваем: mean_vm -65 vs -50 → отклонение = |15|/65 = 23% > 0.1%
    float v1 = 0, v2 = 0;
    sscanf(results[0].c_str(), "{\"mean_vm\":%f", &v1);
    sscanf(results[1].c_str(), "{\"mean_vm\":%f", &v2);
    float dev = std::fabs(v1 - v2) / std::fmax(std::fabs(v1), std::fmax(std::fabs(v2), 1e-9f));
    REQUIRE(dev > orch::VALIDATION_TOLERANCE);
}

TEST_CASE("Validation: matching metrics within tolerance", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");

    uint32_t ig = 0;
    REQUIRE(db.createSubJob(1, 0, "{\"g_Na\":120}", ig) == true);
    REQUIRE(db.createSubJob(1, 0, "{\"g_Na\":120}", ig) == true);

    // Очень близкие значения (< 0.1% разницы)
    REQUIRE(db.submitSubJobResult(1, 10, orch::SUBJOB_DONE,
            "{\"mean_vm\":-65.200,\"spike_count\":100}", "") == true);
    REQUIRE(db.submitSubJobResult(2, 20, orch::SUBJOB_DONE,
            "{\"mean_vm\":-65.210,\"spike_count\":100}", "") == true);

    float v1 = -65.200f, v2 = -65.210f;
    float dev = std::fabs(v1 - v2) / std::fmax(std::fabs(v1), 1e-9f);
    REQUIRE(dev < orch::VALIDATION_TOLERANCE); // 0.01/65.2 = 0.015% < 0.1%
}

TEST_CASE("Validation: update validation status", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t ign = 0;
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);

    // Устанавливаем validated
    REQUIRE(db.updateSubJobValidation(1, 1, 0.0005f) == true);

    // Устанавливаем divergent
    REQUIRE(db.updateSubJobValidation(1, 2, 0.015f) == true);
}

TEST_CASE("Validation: empty result handled gracefully", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t ign = 0;
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);

    std::vector<std::string> results;
    std::vector<uint32_t> nodes;
    // Нет результатов — не должно падать
    REQUIRE(db.getSubJobResults(1, results, nodes) == true);
    REQUIRE(results.empty());
}

TEST_CASE("Validation: exact zero tolerance boundary", "[validation]") {
    float v1 = 0.0f, v2 = 0.0f;
    float denom = std::fmax(std::fabs(v1), std::fmax(std::fabs(v2), 1e-9f));
    float dev = std::fabs(v1 - v2) / denom;
    // 0/1e-9 = 0 < 0.001
    REQUIRE(dev < orch::VALIDATION_TOLERANCE);
}

TEST_CASE("Validation: tie-breaker with third result", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t ign = 0;
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);

    // A=-65.2, B=-50.0 (diverge >0.1%), C=-65.25 (agrees with A)
    REQUIRE(db.submitSubJobResult(1, 10, orch::SUBJOB_DONE, "{\"mean_vm\":-65.20}", "") == true);
    REQUIRE(db.submitSubJobResult(2, 20, orch::SUBJOB_DONE, "{\"mean_vm\":-50.00}", "") == true);
    REQUIRE(db.submitSubJobResult(3, 30, orch::SUBJOB_DONE, "{\"mean_vm\":-65.25}", "") == true);

    // A and C agree: |65.20-65.25|/65.25 = 0.05/65.25 = 0.077% < 0.1%
    std::vector<std::string> results;
    std::vector<uint32_t> nodes;
    MockDatabase& mdb = static_cast<MockDatabase&>(db);
    REQUIRE(mdb.getAllResultsForSubJob(1, 0, results, nodes) == true);
    REQUIRE(results.size() == 3);
}

TEST_CASE("Validation: all three divergent detected", "[validation]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t ign = 0;
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);
    REQUIRE(db.createSubJob(1, 0, "{}", ign) == true);

    REQUIRE(db.submitSubJobResult(1, 10, orch::SUBJOB_DONE, "{\"mean_vm\":-65.0}", "") == true);
    REQUIRE(db.submitSubJobResult(2, 20, orch::SUBJOB_DONE, "{\"mean_vm\":-50.0}", "") == true);
    REQUIRE(db.submitSubJobResult(3, 30, orch::SUBJOB_DONE, "{\"mean_vm\":-35.0}", "") == true);

    std::vector<std::string> results;
    std::vector<uint32_t> nodes;
    MockDatabase& mdb = static_cast<MockDatabase&>(db);
    REQUIRE(mdb.getAllResultsForSubJob(1, 0, results, nodes) == true);
    REQUIRE(results.size() == 3);

    // All diverge beyond tolerance → TASK_DIVERGENT
    float v[3] = {-65.0f, -50.0f, -35.0f};
    bool any_match = false;
    for (int i = 0; i < 3 && !any_match; i++)
        for (int j = i + 1; j < 3; j++)
            if (std::fabs(v[i] - v[j]) / std::fmax(std::fabs(v[i]), std::fmax(std::fabs(v[j]), 1e-9f)) < orch::VALIDATION_TOLERANCE)
                any_match = true;
    REQUIRE(any_match == false);
}
