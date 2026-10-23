// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
// orchestrator_main.cpp — точка входа Orchestrator Server

#include "orchestrator_server.h"
#include "orchestrator_config.h"
#include "common/orch_log.h"
#include <cstdio>
#include <cstring>
#include <csignal>
#include <cstdlib>
#include <unistd.h>

static OrchestratorServer* g_server = nullptr;

static void handle_signal(int sig) {
    // В signal handler — только write()
    const char* msg = "\n[Server] Signal received. Shutting down...\n";
    write(STDERR_FILENO, msg, strlen(msg));
    if (g_server) g_server->requestShutdown();
}

int main(int argc, char* argv[]) {
    OLOG_INFO("MindCopy Orchestrator Server v0.1.0");
    OLOG_INFO("Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Feshin");

    // ── Конфигурация ──
    std::string config_path;
    bool dev_mode = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dev") == 0) {
            dev_mode = true;
        } else {
            config_path = argv[i];
        }
    }
    if (config_path.empty()) config_path = OrchestratorConfig::findConfigPath();

    if (config_path.empty() && !dev_mode) {
        OLOG_ERROR("Config file not found. Create orchestrator.conf or use --dev for in-memory mode.");
        return 1;
    }

    OrchestratorConfig cfg;
    if (!config_path.empty()) {
        OLOG_INFO("Loading config: %s", config_path.c_str());
        if (!cfg.load(config_path.c_str())) {
            OLOG_ERROR("Failed to load config from: %s", config_path.c_str());
            return 1;
        }
    } else {
        // Dev mode без конфига — дефолтные настройки
        OLOG_INFO("Dev mode: in-memory database, no config file needed");
    }

    // ── Инициализация логирования в файл ──
    orch_log_init(cfg.log_file.c_str(), cfg.log_max_size, cfg.log_max_files);

    // ── Сигналы ──
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    // ── Запуск ──
    OrchestratorServer server;
    g_server = &server;

    if (!server.init(cfg, dev_mode)) {
        OLOG_ERROR("Server initialization failed.");
        orch_log_close();
        return 1;
    }

    server.run();  // блокирующий

    orch_log_close();
    return 0;
}
