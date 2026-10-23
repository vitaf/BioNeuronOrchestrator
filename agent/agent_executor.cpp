// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "agent_executor.h"
#include "common/orch_log.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <signal.h>
#include <ctime>

AgentExecutor::AgentExecutor(const std::string& daemon_path, const std::string& config_path)
    : daemon_path_(daemon_path), config_path_(config_path) {}

bool AgentExecutor::executeTask(uint32_t task_id, const std::string& bion_path,
                     const std::string& params_json,
                     uint32_t duration_ticks, uint32_t timeout_s,
                     std::string& result_json, std::string& bexp_path,
                     std::string& error_msg,
                     const std::string& resume_from,
                     uint32_t checkpoint_interval,
                     int gpu_device_index,
                     const std::string& backend_type) {
    (void)timeout_s;
    OLOG_INFO("[AgentExecutor] Executing task %u: %s, %u ticks",
              task_id, bion_path.c_str(), duration_ticks);

    // Создать временную директорию для результатов
    char tmpdir[256];
    snprintf(tmpdir, sizeof(tmpdir), "/tmp/biocore_task_%u_XXXXXX", task_id);
    if (!mkdtemp(tmpdir)) {
        error_msg = "Failed to create temp dir";
        return false;
    }

    // Путь к выходному .bexp
    bexp_path = std::string(tmpdir) + "/output.bexp";

    // Записать params_json во временный файл
    std::string params_file;
    if (!params_json.empty() && params_json != "{}") {
        params_file = std::string(tmpdir) + "/params.json";
        std::ofstream pf(params_file);
        if (pf) {
            pf << params_json;
            pf.close();
        } else {
            params_file.clear();
        }
    }

    // Подготовить команду запуска демона в batch-режиме
    std::string args = buildDaemonArgs(task_id, bion_path, params_json, duration_ticks,
                                        gpu_device_index, backend_type);
    std::string cmd = daemon_path_ + " --batch " + args + " --bexp-output " + bexp_path;
    if (!params_file.empty()) {
        cmd += " --params-json " + params_file;
    }
    if (!resume_from.empty()) {
        cmd += " --resume-from " + resume_from;
    }
    if (checkpoint_interval > 0) {
        cmd += " --checkpoint-interval " + std::to_string(checkpoint_interval);
    }
    if (!config_path_.empty()) {
        cmd += " --config " + config_path_;
    }

    OLOG_INFO("[AgentExecutor] Command: %s", cmd.c_str());

    // Запуск через fork+exec
    child_pid_ = fork();
    if (child_pid_ < 0) {
        error_msg = "fork() failed";
        rmdir(tmpdir);
        return false;
    }

    if (child_pid_ == 0) {
        // Дочерний процесс: установка GPU-специфичных переменных окружения
        if (gpu_device_index >= 0) {
            if (backend_type == "cuda") {
                setenv("CUDA_VISIBLE_DEVICES", std::to_string(gpu_device_index).c_str(), 1);
            } else if (backend_type == "intel") {
                setenv("ONEAPI_DEVICE_SELECTOR",
                       ("level_zero:gpu." + std::to_string(gpu_device_index)).c_str(), 1);
            }
            setenv("BIOCORE_GPU_DEVICE", std::to_string(gpu_device_index).c_str(), 1);
        }
        execl("/bin/sh", "sh", "-c", cmd.c_str(), (char*)nullptr);
        _exit(1);
    }

    // Ожидание завершения
    int status = 0;
    time_t start = time(nullptr);
    while (true) {
        pid_t w = waitpid(child_pid_, &status, WNOHANG);
        if (w == child_pid_) break;
        if (w < 0) { error_msg = "waitpid failed"; return false; }
        if (time(nullptr) - start > (time_t)timeout_s) {
            ::kill(child_pid_, SIGTERM);
            sleep(1);
            ::kill(child_pid_, SIGKILL);
            error_msg = "Task timed out";
            child_pid_ = -1;
            return false;
        }
        usleep(500000); // 500ms
    }
    child_pid_ = -1;

    // GPU crash detection: если процесс убит сигналом — вероятно GPU driver crash
    if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        char buf[128];
        snprintf(buf, sizeof(buf), "Daemon killed by signal %d (%s) — likely GPU crash",
                 sig, (sig == SIGSEGV) ? "SIGSEGV" :
                      (sig == SIGABRT) ? "SIGABRT" :
                      (sig == SIGKILL) ? "SIGKILL" : "UNKNOWN");
        error_msg = buf;
        OLOG_ERROR("[AgentExecutor] %s", buf);
        return false;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        error_msg = "Daemon exited with error";
        return false;
    }

    // Проверить, что .bexp создан
    struct stat st;
    if (stat(bexp_path.c_str(), &st) != 0) {
        error_msg = "No .bexp output file";
        return false;
    }

    // Собрать метрики
    result_json = collectMetrics(bexp_path);
    OLOG_INFO("[AgentExecutor] Task %u completed: %s", task_id, result_json.c_str());

    return true;
}

