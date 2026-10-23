// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_config.h"
#include "common/json_parser.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <iostream>
#include <unistd.h>

bool OrchestratorConfig::load(const char* path) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    std::string json = ss.str();

    using namespace json_parser;
    std::string err;

    bind_host = get_string(json, "bind_host");
    if (bind_host.empty()) bind_host = "127.0.0.1";
    bind_port = (uint16_t)get_int(json, "bind_port", 8090);

    web_root = get_string(json, "web_root");
    if (web_root.empty()) web_root = "/opt/mindcopy/share/orchestrator-web";

    db_host = get_string(json, "db_host");
    if (db_host.empty()) db_host = "127.0.0.1";
    db_port = (uint16_t)get_int(json, "db_port", 3306);
    db_name = get_string(json, "db_name");
    if (db_name.empty()) db_name = "mindcopy_orchestrator";
    db_user = get_string(json, "db_user");
    if (db_user.empty()) db_user = "mindcopy_orch";
    db_password = get_string(json, "db_password");

    db_backend = get_string(json, "db_backend");
    if (db_backend.empty()) db_backend = "sqlite";
    db_path = get_string(json, "db_path");
    if (db_path.empty()) db_path = "/var/lib/biocore/orchestrator/orchestrator.db";

    data_dir = get_string(json, "data_dir");
    if (data_dir.empty()) data_dir = "/var/lib/biocore/orchestrator";

    max_queue_size = (uint32_t)get_int(json, "max_queue_size", 10000);
    default_timeout = (uint32_t)get_int(json, "default_timeout", 3600);
    max_retries = (uint32_t)get_int(json, "max_retries", 3);
    result_ttl_days = (uint32_t)get_int(json, "result_ttl_days", 30);
    heartbeat_timeout = (uint32_t)get_int(json, "heartbeat_timeout", 90);

    // Логирование
    log_file = get_string(json, "log_file");
    if (log_file.empty()) log_file = "/var/log/orchestrator.log";
    int sz_mb;
    if (!validate_int(json, "log_max_size_mb", sz_mb, err, 1, 1024))
        sz_mb = 10;
    log_max_size = (int64_t)sz_mb * 1024 * 1024;
    if (!validate_int(json, "log_max_files", log_max_files, err, 2, 20))
        log_max_files = 5;

    // Валидация
    int tmp;
    if (!validate_int(json, "bind_port", tmp, err, 1, 65535, true)) {
        fprintf(stderr, "[Config] bind_port: %s\n", err.c_str()); return false;
    }
    bind_port = (uint16_t)tmp;
    if (!validate_int(json, "db_port", tmp, err, 1, 65535, true)) {
        fprintf(stderr, "[Config] db_port: %s\n", err.c_str()); return false;
    }
    db_port = (uint16_t)tmp;
    if (!validate_int(json, "max_queue_size", tmp, err, 100, 1000000)) {
        fprintf(stderr, "[Config] max_queue_size: %s\n", err.c_str()); return false;
    }
    max_queue_size = (uint32_t)tmp;
    if (!validate_int(json, "default_timeout", tmp, err, 10, 86400)) {
        fprintf(stderr, "[Config] default_timeout: %s\n", err.c_str()); return false;
    }
    default_timeout = (uint32_t)tmp;
    if (!validate_int(json, "max_retries", tmp, err, 0, 100)) {
        fprintf(stderr, "[Config] max_retries: %s\n", err.c_str()); return false;
    }
    max_retries = (uint32_t)tmp;
    if (!validate_int(json, "heartbeat_timeout", tmp, err, 5, 3600)) {
        fprintf(stderr, "[Config] heartbeat_timeout: %s\n", err.c_str()); return false;
    }
    heartbeat_timeout = (uint32_t)tmp;

    // TLS (опционально)
    tls_enabled = get_bool(json, "tls_enabled");
    tls_cert_file = get_string(json, "tls_cert_file");
    tls_key_file = get_string(json, "tls_key_file");

    return true;
}

std::string OrchestratorConfig::findConfigPath() {
    if (access("orchestrator.conf", R_OK) == 0) return "orchestrator.conf";
    const char* home = getenv("HOME");
    if (home) {
        std::string h = std::string(home) + "/.biocore/orchestrator.conf";
        if (access(h.c_str(), R_OK) == 0) return h;
    }
    if (access("/etc/biocore/orchestrator.conf", R_OK) == 0)
        return "/etc/biocore/orchestrator.conf";
    return "";
}

void OrchestratorConfig::print() const {
    printf(
        "Orchestrator Config:\n"
        "  Server: %s:%u\n"
        "  WebRoot: %s\n"
        "  DB: %s@%s:%u/%s\n"
        "  DataDir: %s\n"
        "  Queue: max=%u, timeout=%us, retries=%u\n"
        "  Results: ttl=%ud\n"
        "  Heartbeat timeout: %us\n"
        "  Log: %s (max %ld MB, %d files)\n",
        bind_host.c_str(), bind_port,
        web_root.c_str(),
        db_user.c_str(), db_host.c_str(), db_port, db_name.c_str(),
        data_dir.c_str(),
        max_queue_size, default_timeout, max_retries,
        result_ttl_days,
        heartbeat_timeout,
        log_file.empty() ? "(stdout)" : log_file.c_str(),
        (long)(log_max_size / (1024*1024)), log_max_files);
    if (tls_enabled) {
        printf("  TLS: ENABLED cert=%s key=%s\n",
               tls_cert_file.c_str(), tls_key_file.c_str());
    } else {
        printf("  TLS: disabled\n");
    }
}
