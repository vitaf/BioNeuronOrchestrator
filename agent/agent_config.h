// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// agent_config.h — конфигурация агента
#include <string>
#include <cstdint>

struct AgentConfig {
    // Оркестратор
    std::string orchestrator_url = "http://127.0.0.1:8090";
    std::string node_key_path    = "/etc/biocore/node_key";
    bool        orchestrator_tls = false;      // использовать HTTPS
    std::string tls_ca_file;                   // CA certificate (опционально)

    // Core daemon
    std::string core_daemon_path = "/opt/mindcopy/bin/biocore-daemon";
    std::string core_config_path = "/etc/biocore/biocore.conf";
    std::string bion_cache_dir   = "/var/cache/biocore/tasks";
    std::string results_dir      = "/var/lib/biocore/results";

    // Периоды (сек)
    uint32_t poll_interval    = 10;   // как часто проверять новые задачи
    uint32_t heartbeat_period = 30;

    // Ресурсы
    float max_cpu_load = 0.9f;        // не брать задачи если CPU > 90%
    int   max_gpu_temp = 85;          // не брать задачи если GPU > 85°C

    // Волонтёр (Stage 6)
    std::string volunteer_name = "";  // отображаемое имя на лидерборде

    bool load(const char* path);
    static std::string findConfigPath();
    void print() const;
};
