// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
// agent_main.cpp — точка входа BioNeuron Agent (распределённый вычислительный узел)

#include "agent_config.h"
#include "agent_client.h"
#include "agent_executor.h"
#include "agent_gpu_probe.h"
#include "common/orch_log.h"
#include <algorithm>
#include <cstdio>
#include <csignal>
#include <cstring>
#include <fstream>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/utsname.h>

static volatile bool g_running = true;

static void handle_signal(int sig) {
    OLOG_WARN("[Agent] Signal %d. Shutting down...", sig);
    g_running = false;
}

// Чтение node_key из файла (64 hex символа)
static std::string loadNodeKey(const std::string& path) {
    std::ifstream f(path);
    if (!f) {
        OLOG_ERROR("[Agent] Node key not found at %s", path.c_str());
        return "";
    }
    std::string key;
    std::getline(f, key);
    while (!key.empty() && (key.back() == '\n' || key.back() == '\r'))
        key.pop_back();
    if (key.size() != 64) {
        OLOG_ERROR("[Agent] Invalid node key (expected 64 hex chars, got %zu)", key.size());
        return "";
    }
    return key;
}

static std::string getHostname() {
    struct utsname buf;
    if (uname(&buf) == 0) return buf.nodename;
    return "unknown";
}

static int countGpus(std::string& gpu_types_out) {
    // Считаем DRM-устройства и определяем вендора
    int count = 0;
    gpu_types_out.clear();
    for (int i = 0; i < 8; i++) {
        char path[64];
        snprintf(path, sizeof(path), "/sys/class/drm/card%d", i);
        struct stat st;
        if (stat(path, &st) != 0) continue;
        // Читаем vendor ID
        char vendor_path[96];
        snprintf(vendor_path, sizeof(vendor_path), "/sys/class/drm/card%d/device/vendor", i);
        std::ifstream vf(vendor_path);
        std::string vendor_line;
        if (vf && std::getline(vf, vendor_line)) {
            if (vendor_line.find("0x8086") != std::string::npos)
                gpu_types_out += "intel,";
            else if (vendor_line.find("0x10de") != std::string::npos)
                gpu_types_out += "nvidia,";
            else
                gpu_types_out += "other,";
        } else {
            gpu_types_out += "other,";
        }
        count++;
    }
    if (!gpu_types_out.empty()) gpu_types_out.pop_back();  // убрать последнюю запятую
    return count > 0 ? count : 1;  // хотя бы 1 (CPU fallback)
}

