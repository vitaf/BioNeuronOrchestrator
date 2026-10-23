// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orch_types.h — POD-структуры оркестратора
#include <cstdint>
#include <cstring>

#pragma pack(1)

namespace orch {

// ── Информация об узле (для API node/register) ──
struct NodeInfo {
    char     node_key[65];       // hardware key fingerprint (SHA-256 hex)
    uint8_t  node_type;          // NODE_TYPE_SERVER / NODE_TYPE_USER
    char     hostname[128];
    uint32_t gpu_count;
    // gpu_names — передаётся отдельным JSON-массивом в payload
};

// ── Информация о GPU (для API list_devices) ──
struct GpuDeviceInfo {
    char     name[128];
    uint32_t vendor_id;
    uint8_t  is_cpu;             // 1 = CPU-устройство (SYCL host)
    uint64_t global_mem_bytes;
    uint32_t max_compute_units;
};

// ── Параметры задачи (для постановки в очередь) ──
struct TaskParams {
    uint8_t  task_type;          // JOB_PARAMETER_SWEEP / JOB_ENSEMBLE / JOB_EMBRYOGENESIS
    uint32_t priority;
    uint8_t  redundancy;         // сколько узлов должны выполнить (для верификации)
    uint32_t timeout_s;          // таймаут на выполнение
    uint32_t param_count;        // количество параметров (для parameter_sweep)
    uint32_t seed_count;         // количество seeds (для ensemble)
    // params_json, bion_url, stimulus_json — передаются отдельно
};

// ── Результат выполнения задачи ──
struct TaskResult {
    uint32_t task_id;
    uint32_t node_id;
    uint8_t  status;             // TASK_DONE / TASK_FAILED
    uint32_t metric_count;       // количество метрик
    // metrics_json, error_msg, bexp_data — передаются отдельно
};

// ── Статус задачи (для дашборда) ──
struct TaskStatus {
    uint32_t task_id;
    uint8_t  task_type;
    uint8_t  status;
    uint32_t total_subtasks;
    uint32_t completed_subtasks;
    uint32_t failed_subtasks;
    uint64_t created_at;         // unix timestamp
    uint64_t completed_at;
};

// ── Heartbeat ──
struct Heartbeat {
    char     node_key[65];
    uint8_t  node_status;        // NODE_ONLINE / NODE_BUSY
    uint32_t current_task_id;    // 0 = нет активной задачи
    float    cpu_load;
    float    gpu_load;
    uint64_t mem_used_bytes;
};

// ── Параметр развёртки (parameter sweep) ──
struct SweepParam {
    char     name[32];       // e.g., "g_Na", "temperature", "g_Kv7"
    float    min_val;
    float    max_val;
    float    step;           // линейный шаг; 0 = логарифмическая шкала
    uint8_t  log_scale;      // 0=линейная, 1=log10
};

// ── Информация о подзадаче ──
struct SubJobInfo {
    uint32_t sub_job_id;
    uint32_t task_id;
    uint32_t sub_job_index;  // 0-based индекс в развёртке
    char     params_json[4096]; // параметры этого sub-job
    uint8_t  status;          // SUBJOB_PENDING/DONE/FAILED
};

// ── Возможности узла (Stage 2: memory check) ──
struct NodeCapabilities {
    uint64_t ram_bytes;
    uint64_t gpu_mem_bytes;
    uint32_t cpu_cores;
    char     gpu_name[128];
};

// ── Требования задачи к ресурсам ──
struct TaskRequirements {
    uint64_t estimated_ram_bytes;
    uint64_t estimated_gpu_mem;
    uint32_t min_cpu_cores;
};

// ── Метрики симуляции (для валидации) ──
struct MetricsBundle {
    float    mean_Vm_per_type[128];
    float    spike_count_per_type[128];
    float    synchrony_index;
    float    mean_firing_rate;
    float    burst_duration_ms;
    char     checksum[33];       // SHA-256 hex метрик
};

// ── Решение валидации ──
struct ValidationDecision {
    uint8_t  status;              // 0=awaiting, 1=validated, 2=divergent
    uint32_t majority_node;
    float    consensus_deviation;
    uint8_t  tie_breaker_needed;
};

// ── Конфигурация онтогенеза ──
struct OntogenesisConfig {
    uint32_t stages[4];      // тики на каждой стадии
    uint32_t total_ticks;    // всего тиков (сумма stages)
    float    temperature;
    float    pH;
    uint32_t checkpoint_interval; // тиков между чекпоинтами (default 50000)
};

// ── Конфигурация коннектома ──
struct ConnectomeConfig {
    uint32_t cell_types;     // количество типов клеток
    uint32_t sample_count;   // количество сэмплов
    uint8_t  sample_method;  // 0=LHS, 1=MCMC, 2=Bayesian
};

// ── Конфигурация эволюции ──
struct EvolutionConfig {
    uint32_t population_size;    // размер популяции (default 100)
    uint32_t generations;        // количество поколений (default 50)
    uint32_t genome_length;      // длина генома (количество генов)
    float    mutation_rate;      // вероятность мутации на ген (default 0.05)
    float    crossover_rate;     // вероятность кроссовера (default 0.7)
    uint32_t tournament_size;    // размер турнира для селекции (default 3)
    float    elite_fraction;     // доля элиты, сохраняемой без изменений (default 0.1)
    // gene_names, gene_mins, gene_maxs — передаются отдельными JSON-массивами
};

// ── Библиотека соединений для скрининга ──
struct ScreeningLibrary {
    char     name[64];
    uint32_t compound_count;
    // compounds_json — передаётся отдельно (массив {target, action, IC50, Emax})
};

// ── Датчики памяти (в heartbeat) ──
struct MemoryPressure {
    uint64_t rss_bytes;
    uint64_t available_bytes;
    uint32_t page_faults_per_s;
    float    compute_to_io_ratio;
};

} // namespace orch
#pragma pack()
