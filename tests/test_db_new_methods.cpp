// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_db_new_methods.cpp — прямые тесты новых DB-методов через SQLite in-memory
#include "src/orchestrator_db_sqlite.h"
#include <catch2/catch_test_macros.hpp>
#include <vector>
#include <string>
#include <cmath>

// Хелпер: наполняем БД минимальными данными для FK-зависимых тестов
static void seedTestData(OrchestratorDBSQLite& db, uint32_t& node_id, uint32_t& task_id,
                          uint32_t& sub_job_id) {
    // Регистрируем узел через прямой SQL (registerNode не раскрывает ID)
    sqlite3* s = db.raw();
    char* err = nullptr;
    sqlite3_exec(s,
        "INSERT INTO nodes (node_key, hostname, status) VALUES ('test-key-abc', 'test-node', 1)", nullptr, nullptr, &err);
    node_id = (uint32_t)sqlite3_last_insert_rowid(s);
    // Таск
    sqlite3_exec(s, "INSERT INTO tasks (task_type, priority, status) VALUES (0, 5, 0)", nullptr, nullptr, &err);
    task_id = (uint32_t)sqlite3_last_insert_rowid(s);
    // Sub-job
    char* sql = sqlite3_mprintf("INSERT INTO sub_jobs (task_id, sub_job_index, params_json, status) VALUES (%u, 0, '{}', 0)", task_id);
    sqlite3_exec(s, sql, nullptr, nullptr, &err); sqlite3_free(sql);
    sub_job_id = (uint32_t)sqlite3_last_insert_rowid(s);
    REQUIRE(node_id > 0u);
    REQUIRE(task_id > 0u);
    REQUIRE(sub_job_id > 0u);
}

// ═══════════════════════════════════════════════════════════════════════════
// Evolution DB (Stage 4)
// ═══════════════════════════════════════════════════════════════════════════

TEST_CASE("DB: createEvolutionRun returns non-zero run_id", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    uint32_t run_id = 0;
    REQUIRE(db.createEvolutionRun(task_id, 100, 50, run_id));
    REQUIRE(run_id > 0u);
}

TEST_CASE("DB: saveGenome inserts and is retrievable", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);
    uint32_t run_id = 0;
    REQUIRE(db.createEvolutionRun(task_id, 100, 50, run_id));

    REQUIRE(db.saveGenome(run_id, 0, 0, "[0.5, 0.3, 0.8]", 0.95f));
    REQUIRE(db.saveGenome(run_id, 0, 1, "[0.2, 0.7, 0.4]", 0.82f));
    REQUIRE(db.saveGenome(run_id, 1, 0, "[0.6, 0.1, 0.9]", 0.91f));

    // Проверяем через прямой SELECT
    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT COUNT(*) FROM evolution_genomes WHERE run_id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, run_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    REQUIRE(sqlite3_column_int64(stmt, 0) == 3);
    sqlite3_finalize(stmt);
}

TEST_CASE("DB: updateEvolutionRun modifies generation and fitness", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);
    uint32_t run_id = 0;
    REQUIRE(db.createEvolutionRun(task_id, 100, 50, run_id));

    REQUIRE(db.updateEvolutionRun(run_id, 5, 0.87f, 0));

    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT current_gen, best_fitness FROM evolution_runs WHERE id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, run_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    REQUIRE(sqlite3_column_int64(stmt, 0) == 5);
    REQUIRE(std::abs(sqlite3_column_double(stmt, 1) - 0.87) < 0.001);
    sqlite3_finalize(stmt);
}

// ═══════════════════════════════════════════════════════════════════════════
// Ontogenesis chain (Stage 5)
// ═══════════════════════════════════════════════════════════════════════════

TEST_CASE("DB: getSubJobIndex returns correct index", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    // Создаём ещё sub_job с индексом 3 (имитация 4-й стадии онтогенеза)
    sqlite3* s = db.raw();
    char* sql = sqlite3_mprintf("INSERT INTO sub_jobs (task_id, sub_job_index, params_json, status) VALUES (%u, 3, '{}', 0)", task_id);
    char* err = nullptr;
    sqlite3_exec(s, sql, nullptr, nullptr, &err); sqlite3_free(sql);
    uint32_t sj3 = (uint32_t)sqlite3_last_insert_rowid(s);

    uint32_t idx = 999;
    REQUIRE(db.getSubJobIndex(sub_job_id, idx));
    REQUIRE(idx == 0);  // первый был с индексом 0

    REQUIRE(db.getSubJobIndex(sj3, idx));
    REQUIRE(idx == 3);
}

TEST_CASE("DB: updateSubJobParams modifies params_json", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    REQUIRE(db.updateSubJobParams(sub_job_id, "{\"bion_url\":\"stage2.bion\"}"));

    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT params_json FROM sub_jobs WHERE id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, sub_job_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    std::string params = (const char*)sqlite3_column_text(stmt, 0);
    REQUIRE(params.find("stage2.bion") != std::string::npos);
    sqlite3_finalize(stmt);
}

