// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_server.h — встроенный HTTP-сервер оркестратора
#include "orchestrator_config.h"
#include "orchestrator_db.h"
#include "orchestrator_queue.h"
#include "orchestrator_crypto.h"
#include "orchestrator_api.h"
#include <microhttpd.h>
#include <string>
#include <memory>
#include <atomic>

class OrchestratorServer {
public:
    OrchestratorServer();
    ~OrchestratorServer();

    bool init(const OrchestratorConfig& cfg, bool dev_mode = false);
    void run();              // блокирующий вызов
    void requestShutdown();  // graceful shutdown

private:
    OrchestratorConfig config_;
    std::unique_ptr<IDatabase> db_;
    std::unique_ptr<OrchestratorQueue> queue_;
    std::unique_ptr<OrchestratorCrypto> crypto_;
    std::unique_ptr<OrchestratorAPI> api_;
    MHD_Daemon* daemon_ = nullptr;
    std::atomic<bool> shutdown_{false};

    static MHD_Result handleRequest(void* cls, MHD_Connection* conn,
                                     const char* url, const char* method,
                                     const char* version, const char* upload_data,
                                     size_t* upload_data_size, void** ptr);
};
