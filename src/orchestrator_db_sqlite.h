// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_db_sqlite.h — SQLite3 backend для оркестратора (local/dev mode)
#include "orchestrator_db_interface.h"
#include <string>
#include <vector>
#include <sqlite3.h>

class OrchestratorDBSQLite : public IDatabase {
public:
    OrchestratorDBSQLite();
    ~OrchestratorDBSQLite() override;

    bool open(const std::string& db_path);
    void disconnect() override;
    bool isConnected() const override { return db_ != nullptr; }
    sqlite3* raw() { return db_; }  // для тестов

    // Узлы
    bool registerNode(const orch::NodeInfo& info, uint32_t& node_id) override;
    bool updateNodeStatus(uint32_t node_id, uint8_t status, uint32_t task_id = 0) override;
    bool updateNodeHeartbeat(uint32_t node_id, float cpu_load, float gpu_load, uint64_t mem_used) override;
    bool getNodeByKey(const char* node_key, uint32_t& node_id, uint8_t& node_type) override;

    // Задачи
    bool createTask(const orch::TaskParams& params, const std::string& params_json,
                    const std::string& bion_url, uint32_t owner_id, uint32_t& task_id) override;
    bool claimNextTask(uint32_t node_id, uint8_t node_type,
                       uint32_t& task_id, std::string& params_json, std::string& bion_url) override;
    bool submitResult(uint32_t task_id, uint32_t node_id, uint8_t status,
                      const std::string& result_json, const std::string& bexp_url,
                      const std::string& error_msg) override;
    bool getTaskInfo(uint32_t task_id, orch::TaskStatus& info) override;
    bool updateTaskStatus(uint32_t task_id, uint8_t status) override;
    bool getPendingTaskCount(uint32_t& count) override;
    bool getPendingTasks(std::vector<DBTaskInfo>& tasks) override;
    int  requeueTimeouts() override;

    // Дашборд
    bool getAllNodes(std::vector<DBNodeRow>& nodes) override;
    bool getRecentTasks(std::vector<DBTaskRow>& tasks, int limit = 20) override;
    bool checkAndStoreNonce(const std::string& nonce) override;

    // Sub-jobs
    bool createSubJob(uint32_t task_id, uint32_t sub_job_index,
                      const std::string& params_json, uint32_t& sub_job_id) override;
    bool claimNextSubJob(uint32_t task_id, uint32_t node_id,
                         uint32_t& sub_job_id, uint32_t& sub_job_index,
                         std::string& params_json) override;
    bool submitSubJobResult(uint32_t sub_job_id, uint32_t node_id, uint8_t status,
                            const std::string& result_json, const std::string& error_msg) override;
    bool getSubJobCounts(uint32_t task_id, uint32_t& total, uint32_t& completed, uint32_t& failed) override;

    // GPU devices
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
    int  cleanupStaleNodes(int timeout_seconds) override;

    // Node capabilities
    bool updateNodeCapabilities(uint32_t node_id, uint64_t ram_bytes,
                                uint64_t gpu_mem_bytes, uint32_t cpu_cores) override;

    // Sub-job validation
    bool getSubJobResults(uint32_t sub_job_id, std::vector<std::string>& result_jsons,
                          std::vector<uint32_t>& node_ids) override;
    bool updateSubJobValidation(uint32_t sub_job_id, uint8_t validation_status,
                                float deviation) override;
    bool updateTaskRequirements(uint32_t task_id, uint64_t est_ram, uint64_t est_gpu) override;

    // Evolution DB (Stage 4)
    bool createEvolutionRun(uint32_t task_id, uint32_t population_size,
                            uint32_t generations, uint32_t& run_id) override;
    bool saveGenome(uint32_t run_id, uint32_t generation, uint32_t genome_index,
                    const std::string& genes_json, float fitness) override;
    bool updateEvolutionRun(uint32_t run_id, uint32_t current_gen,
                            float best_fitness, uint8_t status = 0) override;

    // Ontogenesis chain (Stage 5)
    bool getSubJobIndex(uint32_t sub_job_id, uint32_t& sub_job_index) override;
    bool updateSubJobParams(uint32_t sub_job_id, const std::string& params_json) override;

    // Volunteers & Leaderboard (Stage 6)
    bool registerVolunteer(uint32_t node_id, const std::string& display_name) override;
    bool addContribution(uint32_t node_id, uint32_t task_id, uint32_t sub_job_id,
                         uint64_t ticks, int points) override;
    bool getLeaderboard(int limit, std::string& json) override;
    bool getVolunteerStats(uint32_t node_id, std::string& json) override;

private:
    sqlite3* db_ = nullptr;
    bool exec(const char* sql);
    std::string escape(const std::string& s);
    bool createSchema();
};
