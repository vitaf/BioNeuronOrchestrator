// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_db.h"
#include "common/orch_protocol.h"
#include "common/orch_log.h"
#include "common/json_parser.h"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sys/stat.h>

OrchestratorDB::OrchestratorDB() {
    mysql_ = mysql_init(nullptr);
}

OrchestratorDB::~OrchestratorDB() {
    disconnect();
}

bool OrchestratorDB::connect(const OrchestratorConfig& cfg) {
    if (!mysql_) return false;

    if (!mysql_real_connect(mysql_, cfg.db_host.c_str(), cfg.db_user.c_str(),
                            cfg.db_password.empty() ? nullptr : cfg.db_password.c_str(),
                            cfg.db_name.c_str(), cfg.db_port, nullptr, 0)) {
        OLOG_ERROR("[OrchestratorDB] MySQL connect failed: %s", mysql_error(mysql_));
        return false;
    }
    mysql_set_character_set(mysql_, "utf8mb4");
    connected_ = true;
    OLOG_INFO("[OrchestratorDB] Connected to %s:%u/%s", cfg.db_host.c_str(), cfg.db_port, cfg.db_name.c_str());
    return true;
}

void OrchestratorDB::disconnect() {
    if (mysql_) {
        mysql_close(mysql_);
        mysql_ = nullptr;
    }
    connected_ = false;
}

std::string OrchestratorDB::escape(const std::string& s) {
    if (!mysql_ || s.empty()) return s;
    std::string out(s.size() * 2 + 1, '\0');
    mysql_real_escape_string(mysql_, &out[0], s.c_str(), s.size());
    out.resize(strlen(out.c_str()));
    return out;
}

bool OrchestratorDB::execQuery(const char* sql) {
    if (mysql_query(mysql_, sql) != 0) {
        OLOG_ERROR("[OrchestratorDB] Query failed: %s -- SQL: %s", mysql_error(mysql_), sql);
        return false;
    }
    return true;
}

// ── Узлы ──

bool OrchestratorDB::registerNode(const orch::NodeInfo& info, uint32_t& node_id) {
    char sql[1024];
    snprintf(sql, sizeof(sql),
        "INSERT INTO nodes (node_key, node_type, hostname, gpu_count, status, last_seen) "
        "VALUES ('%s', %u, '%s', %u, %u, NOW()) "
        "ON DUPLICATE KEY UPDATE hostname='%s', gpu_count=%u, status=%u, last_seen=NOW()",
        escape(info.node_key).c_str(), info.node_type,
        escape(info.hostname).c_str(), info.gpu_count,
        orch::NODE_ONLINE,
        escape(info.hostname).c_str(), info.gpu_count, orch::NODE_ONLINE);

    if (!execQuery(sql)) return false;

    // Получить id (новый или существующий)
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (res) { mysql_free_result(res); } // INSERT ... ON DUPLICATE KEY UPDATE может вернуть результат

    snprintf(sql, sizeof(sql), "SELECT id, node_type FROM nodes WHERE node_key='%s'",
             escape(info.node_key).c_str());
    if (!execQuery(sql)) return false;

    res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        node_id = (uint32_t)strtoul(row[0], nullptr, 10);
    }
    mysql_free_result(res);
    return row != nullptr;
}

bool OrchestratorDB::updateNodeStatus(uint32_t node_id, uint8_t status, uint32_t task_id) {
    char sql[256];
    snprintf(sql, sizeof(sql),
        "UPDATE nodes SET status=%u, last_seen=NOW() WHERE id=%u", status, node_id);
    (void)task_id;
    return execQuery(sql);
}

bool OrchestratorDB::updateNodeHeartbeat(uint32_t node_id, float cpu_load, float gpu_load, uint64_t mem_used) {
    char sql[256];
    snprintf(sql, sizeof(sql),
        "UPDATE nodes SET status=%u, last_seen=NOW() WHERE id=%u",
        orch::NODE_ONLINE, node_id);
    (void)cpu_load; (void)gpu_load; (void)mem_used;
    return execQuery(sql);
}

