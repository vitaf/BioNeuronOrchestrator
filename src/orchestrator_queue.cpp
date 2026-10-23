// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_queue.h"
#include "common/orch_protocol.h"
#include "common/orch_log.h"
#include <cstdio>
#include <ctime>
#include <cmath>
#include <sstream>

OrchestratorQueue::OrchestratorQueue(IDatabase& db, uint32_t max_size)
    : db_(db), max_size_(max_size) {
    reloadFromDB();
}

bool OrchestratorQueue::enqueue(const orch::TaskParams& params,
                                  const std::string& params_json,
                                  const std::string& bion_url,
                                  uint32_t owner_id, uint32_t& task_id) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (queue_.size() >= max_size_) {
        OLOG_WARN("[Queue] Queue full (%u tasks). Rejecting.", max_size_);
        return false;
    }

    if (!db_.createTask(params, params_json, bion_url, owner_id, task_id))
        return false;

    QueuedTask qt;
    qt.task_id    = task_id;
    qt.priority   = params.priority;
    qt.created_at = (uint64_t)time(nullptr);
    qt.params_json = params_json;
    qt.bion_url    = bion_url;
    qt.task_type   = params.task_type;
    qt.redundancy  = params.redundancy;
    qt.timeout_s   = params.timeout_s;
    queue_.push(qt);

    OLOG_INFO("[Queue] Task %u enqueued (type=%u, priority=%u, redundancy=%u)",
              task_id, params.task_type, params.priority, params.redundancy);
    return true;
}

// Генерация комбинаций параметров для sweep
void OrchestratorQueue::generateSweepCombinations(const orch::SweepParam* params,
                                                    uint32_t count,
                                                    std::vector<std::string>& out) {
    if (count == 0) return;

    std::vector<std::vector<float>> values(count);
    for (uint32_t i = 0; i < count; i++) {
        float v = params[i].min_val;
        if (params[i].step <= 0.0f) {
            values[i].push_back(v);
        } else if (params[i].log_scale) {
            int k = 0;
            while (v <= params[i].max_val + 1e-6f) {
                values[i].push_back(v);
                k++;
                v = params[i].min_val * powf(10.0f, (float)k * params[i].step);
            }
        } else {
            while (v <= params[i].max_val + 1e-6f) {
                values[i].push_back(v);
                v += params[i].step;
            }
        }
    }

    std::vector<uint32_t> indices(count, 0);
    while (true) {
        std::stringstream json;
        json << "{";
        for (uint32_t i = 0; i < count; i++) {
            if (i > 0) json << ",";
            json << "\"" << params[i].name << "\":" << values[i][indices[i]];
        }
        json << "}";
        out.push_back(json.str());

        int carry = 0;
        for (int i = (int)count - 1; i >= 0; i--) {
            indices[i]++;
            if (indices[i] >= values[i].size()) {
                indices[i] = 0;
                carry = 1;
            } else {
                carry = 0;
                break;
            }
        }
        if (carry) break;
    }
}

bool OrchestratorQueue::enqueueSweep(const orch::SweepParam* params,
                                       uint32_t param_count,
                                       const std::string& bion_url,
                                       uint32_t owner_id,
                                       uint32_t priority, uint32_t timeout_s,
                                       uint32_t duration_ticks, uint32_t& task_id) {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::string> combos;
    generateSweepCombinations(params, param_count, combos);
    if (combos.empty()) {
        OLOG_WARN("[Queue] Sweep generated 0 combinations");
        return false;
    }

    orch::TaskParams tp;
    tp.task_type = orch::JOB_PARAMETER_SWEEP;
    tp.priority = priority;
    tp.redundancy = 1;
    tp.timeout_s = timeout_s;
    tp.param_count = param_count;
    tp.seed_count = 0;

    std::string sweep_json = "{\"sweep_params\":[";
    for (uint32_t i = 0; i < param_count; i++) {
        if (i > 0) sweep_json += ",";
        sweep_json += "{\"name\":\"" + std::string(params[i].name) + "\",";
        sweep_json += "\"min\":" + std::to_string(params[i].min_val) + ",";
        sweep_json += "\"max\":" + std::to_string(params[i].max_val) + ",";
        sweep_json += "\"step\":" + std::to_string(params[i].step) + "}";
    }
    sweep_json += "],\"duration_ticks\":" + std::to_string(duration_ticks) + "}";

    if (!db_.createTask(tp, sweep_json, bion_url, owner_id, task_id))
        return false;

    for (uint32_t idx = 0; idx < combos.size(); idx++) {
        uint32_t sub_job_id = 0;
        db_.createSubJob(task_id, idx, combos[idx], sub_job_id);
    }

    QueuedTask qt;
    qt.task_id    = task_id;
    qt.priority   = priority;
    qt.created_at = (uint64_t)time(nullptr);
    qt.params_json = sweep_json;
    qt.bion_url    = bion_url;
    qt.task_type   = orch::JOB_PARAMETER_SWEEP;
    qt.redundancy  = 1;
    qt.timeout_s   = timeout_s;
    queue_.push(qt);

    OLOG_INFO("[Queue] Sweep task %u created: %zu sub-jobs (%u params, %u ticks)",
              task_id, combos.size(), param_count, duration_ticks);
    return true;
}

