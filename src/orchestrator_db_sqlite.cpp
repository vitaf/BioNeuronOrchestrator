// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_db_sqlite.h"
#include "common/orch_log.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sys/stat.h>

OrchestratorDBSQLite::OrchestratorDBSQLite() = default;

OrchestratorDBSQLite::~OrchestratorDBSQLite() { disconnect(); }

void OrchestratorDBSQLite::disconnect() {
    if (db_) { sqlite3_close(db_); db_ = nullptr; }
}

std::string OrchestratorDBSQLite::escape(const std::string& s) {
    char* esc = sqlite3_mprintf("%q", s.c_str());
    std::string r(esc);
    sqlite3_free(esc);
    return r;
}

bool OrchestratorDBSQLite::exec(const char* sql) {
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        OLOG_ERROR("[SQLite] %s", err ? err : "unknown error");
        sqlite3_free(err);
        return false;
    }
    return true;
}

bool OrchestratorDBSQLite::createSchema() {
    const char* schema =
        "CREATE TABLE IF NOT EXISTS nodes ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " node_key TEXT NOT NULL UNIQUE,"
        " node_type INTEGER DEFAULT 0,"
        " hostname TEXT DEFAULT '',"
        " gpu_count INTEGER DEFAULT 0,"
        " ram_bytes INTEGER DEFAULT 0,"
        " gpu_mem_bytes INTEGER DEFAULT 0,"
        " cpu_cores INTEGER DEFAULT 1,"
        " status INTEGER DEFAULT 0,"
        " last_seen INTEGER DEFAULT 0,"
        " created_at INTEGER DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS tasks ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " owner_id INTEGER DEFAULT 0,"
        " task_type INTEGER DEFAULT 0,"
        " params TEXT DEFAULT '{}',"
        " priority INTEGER DEFAULT 0,"
        " status INTEGER DEFAULT 0,"
        " redundancy INTEGER DEFAULT 1,"
        " timeout_s INTEGER DEFAULT 3600,"
        " est_ram_bytes INTEGER DEFAULT 0,"
        " est_gpu_mem_bytes INTEGER DEFAULT 0,"
        " created_at INTEGER DEFAULT 0,"
        " completed_at INTEGER DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS task_results ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " task_id INTEGER NOT NULL,"
        " node_id INTEGER NOT NULL,"
        " status INTEGER DEFAULT 1,"
        " result_data TEXT,"
        " bexp_url TEXT DEFAULT '',"
        " error_msg TEXT,"
        " validation_status INTEGER DEFAULT 0,"
        " deviation_from_consensus REAL DEFAULT 0,"
        " started_at INTEGER,"
        " finished_at INTEGER"
        ");"
        "CREATE TABLE IF NOT EXISTS sub_jobs ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " task_id INTEGER NOT NULL,"
        " sub_job_index INTEGER DEFAULT 0,"
        " params_json TEXT DEFAULT '{}',"
        " status INTEGER DEFAULT 0,"
        " node_id INTEGER,"
        " gpu_device_id INTEGER,"
        " result_data TEXT,"
        " validation_status INTEGER DEFAULT 0,"
        " deviation_from_consensus REAL DEFAULT 0,"
        " started_at INTEGER,"
        " finished_at INTEGER"
        ");"
        "CREATE TABLE IF NOT EXISTS node_gpu_devices ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " node_id INTEGER NOT NULL,"
        " device_index INTEGER DEFAULT 0,"
        " device_name TEXT DEFAULT '',"
        " vendor_id INTEGER DEFAULT 0,"
        " backend_type TEXT DEFAULT '',"
        " global_mem_bytes INTEGER DEFAULT 0,"
        " max_compute_units INTEGER DEFAULT 0,"
        " status INTEGER DEFAULT 0,"
        " current_task_id INTEGER,"
        " current_sub_job_id INTEGER,"
        " error_count INTEGER DEFAULT 0,"
        " last_heartbeat INTEGER DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS api_nonces ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " nonce TEXT NOT NULL UNIQUE,"
        " created_at INTEGER DEFAULT 0"
        ");"
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_gpu_node_dev "
        "ON node_gpu_devices(node_id, backend_type, device_index);"
        // ── Stage 4: Evolution ──
        "CREATE TABLE IF NOT EXISTS evolution_runs ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " task_id INTEGER NOT NULL,"
        " name TEXT DEFAULT '',"
        " population_size INTEGER DEFAULT 100,"
        " generations INTEGER DEFAULT 50,"
        " current_gen INTEGER DEFAULT 0,"
        " best_fitness REAL DEFAULT 0,"
        " status INTEGER DEFAULT 0,"
        " config_json TEXT,"
        " created_at INTEGER DEFAULT 0"
        ");"
        "CREATE TABLE IF NOT EXISTS evolution_genomes ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " run_id INTEGER NOT NULL,"
        " generation INTEGER NOT NULL,"
        " genome_index INTEGER NOT NULL,"
        " genes TEXT NOT NULL,"
        " fitness REAL DEFAULT 0,"
        " sub_job_id INTEGER,"
        " FOREIGN KEY (run_id) REFERENCES evolution_runs(id) ON DELETE CASCADE,"
        " FOREIGN KEY (sub_job_id) REFERENCES sub_jobs(id) ON DELETE SET NULL"
        ");"
        // ── Stage 4: Screening ──
        "CREATE TABLE IF NOT EXISTS screening_runs ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " task_id INTEGER NOT NULL,"
        " name TEXT DEFAULT '',"
        " compound_count INTEGER DEFAULT 0,"
        " completed_count INTEGER DEFAULT 0,"
        " status INTEGER DEFAULT 0,"
        " created_at INTEGER DEFAULT 0"
        ");"
        // ── Stage 5: Checkpoints ──
        "CREATE TABLE IF NOT EXISTS checkpoints ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " task_id INTEGER NOT NULL,"
        " sub_job_id INTEGER NOT NULL,"
        " node_id INTEGER,"
        " tick_progress INTEGER DEFAULT 0,"
        " bion_url TEXT DEFAULT '',"
        " created_at INTEGER DEFAULT 0"
        ");"
        // ── Stage 6: Volunteers ──
        "CREATE TABLE IF NOT EXISTS volunteers ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " node_id INTEGER NOT NULL UNIQUE,"
        " display_name TEXT DEFAULT '',"
        " email TEXT DEFAULT '',"
        " joined_at INTEGER DEFAULT 0,"
        " total_tasks INTEGER DEFAULT 0,"
        " total_ticks INTEGER DEFAULT 0,"
        " total_points INTEGER DEFAULT 0,"
        " badges TEXT"
        ");"
        "CREATE TABLE IF NOT EXISTS contribution_history ("
        " id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " volunteer_id INTEGER NOT NULL,"
        " task_id INTEGER NOT NULL,"
        " sub_job_id INTEGER,"
        " ticks_completed INTEGER DEFAULT 0,"
        " points_earned INTEGER DEFAULT 0,"
        " created_at INTEGER DEFAULT 0"
        ");"
        "PRAGMA journal_mode=WAL;";
    return exec(schema);
}