bool OrchestratorDB::getNodeByKey(const char* node_key, uint32_t& node_id, uint8_t& node_type) {
    char sql[256];
    snprintf(sql, sizeof(sql), "SELECT id, node_type, status FROM nodes WHERE node_key='%s'",
             escape(node_key).c_str());
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        node_id = (uint32_t)strtoul(row[0], nullptr, 10);
        node_type = (uint8_t)strtoul(row[1], nullptr, 10);
    }
    mysql_free_result(res);
    return row != nullptr;
}

// ── Задачи ──

bool OrchestratorDB::createTask(const orch::TaskParams& params,
                                 const std::string& params_json,
                                 const std::string& bion_url,
                                 uint32_t owner_id,
                                 uint32_t& task_id) {
    char sql[8192];
    std::string escaped_params = escape(params_json);
    std::string escaped_bion = escape(bion_url);
    snprintf(sql, sizeof(sql),
        "INSERT INTO tasks (owner_id, task_type, params, priority, status, redundancy, timeout_s) "
        "VALUES (%u, %u, '%s', %u, %u, %u, %u)",
        owner_id, params.task_type, escaped_params.c_str(),
        params.priority, orch::TASK_PENDING,
        params.redundancy, params.timeout_s);
    if (!execQuery(sql)) return false;
    task_id = (uint32_t)mysql_insert_id(mysql_);
    return true;
}

bool OrchestratorDB::claimNextTask(uint32_t node_id, uint8_t node_type,
                                    uint32_t& task_id, std::string& params_json,
                                    std::string& bion_url) {
    (void)node_type;
    // Найти самую приоритетную pending-задачу
    if (!execQuery("SELECT id, params FROM tasks WHERE status=0 ORDER BY priority DESC, created_at ASC LIMIT 1"))
        return false;

    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res || mysql_num_rows(res) == 0) {
        if (res) mysql_free_result(res);
        return false; // нет задач
    }
    MYSQL_ROW row = mysql_fetch_row(res);
    task_id = (uint32_t)strtoul(row[0], nullptr, 10);
    params_json = row[1] ? row[1] : "";
    bion_url = json_parser::get_string(params_json, "bion_url");
    mysql_free_result(res);

    // Обновить статус на claimed
    char sql[256];
    snprintf(sql, sizeof(sql), "UPDATE tasks SET status=%u WHERE id=%u",
             orch::TASK_CLAIMED, task_id);
    execQuery(sql);

    // Создать запись в task_results
    snprintf(sql, sizeof(sql),
        "INSERT INTO task_results (task_id, node_id, status, started_at) "
        "VALUES (%u, %u, %u, NOW())",
        task_id, node_id, orch::TASK_RUNNING);
    execQuery(sql);

    return true;
}

bool OrchestratorDB::updateTaskStatus(uint32_t task_id, uint8_t status) {
    char sql[256];
    if (status == orch::TASK_DONE || status == orch::TASK_FAILED) {
        snprintf(sql, sizeof(sql),
            "UPDATE tasks SET status=%u, completed_at=NOW() WHERE id=%u", status, task_id);
    } else {
        snprintf(sql, sizeof(sql), "UPDATE tasks SET status=%u WHERE id=%u", status, task_id);
    }
    return execQuery(sql);
}

bool OrchestratorDB::getTaskInfo(uint32_t task_id, orch::TaskStatus& info) {
    memset(&info, 0, sizeof(info));
    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT t.id, t.task_type, t.status, t.created_at, t.completed_at, "
        "  COUNT(tr.id), SUM(tr.status=3), SUM(tr.status=4) "
        "FROM tasks t LEFT JOIN task_results tr ON t.id=tr.task_id "
        "WHERE t.id=%u GROUP BY t.id", task_id);
    if (!execQuery(sql)) return false;

    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res || mysql_num_rows(res) == 0) {
        if (res) mysql_free_result(res);
        return false;
    }
    MYSQL_ROW row = mysql_fetch_row(res);
    info.task_id = (uint32_t)strtoul(row[0], nullptr, 10);
    info.task_type = (uint8_t)strtoul(row[1], nullptr, 10);
    info.status = (uint8_t)strtoul(row[2], nullptr, 10);
    info.created_at = (uint64_t)strtoull(row[3] ? row[3] : "0", nullptr, 10);
    info.completed_at = (uint64_t)strtoull(row[4] ? row[4] : "0", nullptr, 10);
    info.total_subtasks = (uint32_t)strtoul(row[5], nullptr, 10);
    info.completed_subtasks = (uint32_t)strtoul(row[6], nullptr, 10);
    info.failed_subtasks = (uint32_t)strtoul(row[7], nullptr, 10);
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::getPendingTaskCount(uint32_t& count) {
    if (!execQuery("SELECT COUNT(*) FROM tasks WHERE status=0")) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    count = (uint32_t)strtoul(row[0], nullptr, 10);
    mysql_free_result(res);
    return true;
}

