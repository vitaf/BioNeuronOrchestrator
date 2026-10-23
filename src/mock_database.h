// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// mock_database.h — in-memory реализация IDatabase для юнит-тестов
#include "orchestrator_db_interface.h"
#include "common/orch_protocol.h"
#include <map>
#include <set>
#include <mutex>
#include <algorithm>
#include <sstream>
#include <ctime>

class MockDatabase : public IDatabase {
public:
    bool connect(const std::string&, const std::string&,
                 const std::string&, const std::string&) override {
        connected_ = true; return true;
    }
    void disconnect() override { connected_ = false; }
    bool isConnected() const override { return connected_; }

    bool registerNode(const orch::NodeInfo& info, uint32_t& node_id) override {
        std::lock_guard<std::mutex> lock(mutex_);
        node_id = next_id_++;
        NodeRec rec;
        rec.id = node_id;
        rec.key = info.node_key;
        rec.type = info.node_type;
        rec.hostname = info.hostname;
        rec.status = orch::NODE_ONLINE;
        rec.last_seen = (uint64_t)time(nullptr);
        nodes_[node_id] = rec;
        return true;
    }

    bool updateNodeStatus(uint32_t node_id, uint8_t status, uint32_t task_id = 0) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = nodes_.find(node_id);
        if (it == nodes_.end()) return false;
        it->second.status = status;
        if (task_id) it->second.cur_task_id = task_id;
        return true;
    }

    bool updateNodeHeartbeat(uint32_t node_id, float cpu_load, float gpu_load, uint64_t mem_used) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = nodes_.find(node_id);
        if (it == nodes_.end()) return false;
        it->second.status = 1;  // ONLINE (как MySQL-версия)
        it->second.last_seen = (uint64_t)time(nullptr);
        it->second.cpu_load = cpu_load;
        it->second.gpu_load = gpu_load;
        it->second.mem_used = mem_used;
        return true;
    }

    bool getNodeByKey(const char* node_key, uint32_t& node_id, uint8_t& node_type) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, rec] : nodes_) {
            if (rec.key == node_key) {
                node_id = id;
                node_type = rec.type;
                return true;
            }
        }
        return false;
    }

    bool createTask(const orch::TaskParams& params,
                    const std::string& params_json,
                    const std::string& bion_url,
                    uint32_t owner_id,
                    uint32_t& task_id) override {
        std::lock_guard<std::mutex> lock(mutex_);
        task_id = next_task_id_++;
        TaskRec rec;
        rec.id = task_id;
        rec.type = params.task_type;
        rec.priority = params.priority;
        rec.redundancy = params.redundancy;
        rec.timeout_s = params.timeout_s;
        rec.status = orch::TASK_PENDING;
        rec.owner_id = owner_id;
        rec.params_json = params_json;
        rec.bion_url = bion_url;
        rec.created_at = (uint64_t)time(nullptr);
        rec.claimed_by = 0;
        rec.claim_time = 0;
        tasks_[task_id] = rec;
        return true;
    }

    bool claimNextTask(uint32_t node_id, uint8_t node_type,
                       uint32_t& task_id, std::string& params_json, std::string& bion_url) override {
        std::lock_guard<std::mutex> lock(mutex_);
        // Найти самую приоритетную pending-задачу
        TaskRec* best = nullptr;
        for (auto& [id, rec] : tasks_) {
            if (rec.status != orch::TASK_PENDING) continue;
            if (!best || rec.priority > best->priority ||
                (rec.priority == best->priority && rec.created_at < best->created_at)) {
                best = &rec;
            }
        }
        if (!best) return false;
        best->status = orch::TASK_RUNNING;
        best->claimed_by = node_id;
        best->claim_time = (uint64_t)time(nullptr);
        task_id = best->id;
        params_json = best->params_json;
        bion_url = best->bion_url;
        return true;
    }

    bool submitResult(uint32_t task_id, uint32_t node_id,
                     uint8_t status, const std::string& result_json,
                     const std::string& bexp_url, const std::string& error_msg) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = tasks_.find(task_id);
        if (it == tasks_.end()) return false;
        it->second.status = status;
        it->second.result_json = result_json;
        it->second.bexp_url = bexp_url;
        it->second.error_msg = error_msg;
        return true;
    }

    bool getTaskInfo(uint32_t task_id, orch::TaskStatus& status) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = tasks_.find(task_id);
        if (it == tasks_.end()) return false;
        status.task_id = it->second.id;
        status.task_type = it->second.type;
        status.status = it->second.status;
        status.total_subtasks = it->second.redundancy;
        status.completed_subtasks = (it->second.status == orch::TASK_DONE) ? it->second.redundancy : 0;
        status.failed_subtasks = (it->second.status == orch::TASK_FAILED) ? it->second.redundancy : 0;
        status.created_at = it->second.created_at;
        status.completed_at = 0;
        return true;
    }

    bool updateTaskStatus(uint32_t task_id, uint8_t status) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = tasks_.find(task_id);
        if (it == tasks_.end()) return false;
        it->second.status = status;
        return true;
    }

    bool getPendingTasks(std::vector<DBTaskInfo>& tasks) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, rec] : tasks_) {
            if (rec.status == orch::TASK_PENDING) {
                DBTaskInfo ti;
                ti.id = rec.id;
                ti.type = rec.type;
                ti.priority = rec.priority;
                ti.status = rec.status;
                tasks.push_back(ti);
            }
        }
        return true;
    }

    bool getPendingTaskCount(uint32_t& count) override {
        std::lock_guard<std::mutex> lock(mutex_);
        count = 0;
        for (auto& [id, rec] : tasks_) {
            if (rec.status == orch::TASK_PENDING) count++;
        }
        return true;
    }

    bool getAllNodes(std::vector<DBNodeRow>& nodes) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, rec] : nodes_) {
            DBNodeRow r;
            r.id = rec.id;
            r.key = rec.key;
            r.type = rec.type;
            r.hostname = rec.hostname;
            r.status = rec.status;
            r.last_seen = std::to_string(rec.last_seen);
            nodes.push_back(r);
        }
        return true;
    }

    bool getRecentTasks(std::vector<DBTaskRow>& tasks, int limit = 20) override {
        std::lock_guard<std::mutex> lock(mutex_);
        int count = 0;
        for (auto& [id, rec] : tasks_) {
            if (count >= limit) break;
            DBTaskRow r;
            r.id = rec.id;
            r.type = rec.type;
            r.status = rec.status;
            r.created = std::to_string(rec.created_at);
            r.priority = rec.priority;
            tasks.push_back(r);
            count++;
        }
        return true;
    }

    int requeueTimeouts() override {
        std::lock_guard<std::mutex> lock(mutex_);
        int requeued = 0;
        uint64_t now = (uint64_t)time(nullptr);
        for (auto& [id, rec] : tasks_) {
            if (rec.status == orch::TASK_RUNNING && rec.claim_time > 0) {
                if (now - rec.claim_time > rec.timeout_s) {
                    rec.status = orch::TASK_PENDING;
                    rec.claimed_by = 0;
                    rec.claim_time = 0;
                    requeued++;
                }
            }
        }
        return requeued;
    }

    bool checkAndStoreNonce(const std::string& nonce) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (nonces_.count(nonce)) return false;
        nonces_.insert(nonce);
        return true;
    }

    // ── Sub-jobs ──
    bool createSubJob(uint32_t task_id, uint32_t sub_job_index,
                      const std::string& params_json, uint32_t& sub_job_id) override {
        std::lock_guard<std::mutex> lock(mutex_);
        sub_job_id = next_sub_job_id_++;
        SubJobRec rec;
        rec.id = sub_job_id;
        rec.task_id = task_id;
        rec.sub_job_index = sub_job_index;
        rec.params_json = params_json;
        rec.status = orch::SUBJOB_PENDING;
        rec.node_id = 0;
        sub_jobs_[sub_job_id] = rec;
        return true;
    }

    bool claimNextSubJob(uint32_t task_id, uint32_t node_id,
                         uint32_t& sub_job_id, uint32_t& sub_job_index,
                         std::string& params_json) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, rec] : sub_jobs_) {
            if (rec.task_id == task_id && rec.status == orch::SUBJOB_PENDING) {
                rec.status = orch::SUBJOB_CLAIMED;
                rec.node_id = node_id;
                sub_job_id = rec.id;
                sub_job_index = rec.sub_job_index;
                params_json = rec.params_json;
                return true;
            }
        }
        return false;
    }

    bool submitSubJobResult(uint32_t sub_job_id, uint32_t node_id,
                            uint8_t status, const std::string& result_json,
                            const std::string& error_msg) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = sub_jobs_.find(sub_job_id);
        if (it == sub_jobs_.end()) return false;
        it->second.status = status;
        it->second.result_data = result_json;
        it->second.error_msg = error_msg;
        it->second.node_id = node_id;
        return true;
    }

    bool getSubJobCounts(uint32_t task_id,
                         uint32_t& total, uint32_t& completed, uint32_t& failed) override {
        std::lock_guard<std::mutex> lock(mutex_);
        total = 0; completed = 0; failed = 0;
        for (auto& [id, rec] : sub_jobs_) {
            if (rec.task_id == task_id) {
                total++;
                if (rec.status == orch::SUBJOB_DONE) completed++;
                if (rec.status == orch::SUBJOB_FAILED) failed++;
            }
        }
        return true;
    }

    // ── Node capabilities (Stage 2) ──
    bool updateNodeCapabilities(uint32_t node_id, uint64_t ram_bytes,
                                uint64_t gpu_mem_bytes, uint32_t cpu_cores) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = nodes_.find(node_id);
        if (it == nodes_.end()) return false;
        it->second.ram_bytes = ram_bytes;
        it->second.gpu_mem_bytes = gpu_mem_bytes;
        it->second.cpu_cores = cpu_cores;
        return true;
    }

    bool getNodeCapabilities(uint32_t node_id, uint64_t& ram_bytes,
                             uint64_t& gpu_mem_bytes, uint32_t& cpu_cores) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = nodes_.find(node_id);
        if (it == nodes_.end()) { ram_bytes = gpu_mem_bytes = 0; cpu_cores = 1; return false; }
        ram_bytes = it->second.ram_bytes;
        gpu_mem_bytes = it->second.gpu_mem_bytes;
        cpu_cores = it->second.cpu_cores;
        return true;
    }

    bool updateTaskRequirements(uint32_t task_id, uint64_t est_ram, uint64_t est_gpu) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = tasks_.find(task_id);
        if (it == tasks_.end()) return false;
        it->second.est_ram_bytes = est_ram;
        it->second.est_gpu_mem = est_gpu;
        return true;
    }

    // ── Validation (Stage 3) ──
    bool getSubJobResults(uint32_t sub_job_id,
                          std::vector<std::string>& result_jsons,
                          std::vector<uint32_t>& node_ids) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, rec] : sub_jobs_) {
            if (rec.id == sub_job_id && !rec.result_data.empty()) {
                result_jsons.push_back(rec.result_data);
                node_ids.push_back(rec.node_id);
            }
        }
        // Собираем ВСЕ результаты для этого sub_job_index из всех sub_jobs с тем же task+index
        // (при redundancy > 1 один sub_job_index выполняется несколькими узлами)
        return true;
    }

    // Собрать все результаты для одного sub_job_index в рамках задачи
    bool getAllResultsForSubJob(uint32_t task_id, uint32_t sub_job_index,
                                 std::vector<std::string>& result_jsons,
                                 std::vector<uint32_t>& node_ids) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, rec] : sub_jobs_) {
            if (rec.task_id == task_id && rec.sub_job_index == sub_job_index &&
                !rec.result_data.empty()) {
                result_jsons.push_back(rec.result_data);
                node_ids.push_back(rec.node_id);
            }
        }
        return true;
    }

    // ── Volunteers & Leaderboard (Stage 6) ──
    bool registerVolunteer(uint32_t node_id, const std::string& display_name) override {
        std::lock_guard<std::mutex> lock(mutex_);
        VolRec v;
        v.node_id = node_id;
        v.name = display_name;
        v.points = 0;
        v.tasks = 0;
        v.ticks = 0;
        volunteers_[node_id] = v;
        return true;
    }

    bool addContribution(uint32_t node_id, uint32_t task_id, uint32_t sub_job_id,
                         uint64_t ticks, int points) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = volunteers_.find(node_id);
        if (it != volunteers_.end()) {
            it->second.tasks++;
            it->second.ticks += ticks;
            it->second.points += points;
            // Проверка бейджей
            if (it->second.tasks >= 1 && it->second.badges.find("First Contribution") == std::string::npos)
                it->second.badges += (it->second.badges.empty() ? "" : ",") + std::string("\"First Contribution\"");
            if (it->second.tasks >= 10 && it->second.badges.find("10 Tasks") == std::string::npos)
                it->second.badges += (it->second.badges.empty() ? "" : ",") + std::string("\"10 Tasks\"");
            if (it->second.ticks >= 1000000 && it->second.badges.find("1M Ticks") == std::string::npos)
                it->second.badges += (it->second.badges.empty() ? "" : ",") + std::string("\"1M Ticks\"");
        }
        return true;
    }

    bool getLeaderboard(int limit, std::string& json) override {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::pair<int, VolRec>> sorted;
        for (auto& [nid, v] : volunteers_) sorted.push_back({v.points, v});
        std::sort(sorted.begin(), sorted.end(), [](auto& a, auto& b) { return a.first > b.first; });
        std::stringstream ss;
        ss << "[";
        for (int i = 0; i < (int)sorted.size() && i < limit; i++) {
            if (i > 0) ss << ",";
            ss << "{\"rank\":" << (i + 1) << ",\"name\":\"" << sorted[i].second.name
               << "\",\"points\":" << sorted[i].second.points
               << ",\"tasks\":" << sorted[i].second.tasks
               << ",\"ticks\":" << sorted[i].second.ticks
               << ",\"badges\":[" << sorted[i].second.badges << "]}";
        }
        ss << "]";
        json = ss.str();
        return true;
    }

    bool getVolunteerStats(uint32_t node_id, std::string& json) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = volunteers_.find(node_id);
        if (it == volunteers_.end()) { json = "{\"error\":\"not found\"}"; return false; }
        std::stringstream ss;
        ss << "{\"name\":\"" << it->second.name
           << "\",\"total_points\":" << it->second.points
           << ",\"total_tasks\":" << it->second.tasks
           << ",\"total_ticks\":" << it->second.ticks
           << ",\"badges\":[" << it->second.badges << "]}";
        json = ss.str();
        return true;
    }

    // ── Evolution DB (Stage 4) ──
    bool createEvolutionRun(uint32_t task_id, uint32_t population_size,
                            uint32_t generations, uint32_t& run_id) override {
        run_id = next_evo_run_id_++;
        EvoRunRec r;
        r.id = run_id; r.task_id = task_id;
        r.pop_size = population_size; r.generations = generations;
        r.current_gen = 0; r.best_fitness = 0; r.status = 0;
        evo_runs_[run_id] = r;
        return true;
    }
    bool saveGenome(uint32_t run_id, uint32_t generation, uint32_t genome_index,
                    const std::string& genes_json, float fitness) override {
        EvoGenomeRec g;
        g.run_id = run_id; g.generation = generation;
        g.genome_index = genome_index; g.genes_json = genes_json; g.fitness = fitness;
        evo_genomes_.push_back(g);
        return true;
    }
    bool updateEvolutionRun(uint32_t run_id, uint32_t current_gen, float best_fitness,
                            uint8_t status = 0) override {
        auto it = evo_runs_.find(run_id);
        if (it == evo_runs_.end()) return false;
        it->second.current_gen = current_gen;
        it->second.best_fitness = best_fitness;
        if (status > 0) it->second.status = status;
        return true;
    }

    // ── Ontogenesis chain (Stage 5) ──
    bool updateSubJobParams(uint32_t sub_job_id, const std::string& params_json) override {
        auto it = sub_jobs_.find(sub_job_id);
        if (it == sub_jobs_.end()) return false;
        it->second.params_json = params_json;
        return true;
    }
    bool getSubJobIndex(uint32_t sub_job_id, uint32_t& sub_job_index) override {
        auto it = sub_jobs_.find(sub_job_id);
        if (it == sub_jobs_.end()) return false;
        sub_job_index = it->second.sub_job_index;
        return true;
    }

    bool updateSubJobValidation(uint32_t sub_job_id, uint8_t validation_status,
                                float deviation) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = sub_jobs_.find(sub_job_id);
        if (it == sub_jobs_.end()) return false;
        it->second.validation_status = validation_status;
        it->second.deviation = deviation;
        return true;
    }

    // ── Per-GPU device management ────────────────────────────────────
    bool upsertGpuDevice(uint32_t node_id, uint32_t device_index,
                          const std::string& name, uint32_t vendor_id,
                          const std::string& backend_type,
                          uint64_t global_mem_bytes, uint32_t max_compute_units) override {
        std::lock_guard<std::mutex> lock(mutex_);
        // Ищем существующий или создаём новый
        for (auto& [id, g] : gpu_devices_) {
            if (g.node_id == node_id && g.device_index == (int32_t)device_index) {
                g.device_name = name; g.vendor_id = vendor_id;
                g.backend_type = backend_type; g.global_mem_bytes = global_mem_bytes;
                g.max_compute_units = max_compute_units;
                return true;
            }
        }
        uint32_t new_id = next_gpu_id_++;
        gpu_devices_[new_id] = GpuRec{new_id, node_id, (int32_t)device_index, name,
                                       backend_type, vendor_id, global_mem_bytes,
                                       max_compute_units, 0, 0, 0, 0};
        return true;
    }

    bool getNodeGpuDevices(uint32_t node_id, std::vector<DBGpuDeviceRow>& devices) override {
        std::lock_guard<std::mutex> lock(mutex_);
        devices.clear();
        for (auto& [id, g] : gpu_devices_) {
            if (g.node_id == node_id) {
                devices.push_back({id, node_id, g.device_index, g.device_name,
                                   g.vendor_id, g.backend_type, g.global_mem_bytes,
                                   g.max_compute_units, g.status,
                                   g.current_task_id, g.current_sub_job_id, g.error_count});
            }
        }
        return true;
    }

    bool claimGpuForTask(uint32_t node_id, uint64_t required_vram_bytes,
                          uint32_t task_id, uint32_t sub_job_id,
                          uint32_t& gpu_device_id) override {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [id, g] : gpu_devices_) {
            if (g.node_id == node_id && g.status == 0 &&
                g.global_mem_bytes >= required_vram_bytes) {
                g.status = 1;
                g.current_task_id = task_id;
                g.current_sub_job_id = sub_job_id;
                gpu_device_id = id;
                return true;
            }
        }
        return false;
    }

    bool releaseGpu(uint32_t gpu_device_id) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = gpu_devices_.find(gpu_device_id);
        if (it == gpu_devices_.end()) return false;
        it->second.status = 0;
        it->second.current_task_id = 0;
        it->second.current_sub_job_id = 0;
        return true;
    }

    int getIdleGpuCount(uint32_t node_id) override {
        std::lock_guard<std::mutex> lock(mutex_);
        int count = 0;
        for (auto& [id, g] : gpu_devices_)
            if (g.node_id == node_id && g.status == 0) count++;
        return count;
    }

    bool updateGpuHeartbeat(uint32_t gpu_device_id, float, float, uint64_t) override {
        return gpu_devices_.count(gpu_device_id) > 0;
    }

    bool markGpuError(uint32_t gpu_device_id, const std::string&) override {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = gpu_devices_.find(gpu_device_id);
        if (it == gpu_devices_.end()) return false;
        it->second.error_count++;
        it->second.status = (it->second.error_count >= 3) ? 3 : 2;
        return true;
    }