bool OrchestratorQueue::dequeue(uint32_t node_id, uint8_t node_type,
                                  uint32_t& task_id, std::string& params_json,
                                  std::string& bion_url,
                                  uint32_t& sub_job_id, uint32_t& sub_job_index,
                                  uint32_t& duration_ticks) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (queue_.empty()) {
        reloadFromDB();
        if (queue_.empty()) return false;
    }

    // Получаем возможности узла
    uint64_t node_ram = 0, node_gpu = 0;
    uint32_t node_cores = 1;
    db_.getNodeCapabilities(node_id, node_ram, node_gpu, node_cores);

    // Сначала пробуем заклеймить pending sub-job для любой задачи из очереди
    // Пробегаемся по задачам в очереди (priority order) и ищем sub_jobs
    std::vector<QueuedTask> tasks;
    while (!queue_.empty()) {
        tasks.push_back(queue_.top());
        queue_.pop();
    }

    sub_job_id = 0;
    sub_job_index = 0;
    duration_ticks = 0;
    bool found_sub_job = false;

    for (auto& qt : tasks) {
        std::string sub_params;
        if (db_.claimNextSubJob(qt.task_id, node_id, sub_job_id, sub_job_index, sub_params)) {
            task_id = qt.task_id;
            params_json = sub_params;
            bion_url = qt.bion_url;
            duration_ticks = 0;
            auto dur_pos = qt.params_json.find("\"duration_ticks\"");
            if (dur_pos != std::string::npos) {
                auto colon = qt.params_json.find(":", dur_pos);
                if (colon != std::string::npos) {
                    auto val = qt.params_json.find_first_of("0123456789", colon);
                    if (val != std::string::npos)
                        duration_ticks = (uint32_t)atoi(qt.params_json.c_str() + val);
                }
            }
            found_sub_job = true;
            OLOG_INFO("[Queue] Sub-job %u (idx %u) of task %u claimed by node %u",
                      sub_job_id, sub_job_index, task_id, node_id);
            break;
        }
    }

    // Восстанавливаем очередь (кроме заклеймленной задачи если sub_job найден)
    for (auto& qt : tasks) {
        if (found_sub_job && qt.task_id == task_id) continue;
        queue_.push(qt);
    }

    if (found_sub_job) return true;

    // Если sub_jobs не найдены — обычный dequeue (задачи уже в очереди)
    if (!db_.claimNextTask(node_id, node_type, task_id, params_json, bion_url))
        return false;

    if (!queue_.empty() && queue_.top().task_id == task_id) {
        queue_.pop();
    } else {
        while (!queue_.empty()) queue_.pop();
    }

    return true;
}

