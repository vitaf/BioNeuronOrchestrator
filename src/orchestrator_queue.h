// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_queue.h — очередь задач оркестратора (in-memory + БД)
#include "orchestrator_db_interface.h"
#include "common/orch_types.h"
#include <queue>
#include <mutex>
#include <string>
#include <vector>

struct QueuedTask {
    uint32_t task_id;
    uint32_t priority;
    uint64_t created_at;
    std::string params_json;
    std::string bion_url;
    uint8_t  task_type;
    uint8_t  redundancy;
    uint32_t timeout_s;

    bool operator<(const QueuedTask& other) const {
        if (priority != other.priority) return priority < other.priority;
        return created_at > other.created_at;
    }
};

class OrchestratorQueue {
public:
    OrchestratorQueue(IDatabase& db, uint32_t max_size = 10000);

    // Поставить задачу в очередь (обычную)
    bool enqueue(const orch::TaskParams& params, const std::string& params_json,
                 const std::string& bion_url, uint32_t owner_id, uint32_t& task_id);

    // Поставить sweep-задачу: генерирует sub_jobs из перебора параметров
    bool enqueueSweep(const orch::SweepParam* params, uint32_t param_count,
                      const std::string& bion_url, uint32_t owner_id,
                      uint32_t priority, uint32_t timeout_s,
                      uint32_t duration_ticks, uint32_t& task_id);

    // Взять следующую задачу для узла (возвращает sub-job если sweep)
    bool dequeue(uint32_t node_id, uint8_t node_type,
                 uint32_t& task_id, std::string& params_json, std::string& bion_url,
                 uint32_t& sub_job_id, uint32_t& sub_job_index,
                 uint32_t& duration_ticks);

    // Завершить sub-job
    bool complete(uint32_t task_id, uint32_t node_id, uint8_t status,
                  const std::string& result_json, const std::string& bexp_url,
                  const std::string& error_msg,
                  uint32_t sub_job_id = 0);

    int  requeueTimeouts();
    uint32_t pendingCount() const;
    uint32_t size() const;

private:
    IDatabase& db_;
    uint32_t max_size_;
    std::priority_queue<QueuedTask> queue_;
    mutable std::mutex mutex_;

    void reloadFromDB();
    void generateSweepCombinations(const orch::SweepParam* params, uint32_t count,
                                    std::vector<std::string>& out);
};
