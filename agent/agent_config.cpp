// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "agent_config.h"
#include "common/orch_log.h"
#include "common/json_parser.h"
#include <fstream>
#include <sstream>
#include <cstdio>
#include <unistd.h>

bool AgentConfig::load(const char* path) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    std::string json = ss.str();

    using namespace json_parser;
    std::string err;

    // Строковые поля
    if (!validate_url(json, "orchestrator_url", orchestrator_url, err)) {
        OLOG_ERROR("[AgentConfig] orchestrator_url: %s", err.c_str());
        return false;
    }
    if (!validate_path(json, "node_key_path", node_key_path, err)) {
        OLOG_ERROR("[AgentConfig] node_key_path: %s", err.c_str());
        return false;
    }
    if (!validate_path(json, "core_daemon_path", core_daemon_path, err)) {
        OLOG_ERROR("[AgentConfig] core_daemon_path: %s", err.c_str());
        return false;
    }
    if (!validate_path(json, "core_config_path", core_config_path, err)) {
        OLOG_ERROR("[AgentConfig] core_config_path: %s", err.c_str());
        return false;
    }

    bion_cache_dir = get_string(json, "bion_cache_dir");
    if (bion_cache_dir.empty()) bion_cache_dir = "/var/cache/biocore/tasks";
    results_dir = get_string(json, "results_dir");
    if (results_dir.empty()) results_dir = "/var/lib/biocore/results";

    // Числовые поля с валидацией
    int tmp;
    if (!validate_int(json, "poll_interval", tmp, err, 1, 3600)) {
        OLOG_ERROR("[AgentConfig] poll_interval: %s", err.c_str());
        return false;
    }
    poll_interval = (uint32_t)tmp;
    if (!validate_int(json, "heartbeat_period", tmp, err, 5, 3600)) {
        OLOG_ERROR("[AgentConfig] heartbeat_period: %s", err.c_str());
        return false;
    }
    heartbeat_period = (uint32_t)tmp;

    float ftmp;
    if (!validate_float(json, "max_cpu_load", ftmp, err, 0.0f, 1.0f)) {
        OLOG_ERROR("[AgentConfig] max_cpu_load: %s", err.c_str());
        return false;
    }
    max_cpu_load = ftmp;
    if (!validate_int(json, "max_gpu_temp", tmp, err, 20, 120)) {
        OLOG_ERROR("[AgentConfig] max_gpu_temp: %s", err.c_str());
        return false;
    }
    max_gpu_temp = tmp;

    // TLS (опционально)
    orchestrator_tls = get_bool(json, "orchestrator_tls");
    tls_ca_file = get_string(json, "tls_ca_file");

    return true;
}

std::string AgentConfig::findConfigPath() {
    if (access("agent.conf", R_OK) == 0) return "agent.conf";
    const char* home = getenv("HOME");
    if (home) {
        std::string h = std::string(home) + "/.biocore/agent.conf";
        if (access(h.c_str(), R_OK) == 0) return h;
    }
    if (access("/etc/biocore/agent.conf", R_OK) == 0)
        return "/etc/biocore/agent.conf";
    return "";
}

void AgentConfig::print() const {
    OLOG_INFO("Agent Config:\n"
        "  Orchestrator: %s\n"
        "  Core daemon:  %s\n"
        "  Cache dir:    %s\n"
        "  Results dir:  %s\n"
        "  Poll:         %us\n"
        "  Heartbeat:    %us\n"
        "  Max CPU:      %.1f\n"
        "  Max GPU temp: %d",
        orchestrator_url.c_str(), core_daemon_path.c_str(),
        bion_cache_dir.c_str(), results_dir.c_str(),
        poll_interval, heartbeat_period,
        max_cpu_load, max_gpu_temp
    );
}
