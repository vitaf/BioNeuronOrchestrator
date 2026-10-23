// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_db_interface.h — интерфейс БД для внедрения зависимостей
#include "common/orch_types.h"
#include <string>
#include <vector>
#include <cstdint>

// Облегчённая строка задачи для reloadFromDB (без типов из orchestrator_db.h)
struct DBTaskInfo {
    uint32_t id;
    uint8_t  type;
    int      priority;
    uint8_t  status;
};

// Строки для дашборда
struct DBNodeRow {
    uint32_t    id;
    std::string key;
    uint8_t     type;
    std::string hostname;
    uint8_t     status;
    std::string last_seen;
};

struct DBTaskRow {
    uint32_t    id;
    uint8_t     type;
    uint8_t     status;
    std::string created;
    int         priority;
};

struct DBGpuDeviceRow {
    uint32_t    id;
    uint32_t    node_id;
    int32_t     device_index;
    std::string device_name;
    uint32_t    vendor_id;
    std::string backend_type;
    uint64_t    global_mem_bytes;
    uint32_t    max_compute_units;
    uint8_t     status;          // 0=idle, 1=busy, 2=error, 3=offline
    uint32_t    current_task_id;
    uint32_t    current_sub_job_id;
    int         error_count;
};

class IDatabase {
public:
    virtual ~IDatabase() = default;

    virtual bool connect(const std::string& host, const std::string& user,
                         const std::string& pass, const std::string& db_name) { return true; }
    virtual void disconnect() {}
    virtual bool isConnected() const { return false; }

    // Узлы
    virtual bool registerNode(const orch::NodeInfo& info, uint32_t& node_id) = 0;
    virtual bool updateNodeStatus(uint32_t node_id, uint8_t status, uint32_t task_id = 0) = 0;
    virtual bool updateNodeHeartbeat(uint32_t node_id, float cpu_load, float gpu_load, uint64_t mem_used) = 0;
    virtual bool getNodeByKey(const char* node_key, uint32_t& node_id, uint8_t& node_type) = 0;

    // Задачи
    virtual bool createTask(const orch::TaskParams& params,
                           const std::string& params_json,
                           const std::string& bion_url,
                           uint32_t owner_id,
                           uint32_t& task_id) = 0;
    virtual bool claimNextTask(uint32_t node_id, uint8_t node_type,
                              uint32_t& task_id, std::string& params_json, std::string& bion_url) = 0;
    virtual bool submitResult(uint32_t task_id, uint32_t node_id,
                             uint8_t status, const std::string& result_json,
                             const std::string& bexp_url, const std::string& error_msg) = 0;
    virtual bool getTaskInfo(uint32_t task_id, orch::TaskStatus& status) = 0;
    virtual bool updateTaskStatus(uint32_t task_id, uint8_t status) = 0;
    virtual bool getPendingTaskCount(uint32_t& count) = 0;
    virtual bool getPendingTasks(std::vector<DBTaskInfo>& tasks) = 0;
    virtual int  requeueTimeouts() = 0;

    // Дашборд
    virtual bool getAllNodes(std::vector<DBNodeRow>& nodes) = 0;
    virtual bool getRecentTasks(std::vector<DBTaskRow>& tasks, int limit = 20) = 0;

    // Проверка nonce (replay protection)
    virtual bool checkAndStoreNonce(const std::string& nonce) = 0;

    // ── Sub-jobs (подзадачи parameter sweep / ensemble) ──
    virtual bool createSubJob(uint32_t, uint32_t, const std::string&, uint32_t&) { return false; }
    virtual bool claimNextSubJob(uint32_t, uint32_t, uint32_t&, uint32_t&, std::string&) { return false; }
    virtual bool submitSubJobResult(uint32_t, uint32_t, uint8_t, const std::string&, const std::string&) { return false; }
    virtual bool getSubJobCounts(uint32_t, uint32_t& total, uint32_t& completed, uint32_t& failed) {
        total = 0; completed = 0; failed = 0; return true;
    }