// ── Результаты ──

bool OrchestratorDB::submitResult(uint32_t task_id, uint32_t node_id,
                                   uint8_t status, const std::string& result_json,
                                   const std::string& bexp_url, const std::string& error_msg) {
    char sql[16384];
    std::string escaped_result = escape(result_json);
    std::string escaped_bexp = escape(bexp_url);
    std::string escaped_error = escape(error_msg);
    snprintf(sql, sizeof(sql),
        "UPDATE task_results SET status=%u, result_data='%s', bexp_url='%s', "
        "error_msg='%s', finished_at=NOW() "
        "WHERE task_id=%u AND node_id=%u",
        status, escaped_result.c_str(), escaped_bexp.c_str(), escaped_error.c_str(),
        task_id, node_id);
    return execQuery(sql);
}

bool OrchestratorDB::getTaskResults(uint32_t task_id, std::string& combined_json) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT result_data FROM task_results WHERE task_id=%u AND status=3", task_id);
    if (!execQuery(sql)) return false;

    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;

    combined_json = "[";
    MYSQL_ROW row;
    bool first = true;
    while ((row = mysql_fetch_row(res))) {
        if (!first) combined_json += ",";
        combined_json += row[0] ? row[0] : "null";
        first = false;
    }
    combined_json += "]";
    mysql_free_result(res);
    return true;
}

// ── Дашборд ──

bool OrchestratorDB::getAllNodes(std::vector<DBNodeRow>& nodes) {
    if (!connected_ || !mysql_) return false;
    if (mysql_query(mysql_, "SELECT id,node_key,node_type,hostname,status,"
                  "COALESCE(last_seen,'-') FROM nodes ORDER BY id") != 0)
        return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        DBNodeRow nr;
        nr.id       = row[0] ? (uint32_t)std::stoul(row[0]) : 0;
        nr.key      = row[1] ? std::string(row[1]).substr(0,12)+"..." : "-";
        nr.type     = row[2] ? (uint8_t)std::stoul(row[2]) : 0;
        nr.hostname = row[3] ? row[3] : "-";
        nr.status   = row[4] ? (uint8_t)std::stoul(row[4]) : 0;
        nr.last_seen= row[5] ? row[5] : "-";
        nodes.push_back(nr);
    }
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::getRecentTasks(std::vector<DBTaskRow>& tasks, int limit) {
    if (!connected_ || !mysql_) return false;
    char sql[256];
    snprintf(sql, sizeof(sql),
        "SELECT id,task_type,status,COALESCE(created_at,'-'),priority "
        "FROM tasks ORDER BY id DESC LIMIT %d", limit);
    if (mysql_query(mysql_, sql) != 0) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        DBTaskRow tr;
        tr.id       = row[0] ? (uint32_t)std::stoul(row[0]) : 0;
        tr.type     = row[1] ? (uint8_t)std::stoul(row[1]) : 0;
        tr.status   = row[2] ? (uint8_t)std::stoul(row[2]) : 0;
        tr.created  = row[3] ? row[3] : "-";
        tr.priority = row[4] ? std::stoi(row[4]) : 0;
        tasks.push_back(tr);
    }
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::getPendingTasks(std::vector<DBTaskInfo>& tasks) {
    if (!connected_ || !mysql_) return false;
    if (mysql_query(mysql_, "SELECT id,task_type,priority FROM tasks WHERE status=0 "
                  "ORDER BY priority DESC, created_at ASC LIMIT 100") != 0)
        return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        DBTaskInfo tr;
        tr.id       = row[0] ? (uint32_t)std::stoul(row[0]) : 0;
        tr.type     = row[1] ? (uint8_t)std::stoul(row[1]) : 0;
        tr.priority = row[2] ? std::stoi(row[2]) : 0;
        tr.status   = 0;
        tasks.push_back(tr);
    }
    mysql_free_result(res);
    return true;
}