// ═══════════════════════════════════════════════════════════════════════════
// Validation (Stage 3)
// ═══════════════════════════════════════════════════════════════════════════

TEST_CASE("DB: updateSubJobValidation sets status and deviation", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    REQUIRE(db.updateSubJobValidation(sub_job_id, 1, 0.005f));

    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT validation_status, deviation_from_consensus FROM sub_jobs WHERE id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, sub_job_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    REQUIRE(sqlite3_column_int64(stmt, 0) == 1);
    REQUIRE(std::abs(sqlite3_column_double(stmt, 1) - 0.005) < 0.0001);
    sqlite3_finalize(stmt);
}

TEST_CASE("DB: updateTaskRequirements sets resource fields", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    REQUIRE(db.updateTaskRequirements(task_id, 1024ULL*1024*512, 1024ULL*1024*1024));

    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT est_ram_bytes, est_gpu_mem_bytes FROM tasks WHERE id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, task_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    REQUIRE(sqlite3_column_int64(stmt, 0) == 1024*1024*512);
    REQUIRE(sqlite3_column_int64(stmt, 1) == 1024*1024*1024);
    sqlite3_finalize(stmt);
}

// ═══════════════════════════════════════════════════════════════════════════
// Volunteers (Stage 6)
// ═══════════════════════════════════════════════════════════════════════════

TEST_CASE("DB: registerVolunteer creates volunteer record", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    REQUIRE(db.registerVolunteer(node_id, "Test Volunteer"));

    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT display_name, total_tasks FROM volunteers WHERE node_id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, node_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    REQUIRE(std::string((const char*)sqlite3_column_text(stmt, 0)) == "Test Volunteer");
    REQUIRE(sqlite3_column_int64(stmt, 1) == 0);
    sqlite3_finalize(stmt);
}

TEST_CASE("DB: addContribution accumulates stats", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);
    REQUIRE(db.registerVolunteer(node_id, "Contributor"));

    REQUIRE(db.addContribution(node_id, task_id, sub_job_id, 50000, 10));
    REQUIRE(db.addContribution(node_id, task_id, sub_job_id+1, 60000, 15));

    sqlite3* s = db.raw();
    sqlite3_stmt* stmt = nullptr;
    sqlite3_prepare_v2(s, "SELECT total_tasks, total_ticks, total_points FROM volunteers WHERE node_id=?1", -1, &stmt, nullptr);
    sqlite3_bind_int64(stmt, 1, node_id);
    REQUIRE(sqlite3_step(stmt) == SQLITE_ROW);
    REQUIRE(sqlite3_column_int64(stmt, 0) == 2);   // 2 tasks
    REQUIRE(sqlite3_column_int64(stmt, 1) == 110000); // 50k + 60k
    REQUIRE(sqlite3_column_int64(stmt, 2) == 25);    // 10 + 15
    sqlite3_finalize(stmt);
}

TEST_CASE("DB: getLeaderboard returns sorted JSON", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);

    // Второй узел
    sqlite3* s = db.raw();
    char* err = nullptr;
    sqlite3_exec(s, "INSERT INTO nodes (node_key, node_name, status) VALUES ('key-2', 'node-2', 1)", nullptr, nullptr, &err);
    uint32_t node2 = (uint32_t)sqlite3_last_insert_rowid(s);

    db.registerVolunteer(node_id, "Alice");
    db.registerVolunteer(node2, "Bob");
    db.addContribution(node_id, task_id, sub_job_id, 1000, 5);
    db.addContribution(node2, task_id, sub_job_id, 5000, 20);

    std::string json;
    REQUIRE(db.getLeaderboard(10, json));
    // Проверяем что JSON начинается с '[' и содержит имена
    REQUIRE(json.size() > 2);
    REQUIRE(json[0] == '[');
    bool has_bob = json.find("Bob") != std::string::npos;
    bool has_alice = json.find("Alice") != std::string::npos;
    REQUIRE((has_bob || has_alice)); // хотя бы один должен быть
    // Bob с 20 очками должен быть первым если оба есть
    if (has_bob && has_alice)
        REQUIRE(json.find("Bob") < json.find("Alice"));
}

TEST_CASE("DB: getVolunteerStats returns stats for single node", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    uint32_t task_id = 0, sub_job_id = 0, node_id = 0;
    seedTestData(db, node_id, task_id, sub_job_id);
    db.registerVolunteer(node_id, "StatNode");
    db.addContribution(node_id, task_id, sub_job_id, 100, 1);

    std::string json;
    REQUIRE(db.getVolunteerStats(node_id, json));
    REQUIRE(json.find("StatNode") != std::string::npos);
    REQUIRE(json.find("\"tasks\":1") != std::string::npos);
    REQUIRE(json.find("\"points\":1") != std::string::npos);
}

TEST_CASE("DB: getVolunteerStats returns empty for unknown node", "[db_new]") {
    OrchestratorDBSQLite db;
    REQUIRE(db.open(":memory:"));
    std::string json;
    REQUIRE(db.getVolunteerStats(99999, json));
    REQUIRE(json == "{}");
}