bool OrchestratorDBSQLite::open(const std::string& db_path) {
    // Создаём директорию если нет
    auto slash = db_path.rfind('/');
    if (slash != std::string::npos) {
        std::string dir = db_path.substr(0, slash);
        mkdir(dir.c_str(), 0755);
    }

    int rc = sqlite3_open(db_path.c_str(), &db_);
    if (rc != SQLITE_OK || !db_) return false;

    sqlite3_busy_timeout(db_, 5000);
    return createSchema();
}

// ── Узлы ──────────────────────────────────────────────────────────────

bool OrchestratorDBSQLite::registerNode(const orch::NodeInfo& info, uint32_t& node_id) {
    // UPSERT по node_key
    char* sql = sqlite3_mprintf(
        "INSERT INTO nodes (node_key, node_type, hostname, gpu_count, status, last_seen, created_at) "
        "VALUES (%Q, %d, %Q, %d, 1, %lld, %lld) "
        "ON CONFLICT(node_key) DO UPDATE SET "
        "node_type=%d, hostname=%Q, gpu_count=%d, status=1, last_seen=%lld",
        info.node_key, info.node_type, info.hostname, info.gpu_count,
        (long long)time(nullptr), (long long)time(nullptr),
        info.node_type, info.hostname, info.gpu_count, (long long)time(nullptr));
    bool ok = exec(sql);
    sqlite3_free(sql);
    if (ok) node_id = (uint32_t)sqlite3_last_insert_rowid(db_);
    return ok;
}