int OrchestratorDB::requeueTimeouts() {
    if (!connected_ || !mysql_) return 0;
    // Найти task_results где статус claimed/running и started_at старше timeout_s
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE task_results SET status=1 WHERE status IN (1,2) "
        "AND started_at < NOW() - INTERVAL 1 HOUR");
    if (mysql_query(mysql_, sql) != 0) return 0;
    int count = (int)mysql_affected_rows(mysql_);
    // Вернуть родительские задачи в pending
    snprintf(sql, sizeof(sql),
        "UPDATE tasks SET status=0 WHERE id IN "
        "(SELECT DISTINCT task_id FROM task_results WHERE status=1 "
        " AND started_at IS NOT NULL)");
    execQuery(sql);
    return count;
}

int OrchestratorDB::cleanupStaleNodes(int timeout_seconds) {
    if (!connected_ || !mysql_) return 0;
    char sql[512];
    snprintf(sql, sizeof(sql),
        "DELETE FROM nodes WHERE status IN (1,2) "
        "AND last_seen < NOW() - INTERVAL %d SECOND", timeout_seconds);
    if (mysql_query(mysql_, sql) != 0) return 0;
    int removed = (int)mysql_affected_rows(mysql_);
    if (removed > 0)
        OLOG_INFO("[MySQL] Cleaned up %d stale nodes (timeout=%ds)", removed, timeout_seconds);
    return removed;
}

// ── Sub-jobs (Stage 1) ──

bool OrchestratorDB::createSubJob(uint32_t task_id, uint32_t sub_job_index,
                                   const std::string& params_json, uint32_t& sub_job_id) {
    char sql[16384];
    snprintf(sql, sizeof(sql),
        "INSERT INTO sub_jobs (task_id, sub_job_index, params_json, status) "
        "VALUES (%u, %u, '%s', %u)",
        task_id, sub_job_index, escape(params_json).c_str(), orch::SUBJOB_PENDING);
    if (!execQuery(sql)) return false;
    sub_job_id = (uint32_t)mysql_insert_id(mysql_);
    return true;
}

bool OrchestratorDB::claimNextSubJob(uint32_t task_id, uint32_t node_id,
                                      uint32_t& sub_job_id, uint32_t& sub_job_index,
                                      std::string& params_json) {
    char sql[1024];
    snprintf(sql, sizeof(sql),
        "SELECT id, sub_job_index, params_json FROM sub_jobs "
        "WHERE task_id=%u AND status=%u ORDER BY sub_job_index ASC LIMIT 1",
        task_id, orch::SUBJOB_PENDING);
    if (!execQuery(sql)) return false;

    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res || mysql_num_rows(res) == 0) {
        if (res) mysql_free_result(res);
        return false;
    }
    MYSQL_ROW row = mysql_fetch_row(res);
    sub_job_id = (uint32_t)strtoul(row[0], nullptr, 10);
    sub_job_index = (uint32_t)strtoul(row[1], nullptr, 10);
    params_json = row[2] ? row[2] : "";
    mysql_free_result(res);

    // Обновить статус на claimed
    snprintf(sql, sizeof(sql),
        "UPDATE sub_jobs SET status=%u, node_id=%u, started_at=NOW() WHERE id=%u",
        orch::SUBJOB_CLAIMED, node_id, sub_job_id);
    execQuery(sql);
    return true;
}

bool OrchestratorDB::submitSubJobResult(uint32_t sub_job_id, uint32_t node_id,
                                         uint8_t status, const std::string& result_json,
                                         const std::string& error_msg) {
    char sql[16384];
    snprintf(sql, sizeof(sql),
        "UPDATE sub_jobs SET status=%u, result_data='%s', error_msg='%s', "
        "finished_at=NOW() WHERE id=%u AND node_id=%u",
        status, escape(result_json).c_str(), escape(error_msg).c_str(),
        sub_job_id, node_id);
    return execQuery(sql);
}

bool OrchestratorDB::getSubJobCounts(uint32_t task_id, uint32_t& total,
                                      uint32_t& completed, uint32_t& failed) {
    total = completed = failed = 0;
    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT COUNT(*), SUM(status=%u), SUM(status=%u) FROM sub_jobs WHERE task_id=%u",
        orch::SUBJOB_DONE, orch::SUBJOB_FAILED, task_id);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        total     = (uint32_t)strtoul(row[0], nullptr, 10);
        completed = (uint32_t)strtoul(row[1], nullptr, 10);
        failed    = (uint32_t)strtoul(row[2], nullptr, 10);
    }
    mysql_free_result(res);
    return true;
}