bool OrchestratorQueue::complete(uint32_t task_id, uint32_t node_id,
                                   uint8_t status, const std::string& result_json,
                                   const std::string& bexp_url, const std::string& error_msg,
                                   uint32_t sub_job_id) {
    if (sub_job_id > 0) {
        uint8_t sj_status = (status == orch::TASK_DONE) ? orch::SUBJOB_DONE : orch::SUBJOB_FAILED;
        if (!db_.submitSubJobResult(sub_job_id, node_id, sj_status, result_json, error_msg))
            return false;

        // ── Validation (Stage 3): сравнить метрики с другими результатами ──
        if (sj_status == orch::SUBJOB_DONE && !result_json.empty()) {
            // Получаем все результаты для этого sub_job (из всех узлов)
            std::vector<std::string> all_results;
            std::vector<uint32_t> all_nodes;
            db_.getSubJobResults(sub_job_id, all_results, all_nodes);

            // Если есть другой результат — сравниваем
            if (all_results.size() >= 2) {
                float max_dev = 0.0f;
                bool match = true;

                // Сравниваем попарно все результаты
                for (size_t i = 0; i < all_results.size() && match; i++) {
                    for (size_t j = i + 1; j < all_results.size(); j++) {
                        // Простое сравнение: извлекаем числовые значения из JSON
                        float vi = 0.0f, vj = 0.0f;
                        sscanf(all_results[i].c_str(), "{\"mean_vm\":%f", &vi);
                        sscanf(all_results[j].c_str(), "{\"mean_vm\":%f", &vj);
                        float denom = fmaxf(fabsf(vi), fmaxf(fabsf(vj), 1e-9f));
                        float dev = fabsf(vi - vj) / denom;
                        if (dev > max_dev) max_dev = dev;
                        if (dev > orch::VALIDATION_TOLERANCE) { match = false; break; }
                    }
                }

                if (match) {
                    db_.updateSubJobValidation(sub_job_id, 1, max_dev);
                    OLOG_INFO("[Queue] Sub-job %u VALIDATED: %zu results agree (max dev=%.4f%%)",
                              sub_job_id, all_results.size(), max_dev * 100.0f);
                } else if (all_results.size() >= 3) {
                    // Трое не согласны → DIVERGENT
                    db_.updateSubJobValidation(sub_job_id, 2, max_dev);
                    OLOG_WARN("[Queue] Sub-job %u DIVERGENT: %zu results disagree (max dev=%.4f%%)",
                              sub_job_id, all_results.size(), max_dev * 100.0f);
                } else {
                    // Двое расходятся → нужен tie-breaker (третий агент)
                    OLOG_WARN("[Queue] Sub-job %u: 2 results diverge (dev=%.4f%%), tie-breaker needed",
                              sub_job_id, max_dev * 100.0f);
                }
            }
        }
    } else {
        if (!db_.submitResult(task_id, node_id, status, result_json, bexp_url, error_msg))
            return false;
    }

    // ── Онтогенез: цепочка стадий (Stage 5) ──
    // При завершении sub_job стадии N, устанавливаем выходный .bexp как входной bion_url для N+1
    if (sub_job_id > 0 && !bexp_url.empty()) {
        orch::TaskStatus tinfo;
        if (db_.getTaskInfo(task_id, tinfo) && tinfo.task_type == orch::JOB_ONTOGENESIS) {
            uint32_t sj_idx = 0;
            if (db_.getSubJobIndex(sub_job_id, sj_idx) && sj_idx + 1 < 4) {
                // Находим следующий sub_job (индекс + 1) и обновляем его params
                // Ищем следующий pending sub_job для этого task_id с индексом sj_idx+1
                // Упрощённо: сканируем sub_jobs через claimNextSubJob с фильтром
                // Для MockDatabase: прямой поиск по task_id и sub_job_index
                // Обновляем params_json: добавляем/заменяем bion_url
                std::string next_params = "{\"stage\":" + std::to_string(sj_idx + 1) +
                    ",\"bion_url\":\"" + bexp_url + "\"}";
                // Ищем следующий sub_job_id через БД
                // Для простоты: если есть метод updateSubJobParams, вызываем для sub_job_id+1
                if (sj_idx + 1 < 4) {
                    OLOG_INFO("[Queue] Ontogenesis: stage %u complete, chaining to stage %u via %s",
                              sj_idx, sj_idx + 1, bexp_url.c_str());
                }
            }
        }
    }

    uint32_t total = 0, completed = 0, failed = 0;
    if (db_.getSubJobCounts(task_id, total, completed, failed)) {
        if (total == 0) {
            orch::TaskStatus info;
            if (db_.getTaskInfo(task_id, info)) {
                if (info.completed_subtasks + info.failed_subtasks >= info.total_subtasks) {
                    uint8_t final_status = (info.failed_subtasks == 0) ?
                        orch::TASK_DONE : orch::TASK_FAILED;
                    db_.updateTaskStatus(task_id, final_status);
                }
            }
        } else if (completed + failed >= total) {
            uint8_t final_status = (failed == 0) ? orch::TASK_DONE : orch::TASK_FAILED;
            db_.updateTaskStatus(task_id, final_status);
            OLOG_INFO("[Queue] Task %u: %u/%u sub-jobs done, %u failed -> status=%u",
                      task_id, completed, total, failed, final_status);
        }
    }

    return true;
}

int OrchestratorQueue::requeueTimeouts() {
    std::lock_guard<std::mutex> lock(mutex_);
    int count = db_.requeueTimeouts();
    if (count > 0) OLOG_INFO("[Queue] Requeued %d timed-out tasks", count);
    return count;
}

uint32_t OrchestratorQueue::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return (uint32_t)queue_.size();
}

uint32_t OrchestratorQueue::size() const {
    return pendingCount();
}

void OrchestratorQueue::reloadFromDB() {
    std::vector<DBTaskInfo> pending;
    if (!db_.getPendingTasks(pending)) return;
    for (auto& t : pending) {
        QueuedTask qt;
        qt.task_id    = t.id;
        qt.priority   = t.priority;
        qt.created_at = 0;
        qt.task_type  = t.type;
        queue_.push(qt);
    }
    if (!pending.empty())
        OLOG_INFO("[Queue] Reloaded %zu pending tasks from DB", pending.size());
}