int main(int argc, char* argv[]) {
    orch_log_init(nullptr, 10*1024*1024, 5);  // stdout по умолчанию
    setbuf(stdout, nullptr);  // unbuffered — логи видны сразу
    printf("MindCopy BioNeuron Agent v0.1.0\n");
    printf("Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Feshin\n\n");

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    // ── Конфигурация ──
    std::string config_path;
    if (argc > 1) config_path = argv[1];
    else config_path = AgentConfig::findConfigPath();

    if (config_path.empty()) {
        OLOG_ERROR("Config not found. Create agent.conf or pass path as argument.");
        return 1;
    }
    OLOG_INFO("[Agent] Config: %s", config_path.c_str());

    AgentConfig cfg;
    if (!cfg.load(config_path.c_str())) {
        OLOG_ERROR("Failed to load config");
        return 1;
    }
    cfg.print();

    // ── Ключ узла ──
    std::string node_key = loadNodeKey(cfg.node_key_path);
    if (node_key.empty()) {
        OLOG_ERROR("[Agent] Node key required. Generate with: sha256sum /etc/machine-id");
        return 1;
    }

    // ── Создать директории ──
    mkdir(cfg.bion_cache_dir.c_str(), 0755);
    mkdir(cfg.results_dir.c_str(), 0755);

    // ── Подключение к оркестратору ──
    AgentClient client(cfg.orchestrator_url);
    client.setNodeKey(node_key);
    if (cfg.orchestrator_tls) {
        client.setTls(true, cfg.tls_ca_file);
    }

    auto gpu_devices = probeGpus();
    std::string gpu_json = gpuArrayToJson(gpu_devices);
    OLOG_INFO("[Agent] Detected %zu GPU(s)", gpu_devices.size());
    std::string hostname = getHostname();

    // Читаем объём RAM из /proc/meminfo
    uint64_t ram_bytes = 0;
    std::ifstream meminfo("/proc/meminfo");
    if (meminfo) {
        std::string line;
        while (std::getline(meminfo, line)) {
            if (line.find("MemTotal:") == 0) {
                unsigned long kb = 0;
                sscanf(line.c_str(), "MemTotal: %lu kB", &kb);
                ram_bytes = kb * 1024;
                break;
            }
        }
    }
    uint32_t cpu_cores = (uint32_t)sysconf(_SC_NPROCESSORS_ONLN);

    uint32_t node_id = 0;
    if (!client.registerNodeWithGpus(hostname, node_id, false,
                              ram_bytes, cpu_cores, gpu_json, cfg.volunteer_name)) {
        OLOG_ERROR("[Agent] Failed to register with orchestrator. Will retry...");
    } else if (!cfg.volunteer_name.empty()) {
        OLOG_INFO("[Agent] Registered as volunteer: %s (node %u)", cfg.volunteer_name.c_str(), node_id);
    }

    // ── Исполнитель ──
    AgentExecutor executor(cfg.core_daemon_path, cfg.core_config_path);

    // ── Главный цикл ──
    uint32_t heartbeat_counter = 0;
    uint32_t current_task_id = 0;

    OLOG_INFO("[Agent] Entering main loop. Poll interval: %us", cfg.poll_interval);

    while (g_running) {
        // Heartbeat (каждые heartbeat_period секунд, или каждые N итераций)
        if (heartbeat_counter >= cfg.heartbeat_period / cfg.poll_interval) {
            heartbeat_counter = 0;
            uint32_t pending = 0;
            client.heartbeat(
                AgentExecutor::getCpuLoad(),
                AgentExecutor::getGpuLoad(),
                AgentExecutor::getMemUsed(),
                pending);
        }
        heartbeat_counter++;

        // Проверить загрузку CPU перед запросом задачи
        if (AgentExecutor::getCpuLoad() > cfg.max_cpu_load) {
            sleep(cfg.poll_interval);
            continue;
        }

        // Запросить задачу
        uint32_t task_id = 0, sub_job_id = 0, sub_job_index = 0, duration_ticks = 10000;
        std::string params_json, bion_url;

        if (!client.claimTask(task_id, params_json, bion_url,
                              sub_job_id, sub_job_index, duration_ticks)) {
            sleep(cfg.poll_interval);
            continue;
        }

        current_task_id = task_id;
        OLOG_INFO("[Agent] Got task %u (sub_job %u, idx %u). Downloading BION...",
               task_id, sub_job_id, sub_job_index);

        // Скачать BION
        char bion_path[256];
        snprintf(bion_path, sizeof(bion_path), "%s/task_%u.bion",
                 cfg.bion_cache_dir.c_str(), task_id);

        if (!bion_url.empty()) {
            if (!client.downloadFile(bion_url, bion_path)) {
                OLOG_ERROR("[Agent] BION download failed for task %u", task_id);
                client.submitResult(task_id, false, "{}", "",
                                    "BION download failed");
                current_task_id = 0;
                continue;
            }
        }

        // Выполнить задачу
        OLOG_INFO("[Agent] Executing task %u (sub_job %u)...", task_id, sub_job_id);
        std::string result_json, bexp_path, error_msg;

        bool ok = executor.executeTask(task_id, bion_path, params_json,
                                        duration_ticks, 3600,
                                        result_json, bexp_path, error_msg);

        // Отправить результат
        client.submitResult(task_id, ok, result_json, bexp_path, error_msg, sub_job_id);
        current_task_id = 0;

        // Очистить кэш
        unlink(bion_path);
    }

    OLOG_INFO("[Agent] Shutdown complete.");
    return 0;
}