bool OrchestratorDBSQLite::updateNodeStatus(uint32_t node_id, uint8_t status, uint32_t) {
    char* sql = sqlite3_mprintf("UPDATE nodes SET status=%d WHERE id=%u", status, node_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::updateNodeHeartbeat(uint32_t node_id, float, float, uint64_t) {
    char* sql = sqlite3_mprintf("UPDATE nodes SET status=1, last_seen=%lld WHERE id=%u",
                                (long long)time(nullptr), node_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::getNodeByKey(const char* node_key, uint32_t& node_id, uint8_t& node_type) {
    char* sql = sqlite3_mprintf("SELECT id, node_type FROM nodes WHERE node_key=%Q", node_key);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        node_id = (uint32_t)sqlite3_column_int64(stmt, 0);
        node_type = (uint8_t)sqlite3_column_int(stmt, 1);
    }
    sqlite3_finalize(stmt);
    return node_id > 0;
}

// ── Задачи ─────────────────────────────────────────────────────────────

bool OrchestratorDBSQLite::createTask(const orch::TaskParams& params,
                                       const std::string& params_json,
                                       const std::string& bion_url,
                                       uint32_t owner_id, uint32_t& task_id) {
    char* sql = sqlite3_mprintf(
        "INSERT INTO tasks (owner_id, task_type, params, priority, status, "
        "redundancy, timeout_s, est_ram_bytes, est_gpu_mem_bytes, created_at) "
        "VALUES (%u, %d, %Q, %d, 0, %d, %u, 0, 0, %lld)",
        owner_id, params.task_type, params_json.c_str(), params.priority,
        params.redundancy, params.timeout_s, (long long)time(nullptr));
    (void)bion_url;
    bool ok = exec(sql);
    sqlite3_free(sql);
    if (ok) task_id = (uint32_t)sqlite3_last_insert_rowid(db_);
    return ok;
}

bool OrchestratorDBSQLite::claimNextTask(uint32_t node_id, uint8_t,
                                          uint32_t& task_id, std::string& params_json,
                                          std::string& bion_url) {
    char* sql = sqlite3_mprintf(
        "SELECT id, params FROM tasks WHERE status=0 ORDER BY priority DESC, created_at ASC LIMIT 1");
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    bool found = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        task_id = (uint32_t)sqlite3_column_int64(stmt, 0);
        const char* pj = (const char*)sqlite3_column_text(stmt, 1);
        if (pj) params_json = pj;
        found = true;
    }
    sqlite3_finalize(stmt);
    if (found) {
        updateTaskStatus(task_id, 1); // claimed
        updateNodeStatus(node_id, 2, task_id); // busy
    }
    bion_url = "";
    return found;
}

bool OrchestratorDBSQLite::submitResult(uint32_t task_id, uint32_t node_id,
                                         uint8_t status, const std::string& result_json,
                                         const std::string& bexp_url, const std::string& error_msg) {
    char* sql = sqlite3_mprintf(
        "INSERT INTO task_results (task_id, node_id, status, result_data, bexp_url, error_msg, finished_at) "
        "VALUES (%u, %u, %d, %Q, %Q, %Q, %lld)",
        task_id, node_id, status, result_json.c_str(), bexp_url.c_str(), error_msg.c_str(),
        (long long)time(nullptr));
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::getTaskInfo(uint32_t task_id, orch::TaskStatus& info) {
    memset(&info, 0, sizeof(info));
    char* sql = sqlite3_mprintf(
        "SELECT id, task_type, status, created_at, completed_at FROM tasks WHERE id=%u", task_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        info.task_id = (uint32_t)sqlite3_column_int64(stmt, 0);
        info.task_type = (uint8_t)sqlite3_column_int(stmt, 1);
        info.status = (uint8_t)sqlite3_column_int(stmt, 2);
        info.created_at = (uint64_t)sqlite3_column_int64(stmt, 3);
        info.completed_at = (uint64_t)sqlite3_column_int64(stmt, 4);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::updateTaskStatus(uint32_t task_id, uint8_t status) {
    char* sql = sqlite3_mprintf("UPDATE tasks SET status=%d%s WHERE id=%u",
        status, status >= 3 ? ", completed_at=STRFTIME('%s','now')" : "", task_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::getPendingTaskCount(uint32_t& count) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT COUNT(*) FROM tasks WHERE status=0", -1, &stmt, nullptr) != SQLITE_OK)
        return false;
    if (sqlite3_step(stmt) == SQLITE_ROW) count = (uint32_t)sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::getPendingTasks(std::vector<DBTaskInfo>& tasks) {
    tasks.clear();
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT id, task_type, priority, status FROM tasks WHERE status=0",
                           -1, &stmt, nullptr) != SQLITE_OK) return false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        tasks.push_back({
            (uint32_t)sqlite3_column_int64(stmt, 0),
            (uint8_t)sqlite3_column_int(stmt, 1),
            sqlite3_column_int(stmt, 2),
            (uint8_t)sqlite3_column_int(stmt, 3)
        });
    }
    sqlite3_finalize(stmt);
    return true;
}

int OrchestratorDBSQLite::requeueTimeouts() {
    char* sql = sqlite3_mprintf(
        "UPDATE tasks SET status=0 WHERE status=1 AND created_at < %lld - timeout_s",
        (long long)time(nullptr));
    exec(sql);
    sqlite3_free(sql);
    return (int)sqlite3_changes(db_);
}

// ── Дашборд ────────────────────────────────────────────────────────────

bool OrchestratorDBSQLite::getAllNodes(std::vector<DBNodeRow>& nodes) {
    nodes.clear();
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT id, node_key, node_type, hostname, status, last_seen FROM nodes",
                           -1, &stmt, nullptr) != SQLITE_OK) return false;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        DBNodeRow r;
        r.id = (uint32_t)sqlite3_column_int64(stmt, 0);
        r.key = (const char*)sqlite3_column_text(stmt, 1);
        r.type = (uint8_t)sqlite3_column_int(stmt, 2);
        r.hostname = (const char*)sqlite3_column_text(stmt, 3) ?: "";
        r.status = (uint8_t)sqlite3_column_int(stmt, 4);
        r.last_seen = std::to_string(sqlite3_column_int64(stmt, 5));
        nodes.push_back(r);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::getRecentTasks(std::vector<DBTaskRow>& tasks, int limit) {
    tasks.clear();
    char* sql = sqlite3_mprintf(
        "SELECT id, task_type, status, created_at, priority FROM tasks ORDER BY id DESC LIMIT %d", limit);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        tasks.push_back({
            (uint32_t)sqlite3_column_int64(stmt, 0),
            (uint8_t)sqlite3_column_int(stmt, 1),
            (uint8_t)sqlite3_column_int(stmt, 2),
            std::to_string(sqlite3_column_int64(stmt, 3)),
            sqlite3_column_int(stmt, 4)
        });
    }
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::checkAndStoreNonce(const std::string& nonce) {
    char* sql = sqlite3_mprintf("INSERT INTO api_nonces (nonce, created_at) VALUES (%Q, %lld)",
                                nonce.c_str(), (long long)time(nullptr));
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

// ── Sub-jobs ───────────────────────────────────────────────────────────

bool OrchestratorDBSQLite::createSubJob(uint32_t task_id, uint32_t sub_job_index,
                                         const std::string& params_json, uint32_t& sub_job_id) {
    char* sql = sqlite3_mprintf(
        "INSERT INTO sub_jobs (task_id, sub_job_index, params_json, status) VALUES (%u, %u, %Q, 0)",
        task_id, sub_job_index, params_json.c_str());
    bool ok = exec(sql);
    sqlite3_free(sql);
    if (ok) sub_job_id = (uint32_t)sqlite3_last_insert_rowid(db_);
    return ok;
}

bool OrchestratorDBSQLite::claimNextSubJob(uint32_t task_id, uint32_t node_id,
                                            uint32_t& sub_job_id, uint32_t& sub_job_index,
                                            std::string& params_json) {
    char* sql = sqlite3_mprintf(
        "SELECT id, sub_job_index, params_json FROM sub_jobs WHERE task_id=%u AND status=0 "
        "ORDER BY sub_job_index LIMIT 1", task_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    bool found = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        sub_job_id = (uint32_t)sqlite3_column_int64(stmt, 0);
        sub_job_index = (uint32_t)sqlite3_column_int(stmt, 1);
        const char* pj = (const char*)sqlite3_column_text(stmt, 2);
        if (pj) params_json = pj;
        found = true;
    }
    sqlite3_finalize(stmt);
    if (found) {
        char* up = sqlite3_mprintf("UPDATE sub_jobs SET status=1, node_id=%u, started_at=%lld WHERE id=%u",
                                   node_id, (long long)time(nullptr), sub_job_id);
        exec(up);
        sqlite3_free(up);
    }
    return found;
}

bool OrchestratorDBSQLite::submitSubJobResult(uint32_t sub_job_id, uint32_t, uint8_t status,
                                               const std::string& result_json, const std::string& error_msg) {
    char* sql = sqlite3_mprintf(
        "UPDATE sub_jobs SET status=%d, result_data=%Q, finished_at=%lld WHERE id=%u",
        status, result_json.empty() ? error_msg.c_str() : result_json.c_str(),
        (long long)time(nullptr), sub_job_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::getSubJobCounts(uint32_t task_id, uint32_t& total,
                                            uint32_t& completed, uint32_t& failed) {
    total = completed = failed = 0;
    char* sql = sqlite3_mprintf(
        "SELECT status, COUNT(*) FROM sub_jobs WHERE task_id=%u GROUP BY status", task_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int s = sqlite3_column_int(stmt, 0);
        int c = sqlite3_column_int(stmt, 1);
        total += c;
        if (s == 2) completed += c;
        else if (s == 3) failed += c;
    }
    sqlite3_finalize(stmt);
    return true;
}

// ── GPU devices ────────────────────────────────────────────────────────

bool OrchestratorDBSQLite::upsertGpuDevice(uint32_t node_id, uint32_t device_index,
                                            const std::string& name, uint32_t vendor_id,
                                            const std::string& backend_type,
                                            uint64_t global_mem_bytes, uint32_t max_compute_units) {
    char* sql = sqlite3_mprintf(
        "INSERT INTO node_gpu_devices "
        "(node_id, device_index, device_name, vendor_id, backend_type, "
        " global_mem_bytes, max_compute_units, status, last_heartbeat) "
        "VALUES (%u, %u, %Q, %u, %Q, %llu, %u, 0, %lld) "
        "ON CONFLICT(node_id, backend_type, device_index) DO UPDATE SET "
        "device_name=%Q, vendor_id=%u, backend_type=%Q, "
        "global_mem_bytes=%llu, max_compute_units=%u, last_heartbeat=%lld",
        node_id, device_index, name.c_str(), vendor_id, backend_type.c_str(),
        (unsigned long long)global_mem_bytes, max_compute_units, (long long)time(nullptr),
        name.c_str(), vendor_id, backend_type.c_str(),
        (unsigned long long)global_mem_bytes, max_compute_units, (long long)time(nullptr));
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::getNodeGpuDevices(uint32_t node_id, std::vector<DBGpuDeviceRow>& devices) {
    devices.clear();
    char* sql = sqlite3_mprintf(
        "SELECT id, node_id, device_index, device_name, vendor_id, backend_type, "
        "global_mem_bytes, max_compute_units, status, "
        "IFNULL(current_task_id,0), IFNULL(current_sub_job_id,0), "
        "IFNULL(error_count,0) "
        "FROM node_gpu_devices WHERE node_id=%u ORDER BY device_index", node_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        DBGpuDeviceRow d;
        d.id = (uint32_t)sqlite3_column_int64(stmt, 0);
        d.node_id = (uint32_t)sqlite3_column_int64(stmt, 1);
        d.device_index = sqlite3_column_int(stmt, 2);
        d.device_name = (const char*)sqlite3_column_text(stmt, 3) ?: "";
        d.vendor_id = (uint32_t)sqlite3_column_int(stmt, 4);
        d.backend_type = (const char*)sqlite3_column_text(stmt, 5) ?: "";
        d.global_mem_bytes = (uint64_t)sqlite3_column_int64(stmt, 6);
        d.max_compute_units = (uint32_t)sqlite3_column_int(stmt, 7);
        d.status = (uint8_t)sqlite3_column_int(stmt, 8);
        d.current_task_id = (uint32_t)sqlite3_column_int(stmt, 9);
        d.current_sub_job_id = (uint32_t)sqlite3_column_int(stmt, 10);
        d.error_count = sqlite3_column_int(stmt, 11);
        devices.push_back(d);
    }
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::claimGpuForTask(uint32_t node_id, uint64_t required_vram_bytes,
                                            uint32_t task_id, uint32_t sub_job_id,
                                            uint32_t& gpu_device_id) {
    char* sql = sqlite3_mprintf(
        "UPDATE node_gpu_devices SET status=1, current_task_id=%u, current_sub_job_id=%u "
        "WHERE node_id=%u AND status=0 AND global_mem_bytes>=%llu "
        "AND id=(SELECT id FROM node_gpu_devices WHERE node_id=%u AND status=0 "
        "AND global_mem_bytes>=%llu ORDER BY device_index LIMIT 1)",
        task_id, sub_job_id, node_id, (unsigned long long)required_vram_bytes,
        node_id, (unsigned long long)required_vram_bytes);
    bool ok = exec(sql);
    sqlite3_free(sql);
    if (!ok) return false;

    int changes = sqlite3_changes(db_);
    if (changes == 0) return false;

    sql = sqlite3_mprintf(
        "SELECT id FROM node_gpu_devices WHERE node_id=%u AND status=1 AND current_task_id=%u "
        "ORDER BY device_index LIMIT 1", node_id, task_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    if (sqlite3_step(stmt) == SQLITE_ROW)
        gpu_device_id = (uint32_t)sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return gpu_device_id > 0;
}

bool OrchestratorDBSQLite::releaseGpu(uint32_t gpu_device_id) {
    char* sql = sqlite3_mprintf(
        "UPDATE node_gpu_devices SET status=0, current_task_id=NULL, current_sub_job_id=NULL WHERE id=%u",
        gpu_device_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

int OrchestratorDBSQLite::getIdleGpuCount(uint32_t node_id) {
    char* sql = sqlite3_mprintf(
        "SELECT COUNT(*) FROM node_gpu_devices WHERE node_id=%u AND status=0", node_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return 0; }
    sqlite3_free(sql);
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return count;
}

bool OrchestratorDBSQLite::updateGpuHeartbeat(uint32_t gpu_device_id, float, float, uint64_t) {
    char* sql = sqlite3_mprintf(
        "UPDATE node_gpu_devices SET last_heartbeat=%lld WHERE id=%u",
        (long long)time(nullptr), gpu_device_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

bool OrchestratorDBSQLite::markGpuError(uint32_t gpu_device_id, const std::string&) {
    char* sql = sqlite3_mprintf(
        "UPDATE node_gpu_devices SET error_count=error_count+1, "
        "status=CASE WHEN error_count>=2 THEN 3 ELSE 2 END WHERE id=%u",
        gpu_device_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

int OrchestratorDBSQLite::cleanupStaleNodes(int timeout_seconds) {
    int64_t cutoff = (int64_t)time(nullptr) - timeout_seconds;
    // Чистим и online (1) и busy (2) узлы, которые не отвечали > timeout
    char* sql = sqlite3_mprintf(
        "DELETE FROM nodes WHERE status IN (1,2) AND last_seen < %lld", cutoff);
    int removed = 0;
    bool ok = exec(sql);
    if (ok) removed = sqlite3_changes(db_);
    sqlite3_free(sql);
    if (removed > 0)
        OLOG_INFO("[SQLite] Cleaned up %d stale nodes (timeout=%ds)", removed, timeout_seconds);
    return removed;
}

// ── Node capabilities ──────────────────────────────────────────────────

bool OrchestratorDBSQLite::updateNodeCapabilities(uint32_t node_id, uint64_t ram_bytes,
                                                   uint64_t gpu_mem_bytes, uint32_t cpu_cores) {
    char* sql = sqlite3_mprintf(
        "UPDATE nodes SET ram_bytes=%llu, gpu_mem_bytes=%llu, cpu_cores=%u WHERE id=%u",
        (unsigned long long)ram_bytes, (unsigned long long)gpu_mem_bytes, cpu_cores, node_id);
    bool ok = exec(sql);
    sqlite3_free(sql);
    return ok;
}

// ── Validation ─────────────────────────────────────────────────────────

bool OrchestratorDBSQLite::getSubJobResults(uint32_t sub_job_id,
                                             std::vector<std::string>& result_jsons,
                                             std::vector<uint32_t>& node_ids) {
    result_jsons.clear(); node_ids.clear();
    char* sql = sqlite3_mprintf(
        "SELECT result_data, node_id FROM sub_jobs WHERE id=%u AND result_data IS NOT NULL", sub_job_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* rd = (const char*)sqlite3_column_text(stmt, 0);
        if (rd) result_jsons.push_back(rd);
        node_ids.push_back((uint32_t)sqlite3_column_int64(stmt, 1));
    }
    sqlite3_finalize(stmt);
    return true;
}

// ── Validation (Stage 3) ────────────────────────────────────────────────

bool OrchestratorDBSQLite::updateSubJobValidation(uint32_t sub_job_id,
                                                    uint8_t validation_status, float deviation) {
    char* sql = sqlite3_mprintf(
        "UPDATE sub_jobs SET validation_status=%u, deviation_from_consensus=%f WHERE id=%u",
        validation_status, deviation, sub_job_id);
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

bool OrchestratorDBSQLite::updateTaskRequirements(uint32_t task_id,
                                                    uint64_t est_ram, uint64_t est_gpu) {
    char* sql = sqlite3_mprintf(
        "UPDATE tasks SET est_ram_bytes=%llu, est_gpu_mem_bytes=%llu WHERE id=%u",
        (unsigned long long)est_ram, (unsigned long long)est_gpu, task_id);
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

// ── Evolution DB (Stage 4) ──────────────────────────────────────────────

bool OrchestratorDBSQLite::createEvolutionRun(uint32_t task_id, uint32_t population_size,
                                                uint32_t generations, uint32_t& run_id) {
    char* sql = sqlite3_mprintf(
        "INSERT INTO evolution_runs (task_id, population_size, generations, status) "
        "VALUES (%u, %u, %u, 0)", task_id, population_size, generations);
    char* err = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &err) != SQLITE_OK) {
        if (err) sqlite3_free(err);
        sqlite3_free(sql);
        return false;
    }
    run_id = (uint32_t)sqlite3_last_insert_rowid(db_);
    sqlite3_free(sql);
    return run_id > 0;
}

bool OrchestratorDBSQLite::saveGenome(uint32_t run_id, uint32_t generation, uint32_t genome_index,
                                        const std::string& genes_json, float fitness) {
    char* sql = sqlite3_mprintf(
        "INSERT INTO evolution_genomes (run_id, generation, genome_index, genes, fitness) "
        "VALUES (%u, %u, %u, %Q, %f)",
        run_id, generation, genome_index, genes_json.c_str(), fitness);
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

bool OrchestratorDBSQLite::updateEvolutionRun(uint32_t run_id, uint32_t current_gen,
                                                float best_fitness, uint8_t status) {
    char* sql = sqlite3_mprintf(
        "UPDATE evolution_runs SET current_gen=%u, best_fitness=%f, status=%u WHERE id=%u",
        current_gen, best_fitness, status, run_id);
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

// ── Ontogenesis chain (Stage 5) ─────────────────────────────────────────

bool OrchestratorDBSQLite::getSubJobIndex(uint32_t sub_job_id, uint32_t& sub_job_index) {
    char* sql = sqlite3_mprintf("SELECT sub_job_index FROM sub_jobs WHERE id=%u", sub_job_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); return false; }
    sqlite3_free(sql);
    if (sqlite3_step(stmt) == SQLITE_ROW)
        sub_job_index = (uint32_t)sqlite3_column_int64(stmt, 0);
    else
        sub_job_index = 0;
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::updateSubJobParams(uint32_t sub_job_id, const std::string& params_json) {
    char* sql = sqlite3_mprintf("UPDATE sub_jobs SET params_json=%Q WHERE id=%u",
                                 params_json.c_str(), sub_job_id);
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

// ── Volunteers & Leaderboard (Stage 6) ──────────────────────────────────

bool OrchestratorDBSQLite::registerVolunteer(uint32_t node_id, const std::string& display_name) {
    char* sql = sqlite3_mprintf(
        "INSERT OR REPLACE INTO volunteers (node_id, display_name, joined_at) "
        "VALUES (%u, %Q, datetime('now'))", node_id, display_name.c_str());
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

bool OrchestratorDBSQLite::addContribution(uint32_t node_id, uint32_t task_id, uint32_t sub_job_id,
                                             uint64_t ticks, int points) {
    // Вставка в историю
    char* sql = sqlite3_mprintf(
        "INSERT INTO contribution_history (volunteer_id, task_id, sub_job_id, ticks_completed, points_earned) "
        "SELECT id, %u, %u, %llu, %d FROM volunteers WHERE node_id=%u",
        task_id, sub_job_id, (unsigned long long)ticks, points, node_id);
    char* err = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &err) != SQLITE_OK) {
        if (err) sqlite3_free(err);
        sqlite3_free(sql);
        return false;
    }
    sqlite3_free(sql);

    // Обновление счётчиков волонтёра
    int rc;
    sql = sqlite3_mprintf(
        "UPDATE volunteers SET total_tasks = total_tasks + 1, "
        "total_ticks = total_ticks + %llu, total_points = total_points + %d "
        "WHERE node_id=%u",
        (unsigned long long)ticks, points, node_id);
    rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    sqlite3_free(sql);
    if (err) { sqlite3_free(err); return false; }
    return rc == SQLITE_OK;
}

bool OrchestratorDBSQLite::getLeaderboard(int limit, std::string& json) {
    char* sql = sqlite3_mprintf(
        "SELECT display_name, total_tasks, total_ticks, total_points, badges "
        "FROM volunteers ORDER BY total_points DESC LIMIT %d", limit);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); json = "[]"; return true; }
    sqlite3_free(sql);
    std::string sb = "[";
    int rank = 1;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (rank > 1) sb += ",";
        const char* name = (const char*)sqlite3_column_text(stmt, 0);
        const char* badges = (const char*)sqlite3_column_text(stmt, 4);
        sb += "{\"rank\":" + std::to_string(rank++) + ","
            "\"name\":\"" + (name ? std::string(name) : "Anonymous") + "\","
            "\"tasks\":" + std::to_string(sqlite3_column_int64(stmt, 1)) + ","
            "\"ticks\":" + std::to_string(sqlite3_column_int64(stmt, 2)) + ","
            "\"points\":" + std::to_string(sqlite3_column_int64(stmt, 3)) + ","
            "\"badges\":" + (badges ? std::string(badges) : "[]") + "}";
    }
    sb += "]";
    json = sb;
    sqlite3_finalize(stmt);
    return true;
}

bool OrchestratorDBSQLite::getVolunteerStats(uint32_t node_id, std::string& json) {
    char* sql = sqlite3_mprintf(
        "SELECT display_name, total_tasks, total_ticks, total_points, badges, joined_at "
        "FROM volunteers WHERE node_id=%u", node_id);
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) { sqlite3_free(sql); json = "{}"; return true; }
    sqlite3_free(sql);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* name = (const char*)sqlite3_column_text(stmt, 0);
        const char* badges = (const char*)sqlite3_column_text(stmt, 4);
        const char* joined = (const char*)sqlite3_column_text(stmt, 5);
        json = "{\"name\":\"" + (name ? std::string(name) : "Anonymous") + "\","
            "\"tasks\":" + std::to_string(sqlite3_column_int64(stmt, 1)) + ","
            "\"ticks\":" + std::to_string(sqlite3_column_int64(stmt, 2)) + ","
            "\"points\":" + std::to_string(sqlite3_column_int64(stmt, 3)) + ","
            "\"badges\":" + (badges ? std::string(badges) : "[]") + ","
            "\"joined\":\"" + (joined ? std::string(joined) : "") + "\"}";
    } else {
        json = "{}";
    }
    sqlite3_finalize(stmt);
    return true;
}