    // ── Per-GPU device management (Production Multi-GPU) ──
    virtual bool upsertGpuDevice(uint32_t node_id, uint32_t device_index,
                                  const std::string& name, uint32_t vendor_id,
                                  const std::string& backend_type,
                                  uint64_t global_mem_bytes, uint32_t max_compute_units) { return true; }
    virtual bool getNodeGpuDevices(uint32_t node_id, std::vector<DBGpuDeviceRow>& devices) {
        devices.clear(); return true;
    }
    // Занять idle GPU с достаточным VRAM. Возвращает gpu_device_id.
    virtual bool claimGpuForTask(uint32_t node_id, uint64_t required_vram_bytes,
                                  uint32_t task_id, uint32_t sub_job_id,
                                  uint32_t& gpu_device_id) { return false; }
    // Освободить GPU (статус → idle)
    virtual bool releaseGpu(uint32_t gpu_device_id) { return true; }
    // Количество idle GPU на узле
    virtual int getIdleGpuCount(uint32_t node_id) { return 0; }
    // Обновить метрики GPU в heartbeat
    virtual bool updateGpuHeartbeat(uint32_t gpu_device_id, float load, float temp_c,
                                     uint64_t mem_used_bytes) { return true; }
    // Пометить GPU как error после сбоя
    virtual bool markGpuError(uint32_t gpu_device_id, const std::string& error_reason) { return true; }
    // Удаление узлов с истёкшим heartbeat (возвращает количество удалённых)
    virtual int  cleanupStaleNodes(int timeout_seconds) { return 0; }

    // ── Node capabilities (Stage 2) ──
    virtual bool updateNodeCapabilities(uint32_t node_id, uint64_t ram_bytes,
                                        uint64_t gpu_mem_bytes, uint32_t cpu_cores) { return true; }
    virtual bool getNodeCapabilities(uint32_t node_id, uint64_t& ram_bytes,
                                     uint64_t& gpu_mem_bytes, uint32_t& cpu_cores) {
        ram_bytes = gpu_mem_bytes = 0; cpu_cores = 1; return true;
    }
    virtual bool updateTaskRequirements(uint32_t task_id, uint64_t est_ram, uint64_t est_gpu) { return true; }

    // ── Validation (Stage 3) ──
    // Получить все результаты для sub_job (для сравнения метрик)
    virtual bool getSubJobResults(uint32_t sub_job_id,
                                  std::vector<std::string>& result_jsons,
                                  std::vector<uint32_t>& node_ids) {
        result_jsons.clear(); node_ids.clear(); return true;
    }
    // Обновить статус валидации для sub_job
    virtual bool updateSubJobValidation(uint32_t sub_job_id, uint8_t validation_status,
                                        float deviation) { return true; }

    // ── Volunteers & Leaderboard (Stage 6) ──
    virtual bool registerVolunteer(uint32_t node_id, const std::string& display_name) { return true; }
    virtual bool addContribution(uint32_t node_id, uint32_t task_id, uint32_t sub_job_id,
                                 uint64_t ticks, int points) { return true; }
    virtual bool getLeaderboard(int limit, std::string& json) { json = "[]"; return true; }
    virtual bool getVolunteerStats(uint32_t node_id, std::string& json) { json = "{}"; return true; }

    // ── Evolution DB (Stage 4) ──
    virtual bool saveGenome(uint32_t run_id, uint32_t generation, uint32_t genome_index,
                            const std::string& genes_json, float fitness) { return true; }
    virtual bool updateEvolutionRun(uint32_t run_id, uint32_t current_gen, float best_fitness,
                                    uint8_t status = 0) { return true; }
    virtual bool createEvolutionRun(uint32_t task_id, uint32_t population_size,
                                    uint32_t generations, uint32_t& run_id) {
        run_id = 0; return true;
    }

    // ── Ontogenesis chain (Stage 5) ──
    virtual bool updateSubJobParams(uint32_t sub_job_id, const std::string& params_json) { return true; }
    virtual bool getSubJobIndex(uint32_t sub_job_id, uint32_t& sub_job_index) {
        sub_job_index = 0; return true;
    }
};