bool AgentExecutor::isRunning() const {
    if (child_pid_ <= 0) return false;
    return ::kill(child_pid_, 0) == 0;
}

void AgentExecutor::kill() {
    if (child_pid_ > 0) {
        ::kill(child_pid_, SIGTERM);
        sleep(1);
        ::kill(child_pid_, SIGKILL);
        child_pid_ = -1;
    }
}

std::string AgentExecutor::buildDaemonArgs(uint32_t task_id, const std::string& bion_path,
                                              const std::string& params_json,
                                              uint32_t duration_ticks,
                                              int gpu_device_index,
                                              const std::string& backend_type) {
    std::stringstream args;
    args << "--load-bion " << bion_path
         << " --ticks " << duration_ticks
         << " --task-id " << task_id;

    // GPU device selection: --gpu-device N (если указан)
    if (gpu_device_index >= 0) {
        args << " --gpu-device " << gpu_device_index;
    }

    // Простая парсинг params_json для извлечения seed
    auto seed_pos = params_json.find("\"seed\"");
    if (seed_pos != std::string::npos) {
        auto colon = params_json.find(":", seed_pos);
        if (colon != std::string::npos) {
            auto val_start = params_json.find_first_not_of(" \t\n\r", colon + 1);
            if (val_start != std::string::npos) {
                auto val_end = params_json.find_first_of(", \t\n\r}]", val_start);
                if (val_end != std::string::npos) {
                    args << " --seed " << params_json.substr(val_start, val_end - val_start);
                }
            }
        }
    }
    return args.str();
}

std::string AgentExecutor::collectMetrics(const std::string& bexp_path) {
    // Чтение .bexp — в формате BION Experiment.
    // Для v1 собираем базовые метрики из заголовка.
    std::stringstream json;
    json << "{";

    std::ifstream f(bexp_path, std::ios::binary);
    if (f) {
        // Читаем сигнатуру (4 байта: 'BEXP') + version (u32)
        char sig[5] = {0};
        f.read(sig, 4);
        uint32_t version = 0;
        f.read((char*)&version, 4);

        json << "\"format\":\"bexp_v" << version << "\"";
        json << ",\"file\":\"" << bexp_path << "\"";

        // Размер файла
        f.seekg(0, std::ios::end);
        json << ",\"size_bytes\":" << f.tellg();
    } else {
        json << "\"error\":\"cannot read bexp\"";
    }

    json << "}";
    return json.str();
}

// ── Системные метрики ──

float AgentExecutor::getCpuLoad() {
    std::ifstream f("/proc/loadavg");
    if (f) { float v; f >> v; return v; }
    return 0.0f;
}

float AgentExecutor::getGpuLoad() {
    // Попытка Intel GPU через sysfs
    {
        std::ifstream f("/sys/class/drm/card0/gt/cur_freq");
        if (f) { int freq; f >> freq; return std::min(1.0f, (float)freq / 1100000.0f); }
    }
    // Попытка NVIDIA GPU через nvidia-smi
    {
        FILE* p = popen("nvidia-smi --query-gpu=utilization.gpu --format=csv,noheader,nounits 2>/dev/null", "r");
        if (p) {
            char buf[32] = {};
            if (fgets(buf, sizeof(buf), p)) {
                int util = atoi(buf);
                pclose(p);
                return (float)util / 100.0f;
            }
            pclose(p);
        }
    }
    return 0.0f;
}

uint64_t AgentExecutor::getMemUsed() {
    std::ifstream f("/proc/self/status");
    std::string line;
    while (std::getline(f, line)) {
        if (line.find("VmRSS:") == 0) {
            uint64_t kb;
            sscanf(line.c_str(), "VmRSS: %lu", &kb);
            return kb * 1024;
        }
    }
    return 0;
}