private:
    bool connected_ = false;
    uint32_t next_id_ = 1;
    uint32_t next_task_id_ = 1;

    struct NodeRec {
        uint32_t id;
        std::string key;
        uint8_t type;
        std::string hostname;
        uint8_t status;
        uint64_t last_seen;
        float cpu_load = 0, gpu_load = 0;
        uint64_t mem_used = 0;
        uint32_t cur_task_id = 0;
        uint64_t ram_bytes = 0;
        uint64_t gpu_mem_bytes = 0;
        uint32_t cpu_cores = 1;
    };

    struct TaskRec {
        uint32_t id;
        uint8_t type;
        int priority;
        uint8_t redundancy;
        uint32_t timeout_s;
        uint8_t status;
        uint32_t owner_id;
        std::string params_json;
        std::string bion_url;
        uint64_t created_at;
        uint32_t claimed_by;
        uint64_t claim_time;
        std::string result_json;
        std::string bexp_url;
        std::string error_msg;
        uint64_t est_ram_bytes = 0;
        uint64_t est_gpu_mem = 0;
    };

    struct SubJobRec {
        uint32_t id;
        uint32_t task_id;
        uint32_t sub_job_index;
        std::string params_json;
        uint8_t status;
        uint32_t node_id;
        std::string result_data;
        std::string error_msg;
        uint8_t validation_status = 0;
        float deviation = 0.0f;
    };

    std::mutex mutex_;
    struct VolRec {
        uint32_t node_id;
        std::string name;
        int points = 0;
        int tasks = 0;
        uint64_t ticks = 0;
        std::string badges;
    };

    std::map<uint32_t, NodeRec> nodes_;
    std::map<uint32_t, TaskRec> tasks_;
    std::map<uint32_t, SubJobRec> sub_jobs_;
    std::map<uint32_t, VolRec> volunteers_;
    std::set<std::string> nonces_;

    struct GpuRec {
        uint32_t id, node_id;
        int32_t device_index;
        std::string device_name, backend_type;
        uint32_t vendor_id;
        uint64_t global_mem_bytes;
        uint32_t max_compute_units;
        uint8_t status;
        uint32_t current_task_id, current_sub_job_id;
        int error_count = 0;
    };
    std::map<uint32_t, GpuRec> gpu_devices_;
    uint32_t next_gpu_id_ = 1;

    struct EvoRunRec { uint32_t id, task_id, pop_size, generations, current_gen; float best_fitness; uint8_t status; };
    struct EvoGenomeRec { uint32_t run_id, generation, genome_index; std::string genes_json; float fitness; };
    std::map<uint32_t, EvoRunRec> evo_runs_;
    std::vector<EvoGenomeRec> evo_genomes_;
    uint32_t next_evo_run_id_ = 1;

    uint32_t next_sub_job_id_ = 1;
};
