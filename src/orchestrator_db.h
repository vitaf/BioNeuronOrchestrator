// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_db.h — слой БД оркестратора (MySQL/MariaDB через libmysqlclient)
#include "orchestrator_db_interface.h"
#include "orchestrator_config.h"
#include "common/orch_types.h"
#include <string>
#include <vector>
#include <memory>
#include <mysql.h>

class OrchestratorDB : public IDatabase {
public:
    OrchestratorDB();
    ~OrchestratorDB();

    bool connect(const OrchestratorConfig& cfg);
    void disconnect();
    bool isConnected() const { return connected_; }

    // ── Узлы ──
    bool registerNode(const orch::NodeInfo& info, uint32_t& node_id);
    bool updateNodeStatus(uint32_t node_id, uint8_t status, uint32_t task_id = 0);
    bool updateNodeHeartbeat(uint32_t node_id, float cpu_load, float gpu_load, uint64_t mem_used);
    bool getNodeByKey(const char* node_key, uint32_t& node_id, uint8_t& node_type);

    // ── Задачи ──
    bool createTask(const orch::TaskParams& params,
                    const std::string& params_json,
                    const std::string& bion_url,
                    uint32_t owner_id,
                    uint32_t& task_id);
    bool claimNextTask(uint32_t node_id, uint8_t node_type,
                       uint32_t& task_id, std::string& params_json, std::string& bion_url);
    bool submitResult(uint32_t task_id, uint32_t node_id,
                      uint8_t status, const std::string& result_json,
                      const std::string& bexp_url, const std::string& error_msg);
    bool getTaskInfo(uint32_t task_id, orch::TaskStatus& status) override;
    bool updateTaskStatus(uint32_t task_id, uint8_t status);
    bool getPendingTaskCount(uint32_t& count);
    int  requeueTimeouts();  // возвращает количество перевыданных
    int  cleanupStaleNodes(int timeout_seconds);

    // ── Дашборд (типы перед методами) ──
    struct NodeRow { uint32_t id; std::string key; uint8_t type; std::string hostname; uint8_t status; std::string last_seen; };
    struct TaskRow { uint32_t id; uint8_t type; uint8_t status; std::string created; int priority; };
    bool getAllNodes(std::vector<DBNodeRow>& nodes) override;
    bool getRecentTasks(std::vector<DBTaskRow>& tasks, int limit = 20) override;
    bool getPendingTasks(std::vector<DBTaskInfo>& tasks) override;

    // ── Результаты ──
    bool getTaskResults(uint32_t task_id, std::string& combined_json);

    // ── Sub-jobs (Stage 1) ──
    bool createSubJob(uint32_t task_id, uint32_t sub_job_index,
                      const std::string& params_json, uint32_t& sub_job_id) override;
    bool claimNextSubJob(uint32_t task_id, uint32_t node_id,
                         uint32_t& sub_job_id, uint32_t& sub_job_index,
                         std::string& params_json) override;
    bool submitSubJobResult(uint32_t sub_job_id, uint32_t node_id,
                            uint8_t status, const std::string& result_json,
                            const std::string& error_msg) override;
    bool getSubJobCounts(uint32_t task_id, uint32_t& total,
                         uint32_t& completed, uint32_t& failed) override;

    // ── Node capabilities (Stage 2) ──
    bool updateNodeCapabilities(uint32_t node_id, uint64_t ram_bytes,
                                uint64_t gpu_mem_bytes, uint32_t cpu_cores) override;
    bool getNodeCapabilities(uint32_t node_id, uint64_t& ram_bytes,
                             uint64_t& gpu_mem_bytes, uint32_t& cpu_cores) override;
    bool updateTaskRequirements(uint32_t task_id, uint64_t est_ram, uint64_t est_gpu) override;

    // ── Validation (Stage 3) ──
    bool getSubJobResults(uint32_t sub_job_id,
                          std::vector<std::string>& result_jsons,
                          std::vector<uint32_t>& node_ids) override;
    bool updateSubJobValidation(uint32_t sub_job_id, uint8_t validation_status,
                                float deviation) override;

    // ── Volunteers & Leaderboard (Stage 6) ──
    bool registerVolunteer(uint32_t node_id, const std::string& display_name) override;
    bool addContribution(uint32_t node_id, uint32_t task_id, uint32_t sub_job_id,
                         uint64_t ticks, int points) override;
    bool getLeaderboard(int limit, std::string& json) override;
    bool getVolunteerStats(uint32_t node_id, std::string& json) override;

    // ── Per-GPU device management (Production Multi-GPU) ──
    bool upsertGpuDevice(uint32_t node_id, uint32_t device_index,
                          const std::string& name, uint32_t vendor_id,
                          const std::string& backend_type,
                          uint64_t global_mem_bytes, uint32_t max_compute_units) override;
    bool getNodeGpuDevices(uint32_t node_id, std::vector<DBGpuDeviceRow>& devices) override;
    bool claimGpuForTask(uint32_t node_id, uint64_t required_vram_bytes,
                          uint32_t task_id, uint32_t sub_job_id,
                          uint32_t& gpu_device_id) override;
    bool releaseGpu(uint32_t gpu_device_id) override;
    int  getIdleGpuCount(uint32_t node_id) override;
    bool updateGpuHeartbeat(uint32_t gpu_device_id, float load, float temp_c,
                             uint64_t mem_used_bytes) override;
    bool markGpuError(uint32_t gpu_device_id, const std::string& error_reason) override;

    // ── Nonce (replay protection) ──
    bool checkAndStoreNonce(const std::string& nonce);

    // ── Evolution DB (Stage 4) ──
    bool createEvolutionRun(uint32_t task_id, uint32_t population_size,
                            uint32_t generations, uint32_t& run_id) override;
    bool saveGenome(uint32_t run_id, uint32_t generation, uint32_t genome_index,
                    const std::string& genes_json, float fitness) override;
    bool updateEvolutionRun(uint32_t run_id, uint32_t current_gen,
                            float best_fitness, uint8_t status = 0) override;

    // ── Ontogenesis chain (Stage 5) ──
    bool getSubJobIndex(uint32_t sub_job_id, uint32_t& sub_job_index) override;
    bool updateSubJobParams(uint32_t sub_job_id, const std::string& params_json) override;

private:
    MYSQL* mysql_ = nullptr;
    bool connected_ = false;

    // Prepared statements кэш
    MYSQL_STMT* prepare(const char* sql);
    bool execStmt(MYSQL_STMT* stmt);
    bool execQuery(const char* sql);  // простой запрос без параметров
    std::string escape(const std::string& s);
};