// ── Node capabilities (Stage 2) ──

bool OrchestratorDB::updateNodeCapabilities(uint32_t node_id, uint64_t ram_bytes,
                                             uint64_t gpu_mem_bytes, uint32_t cpu_cores) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE nodes SET ram_bytes=%lu, gpu_mem_bytes=%lu, cpu_cores=%u WHERE id=%u",
        (unsigned long)ram_bytes, (unsigned long)gpu_mem_bytes, cpu_cores, node_id);
    return execQuery(sql);
}

bool OrchestratorDB::getNodeCapabilities(uint32_t node_id, uint64_t& ram_bytes,
                                          uint64_t& gpu_mem_bytes, uint32_t& cpu_cores) {
    ram_bytes = gpu_mem_bytes = 0; cpu_cores = 1;
    char sql[256];
    snprintf(sql, sizeof(sql),
        "SELECT ram_bytes, gpu_mem_bytes, cpu_cores FROM nodes WHERE id=%u", node_id);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        ram_bytes = (uint64_t)strtoull(row[0] ? row[0] : "0", nullptr, 10);
        gpu_mem_bytes = (uint64_t)strtoull(row[1] ? row[1] : "0", nullptr, 10);
        cpu_cores = (uint32_t)strtoul(row[2] ? row[2] : "1", nullptr, 10);
    }
    mysql_free_result(res);
    return row != nullptr;
}

bool OrchestratorDB::updateTaskRequirements(uint32_t task_id, uint64_t est_ram, uint64_t est_gpu) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE tasks SET est_ram_bytes=%lu, est_gpu_mem_bytes=%lu WHERE id=%u",
        (unsigned long)est_ram, (unsigned long)est_gpu, task_id);
    return execQuery(sql);
}

// ── Validation (Stage 3) ──

bool OrchestratorDB::getSubJobResults(uint32_t sub_job_id,
                                       std::vector<std::string>& result_jsons,
                                       std::vector<uint32_t>& node_ids) {
    result_jsons.clear(); node_ids.clear();
    char sql[512];
    // Получаем sub_job_index для поиска дубликатов (redundancy > 1)
    snprintf(sql, sizeof(sql),
        "SELECT sj2.result_data, sj2.node_id FROM sub_jobs sj1 "
        "JOIN sub_jobs sj2 ON sj1.task_id=sj2.task_id AND sj1.sub_job_index=sj2.sub_job_index "
        "WHERE sj1.id=%u AND sj2.status=%u AND sj2.result_data IS NOT NULL",
        sub_job_id, orch::SUBJOB_DONE);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        if (row[0]) result_jsons.push_back(row[0]);
        if (row[1]) node_ids.push_back((uint32_t)strtoul(row[1], nullptr, 10));
    }
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::updateSubJobValidation(uint32_t sub_job_id, uint8_t validation_status,
                                             float deviation) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE sub_jobs SET validation_status=%u, deviation_from_consensus=%.6f WHERE id=%u",
        validation_status, deviation, sub_job_id);
    return execQuery(sql);
}

// ── Volunteers & Leaderboard (Stage 6) ──

bool OrchestratorDB::registerVolunteer(uint32_t node_id, const std::string& display_name) {
    char sql[1024];
    snprintf(sql, sizeof(sql),
        "INSERT INTO volunteers (node_id, display_name) VALUES (%u, '%s') "
        "ON DUPLICATE KEY UPDATE display_name='%s'",
        node_id, escape(display_name).c_str(), escape(display_name).c_str());
    return execQuery(sql);
}

