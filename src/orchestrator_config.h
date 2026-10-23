// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_config.h — JSON-конфигурация оркестратора
#include <string>
#include <cstdint>

struct OrchestratorConfig {
    // Сервер
    std::string bind_host     = "127.0.0.1";
    uint16_t    bind_port     = 8090;
    std::string web_root      = "/opt/mindcopy/share/orchestrator-web";

    // TLS (опционально, для production)
    bool        tls_enabled   = false;
    std::string tls_cert_file;        // fullchain.pem
    std::string tls_key_file;         // privkey.pem

    // База данных: "mysql" или "sqlite" (по умолчанию sqlite для local/dev)
    std::string db_backend    = "sqlite";
    std::string db_path       = "/var/lib/biocore/orchestrator/orchestrator.db";
    // MySQL (если db_backend=mysql)
    std::string db_host       = "127.0.0.1";
    uint16_t    db_port       = 3306;
    std::string db_name       = "mindcopy_orchestrator";
    std::string db_user       = "mindcopy_orch";
    std::string db_password   = "";

    // Криптография
    std::string data_dir      = "/var/lib/biocore/orchestrator";  // ключи, results

    // Управление задачами
    uint32_t max_queue_size   = 10000;       // макс. задач в очереди
    uint32_t default_timeout  = 3600;        // таймаут задачи по умолчанию (сек)
    uint32_t max_retries      = 3;           // перевыдач при падении узла
    uint32_t result_ttl_days  = 30;          // сколько хранить результаты

    // Управление узлами
    uint32_t heartbeat_timeout = 90;         // 3× heartbeat interval = узел offline

    // Логирование (как в Studio/Core)
    std::string log_file        = "/var/log/orchestrator.log";
    int64_t     log_max_size    = 10 * 1024 * 1024;  // 10 MB
    int         log_max_files   = 5;

    // JSON-файл конфигурации
    bool load(const char* path);
    static std::string findConfigPath();     // ищет orchestrator.conf
    void print() const;
};