bool OrchestratorDB::addContribution(uint32_t node_id, uint32_t task_id, uint32_t sub_job_id,
                                      uint64_t ticks, int points) {
    // Найти volunteer_id по node_id
    char sql[512];
    snprintf(sql, sizeof(sql), "SELECT id FROM volunteers WHERE node_id=%u", node_id);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res || mysql_num_rows(res) == 0) {
        if (res) mysql_free_result(res);
        return false;
    }
    MYSQL_ROW row = mysql_fetch_row(res);
    uint32_t vol_id = (uint32_t)strtoul(row[0], nullptr, 10);
    mysql_free_result(res);

    // Добавить запись вклада
    snprintf(sql, sizeof(sql),
        "INSERT INTO contribution_history (volunteer_id, task_id, sub_job_id, ticks_completed, points_earned) "
        "VALUES (%u, %u, %u, %lu, %d)",
        vol_id, task_id, sub_job_id, (unsigned long)ticks, points);
    if (!execQuery(sql)) return false;

    // Обновить агрегированную статистику волонтёра
    snprintf(sql, sizeof(sql),
        "UPDATE volunteers SET total_tasks=total_tasks+1, "
        "total_ticks=total_ticks+%lu, total_points=total_points+%d WHERE id=%u",
        (unsigned long)ticks, points, vol_id);
    execQuery(sql);

    // Проверка бейджей
    snprintf(sql, sizeof(sql),
        "SELECT total_tasks, total_ticks FROM volunteers WHERE id=%u", vol_id);
    if (execQuery(sql)) {
        res = mysql_store_result(mysql_);
        if (res && (row = mysql_fetch_row(res))) {
            int tasks = atoi(row[0] ? row[0] : "0");
            uint64_t tcks = (uint64_t)strtoull(row[1] ? row[1] : "0", nullptr, 10);
            std::string badges;
            if (tasks >= 1) badges += "\"First Contribution\"";
            if (tasks >= 10) badges += (badges.empty()?"":",") + std::string("\"10 Tasks\"");
            if (tcks >= 100000) badges += (badges.empty()?"":",") + std::string("\"100K Ticks\"");
            if (tcks >= 1000000) badges += (badges.empty()?"":",") + std::string("\"1M Ticks\"");
            if (!badges.empty()) {
                snprintf(sql, sizeof(sql),
                    "UPDATE volunteers SET badges='[%s]' WHERE id=%u", badges.c_str(), vol_id);
                execQuery(sql);
            }
        }
        if (res) mysql_free_result(res);
    }
    return true;
}

bool OrchestratorDB::getLeaderboard(int limit, std::string& json) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT v.display_name, v.total_points, v.total_tasks, v.total_ticks, "
        "COALESCE(v.badges,'[]'), v.node_id "
        "FROM volunteers v ORDER BY v.total_points DESC LIMIT %d", limit);
    if (!execQuery(sql)) { json = "[]"; return false; }

    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) { json = "[]"; return false; }

    json = "[";
    MYSQL_ROW row;
    int rank = 0;
    bool first = true;
    while ((row = mysql_fetch_row(res))) {
        rank++;
        if (!first) json += ","; first = false;
        char buf[1024];
        snprintf(buf, sizeof(buf),
            "{\"rank\":%d,\"name\":\"%s\",\"points\":%d,\"tasks\":%d,"
            "\"ticks\":%s,\"badges\":%s,\"node_id\":%s}",
            rank,
            row[0] ? row[0] : "Anonymous",
            row[1] ? atoi(row[1]) : 0,
            row[2] ? atoi(row[2]) : 0,
            row[3] ? row[3] : "0",
            row[4] ? row[4] : "[]",
            row[5] ? row[5] : "0");
        json += buf;
    }
    json += "]";
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::getVolunteerStats(uint32_t node_id, std::string& json) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "SELECT display_name, total_points, total_tasks, total_ticks, "
        "COALESCE(badges,'[]') FROM volunteers WHERE node_id=%u", node_id);
    if (!execQuery(sql)) { json = "{\"error\":\"not found\"}"; return false; }

    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res || mysql_num_rows(res) == 0) {
        if (res) mysql_free_result(res);
        json = "{\"error\":\"not found\"}";
        return false;
    }
    MYSQL_ROW row = mysql_fetch_row(res);
    char buf[1024];
    snprintf(buf, sizeof(buf),
        "{\"name\":\"%s\",\"total_points\":%d,\"total_tasks\":%d,"
        "\"total_ticks\":%s,\"badges\":%s}",
        row[0] ? row[0] : "Anonymous",
        row[1] ? atoi(row[1]) : 0,
        row[2] ? atoi(row[2]) : 0,
        row[3] ? row[3] : "0",
        row[4] ? row[4] : "[]");
    json = buf;
    mysql_free_result(res);
    return true;
}

// ── Per-GPU device management ──────────────────────────────────────────

bool OrchestratorDB::upsertGpuDevice(uint32_t node_id, uint32_t device_index,
                                      const std::string& name, uint32_t vendor_id,
                                      const std::string& backend_type,
                                      uint64_t global_mem_bytes, uint32_t max_compute_units) {
    char sql[1024];
    snprintf(sql, sizeof(sql),
        "INSERT INTO node_gpu_devices "
        "(node_id, device_index, device_name, vendor_id, backend_type, "
        " global_mem_bytes, max_compute_units, status) "
        "VALUES (%u, %u, '%s', %u, '%s', %lu, %u, 0) "
        "ON DUPLICATE KEY UPDATE "
        "device_name='%s', vendor_id=%u, backend_type='%s', "
        "global_mem_bytes=%lu, max_compute_units=%u, last_heartbeat=NOW()",
        node_id, device_index, escape(name).c_str(), vendor_id,
        escape(backend_type).c_str(),
        (unsigned long)global_mem_bytes, max_compute_units,
        escape(name).c_str(), vendor_id, escape(backend_type).c_str(),
        (unsigned long)global_mem_bytes, max_compute_units);
    return execQuery(sql);
}

bool OrchestratorDB::getNodeGpuDevices(uint32_t node_id,
                                        std::vector<DBGpuDeviceRow>& devices) {
    devices.clear();
    char sql[256];
    snprintf(sql, sizeof(sql),
        "SELECT id, node_id, device_index, device_name, vendor_id, backend_type, "
        "global_mem_bytes, max_compute_units, status, "
        "IFNULL(current_task_id,0), IFNULL(current_sub_job_id,0), error_count "
        "FROM node_gpu_devices WHERE node_id=%u ORDER BY device_index", node_id);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        DBGpuDeviceRow d;
        d.id = (uint32_t)strtoul(row[0], nullptr, 10);
        d.node_id = (uint32_t)strtoul(row[1], nullptr, 10);
        d.device_index = (int32_t)strtol(row[2], nullptr, 10);
        d.device_name = row[3] ? row[3] : "";
        d.vendor_id = (uint32_t)strtoul(row[4], nullptr, 10);
        d.backend_type = row[5] ? row[5] : "";
        d.global_mem_bytes = strtoull(row[6], nullptr, 10);
        d.max_compute_units = (uint32_t)strtoul(row[7], nullptr, 10);
        d.status = (uint8_t)strtoul(row[8], nullptr, 10);
        d.current_task_id = (uint32_t)strtoul(row[9], nullptr, 10);
        d.current_sub_job_id = (uint32_t)strtoul(row[10], nullptr, 10);
        d.error_count = (int)strtol(row[11], nullptr, 10);
        devices.push_back(d);
    }
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::claimGpuForTask(uint32_t node_id, uint64_t required_vram_bytes,
                                      uint32_t task_id, uint32_t sub_job_id,
                                      uint32_t& gpu_device_id) {
    // Атомарно: найти первый idle GPU с достаточным VRAM и занять его
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE node_gpu_devices "
        "SET status=1, current_task_id=%u, current_sub_job_id=%u "
        "WHERE node_id=%u AND status=0 AND global_mem_bytes>=%lu "
        "ORDER BY device_index LIMIT 1",
        task_id, sub_job_id, node_id, (unsigned long)required_vram_bytes);
    if (!execQuery(sql)) return false;

    // Узнаём, какой GPU был затронут
    uint64_t affected = mysql_affected_rows(mysql_);
    if (affected == 0) return false;

    snprintf(sql, sizeof(sql),
        "SELECT id FROM node_gpu_devices "
        "WHERE node_id=%u AND status=1 AND current_task_id=%u "
        "ORDER BY device_index LIMIT 1",
        node_id, task_id);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) {
        gpu_device_id = (uint32_t)strtoul(row[0], nullptr, 10);
    }
    mysql_free_result(res);
    return gpu_device_id > 0;
}

bool OrchestratorDB::releaseGpu(uint32_t gpu_device_id) {
    char sql[256];
    snprintf(sql, sizeof(sql),
        "UPDATE node_gpu_devices SET status=0, current_task_id=NULL, "
        "current_sub_job_id=NULL WHERE id=%u", gpu_device_id);
    return execQuery(sql);
}

int OrchestratorDB::getIdleGpuCount(uint32_t node_id) {
    char sql[128];
    snprintf(sql, sizeof(sql),
        "SELECT COUNT(*) FROM node_gpu_devices WHERE node_id=%u AND status=0",
        node_id);
    if (!execQuery(sql)) return 0;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return 0;
    MYSQL_ROW row = mysql_fetch_row(res);
    int count = row ? (int)strtol(row[0], nullptr, 10) : 0;
    mysql_free_result(res);
    return count;
}

bool OrchestratorDB::updateGpuHeartbeat(uint32_t gpu_device_id, float load,
                                          float temp_c, uint64_t mem_used_bytes) {
    char sql[256];
    snprintf(sql, sizeof(sql),
        "UPDATE node_gpu_devices SET last_heartbeat=NOW() WHERE id=%u",
        gpu_device_id);
    (void)load; (void)temp_c; (void)mem_used_bytes;
    return execQuery(sql);
}

bool OrchestratorDB::markGpuError(uint32_t gpu_device_id, const std::string& error_reason) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "UPDATE node_gpu_devices SET "
        "error_count = error_count + 1, "
        "status = IF(error_count >= 2, 3, 2) "  // ≥3 errors → offline
        "WHERE id=%u", gpu_device_id);
    (void)error_reason;
    return execQuery(sql);
}

// ── Nonce ──

bool OrchestratorDB::checkAndStoreNonce(const std::string& nonce) {
    char sql[256];
    snprintf(sql, sizeof(sql), "INSERT INTO api_nonces (nonce) VALUES ('%s')",
             escape(nonce).c_str());
    return execQuery(sql);
}

// ── Evolution DB (Stage 4) ──────────────────────────────────────────────

bool OrchestratorDB::createEvolutionRun(uint32_t task_id, uint32_t population_size,
                                         uint32_t generations, uint32_t& run_id) {
    char sql[512];
    snprintf(sql, sizeof(sql),
        "INSERT INTO evolution_runs (task_id, population_size, generations, status) "
        "VALUES (%u, %u, %u, 0)", task_id, population_size, generations);
    if (!execQuery(sql)) return false;
    run_id = (uint32_t)mysql_insert_id(mysql_);
    return run_id > 0;
}

bool OrchestratorDB::saveGenome(uint32_t run_id, uint32_t generation, uint32_t genome_index,
                                  const std::string& genes_json, float fitness) {
    char sql[1024];
    snprintf(sql, sizeof(sql),
        "INSERT INTO evolution_genomes (run_id, generation, genome_index, genes, fitness) "
        "VALUES (%u, %u, %u, '%s', %f)",
        run_id, generation, genome_index, escape(genes_json).c_str(), fitness);
    return execQuery(sql);
}

bool OrchestratorDB::updateEvolutionRun(uint32_t run_id, uint32_t current_gen,
                                          float best_fitness, uint8_t status) {
    char sql[256];
    snprintf(sql, sizeof(sql),
        "UPDATE evolution_runs SET current_gen=%u, best_fitness=%f, status=%u WHERE id=%u",
        current_gen, best_fitness, status, run_id);
    return execQuery(sql);
}

// ── Ontogenesis chain (Stage 5) ─────────────────────────────────────────

bool OrchestratorDB::getSubJobIndex(uint32_t sub_job_id, uint32_t& sub_job_index) {
    char sql[128];
    snprintf(sql, sizeof(sql),
        "SELECT sub_job_index FROM sub_jobs WHERE id=%u", sub_job_id);
    if (!execQuery(sql)) return false;
    MYSQL_RES* res = mysql_store_result(mysql_);
    if (!res) return false;
    MYSQL_ROW row = mysql_fetch_row(res);
    if (row) sub_job_index = (uint32_t)strtoul(row[0], nullptr, 10);
    else sub_job_index = 0;
    mysql_free_result(res);
    return true;
}

bool OrchestratorDB::updateSubJobParams(uint32_t sub_job_id, const std::string& params_json) {
    char sql[1024];
    snprintf(sql, sizeof(sql),
        "UPDATE sub_jobs SET params_json = '%s' WHERE id=%u",
        escape(params_json).c_str(), sub_job_id);
    return execQuery(sql);
}

