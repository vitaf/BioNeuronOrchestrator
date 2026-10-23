// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_server.h"
#include "orchestrator_db_sqlite.h"
#include "common/orch_log.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sys/stat.h>
#include <cerrno>
#include <sstream>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>

OrchestratorServer::OrchestratorServer() = default;

OrchestratorServer::~OrchestratorServer() {
    if (daemon_) {
        MHD_stop_daemon(daemon_);
        daemon_ = nullptr;
    }
}

bool OrchestratorServer::init(const OrchestratorConfig& cfg, bool dev_mode) {
    config_ = cfg;
    config_.print();

    // Создать data_dir если не существует (иначе SQLite open упадёт)
    if (mkdir(cfg.data_dir.c_str(), 0755) != 0 && errno != EEXIST) {
        OLOG_ERROR("[Server] Cannot create data directory: %s (errno=%d)",
                   cfg.data_dir.c_str(), errno);
        return false;
    }

    // База данных
    if (dev_mode || cfg.db_backend == "sqlite") {
        auto sqlite_db = std::make_unique<OrchestratorDBSQLite>();
        if (!sqlite_db->open(cfg.db_path)) {
            OLOG_ERROR("[Server] SQLite open failed: %s", cfg.db_path.c_str());
            return false;
        }
        db_ = std::move(sqlite_db);
        OLOG_INFO("[Server] SQLite backend: %s", cfg.db_path.c_str());
    } else {
        auto real_db = std::make_unique<OrchestratorDB>();
        if (!real_db->connect(cfg)) {
            OLOG_ERROR("[Server] DB connection failed");
            return false;
        }
        db_ = std::move(real_db);
    }

    crypto_ = std::make_unique<OrchestratorCrypto>();
    if (!crypto_->init(cfg.data_dir)) {
        OLOG_ERROR("[Server] Crypto init failed");
        return false;
    }

    // Очистка старых узлов при старте (heartbeat_timeout × 2)
    int cleaned = db_->cleanupStaleNodes((int)cfg.heartbeat_timeout * 2);
    if (cleaned > 0)
        OLOG_INFO("[Server] Cleaned up %d stale node(s)", cleaned);

    queue_ = std::make_unique<OrchestratorQueue>(*db_, cfg.max_queue_size);
    api_ = std::make_unique<OrchestratorAPI>(*db_, *queue_, *crypto_);

    OLOG_INFO("[Server] All components initialized. Starting HTTP on %s:%u...",
              cfg.bind_host.c_str(), cfg.bind_port);

    return true;
}

void OrchestratorServer::run() {
    unsigned int flags = MHD_USE_AUTO | MHD_USE_INTERNAL_POLLING_THREAD
                       | MHD_USE_ERROR_LOG;
    if (config_.tls_enabled) {
        flags |= MHD_USE_TLS;
    }

    // Читаем сертификаты в память для MHD (требует null-terminated strings)
    std::string cert_pem, key_pem;
    if (config_.tls_enabled) {
        auto readFile = [](const std::string& path) -> std::string {
            std::ifstream f(path);
            if (!f) return "";
            std::stringstream ss;
            ss << f.rdbuf();
            return ss.str();
        };
        cert_pem = readFile(config_.tls_cert_file);
        key_pem = readFile(config_.tls_key_file);
        if (cert_pem.empty() || key_pem.empty()) {
            OLOG_ERROR("[Server] TLS enabled but cert/key file missing or empty");
            OLOG_ERROR("[Server]   cert=%s key=%s",
                       config_.tls_cert_file.c_str(), config_.tls_key_file.c_str());
            return;
        }
    }

    daemon_ = MHD_start_daemon(
        flags,
        config_.bind_port,
        nullptr, nullptr,
        &OrchestratorServer::handleRequest, this,
        MHD_OPTION_CONNECTION_TIMEOUT, 30u,
        MHD_OPTION_THREAD_POOL_SIZE, 4u,
        config_.tls_enabled ? MHD_OPTION_HTTPS_MEM_CERT : MHD_OPTION_END,
        cert_pem.c_str(),
        config_.tls_enabled ? MHD_OPTION_HTTPS_MEM_KEY : MHD_OPTION_END,
        key_pem.c_str(),
        MHD_OPTION_END);

    if (!daemon_) {
        OLOG_ERROR("[Server] MHD_start_daemon failed");
        return;
    }

    const char* proto = config_.tls_enabled ? "https" : "http";
    OLOG_INFO("[Server] Listening on %s://%s:%u/", proto,
              config_.bind_host.c_str(), config_.bind_port);

    // Блокировка до сигнала завершения + periodic maintenance
    const int CLEANUP_INTERVAL_S = 60;  // раз в минуту
    int ticks_since_cleanup = 0;
    while (!shutdown_.load()) {
        sleep(1);
        if (++ticks_since_cleanup >= CLEANUP_INTERVAL_S) {
            ticks_since_cleanup = 0;
            // Очистка зависших узлов (не отвечали > heartbeat_timeout × 2)
            int cleaned = db_->cleanupStaleNodes((int)config_.heartbeat_timeout * 2);
            if (cleaned > 0)
                OLOG_INFO("[Server] Periodic cleanup: removed %d stale node(s)", cleaned);
            // Переочередование протухших задач
            int requeued = queue_->requeueTimeouts();
            if (requeued > 0)
                OLOG_INFO("[Server] Periodic requeue: returned %d timed-out task(s) to pending", requeued);
        }
    }

    MHD_stop_daemon(daemon_);
    daemon_ = nullptr;
    OLOG_INFO("[Server] Shut down.");
}

void OrchestratorServer::requestShutdown() {
    shutdown_.store(true);
}

// ── MHD callback ──

struct ConnectionState {
    std::string method;
    std::string url;
    std::string body;
    std::string auth_header;
    bool headers_parsed = false;
};

MHD_Result OrchestratorServer::handleRequest(void* cls, MHD_Connection* conn,
                                               const char* url, const char* method,
                                               const char* version,
                                               const char* upload_data,
                                               size_t* upload_data_size,
                                               void** ptr) {
    (void)version;
    auto* server = static_cast<OrchestratorServer*>(cls);

    // Первый вызов: создать состояние
    if (*ptr == nullptr) {
        auto* state = new ConnectionState();
        state->method = method;
        state->url = url;

        // Извлечь заголовок Authorization
        const char* auth = MHD_lookup_connection_value(conn, MHD_HEADER_KIND, "Authorization");
        if (auth) state->auth_header = auth;

        *ptr = state;
        return MHD_YES;
    }

    auto* state = static_cast<ConnectionState*>(*ptr);

    // Собрать тело запроса
    if (*upload_data_size > 0) {
        state->body.append(upload_data, *upload_data_size);
        *upload_data_size = 0;
        return MHD_YES;
    }

    // Обработать запрос
    int status_code = 500;
    std::string content_type;
    std::string response = server->api_->handleRequest(
        state->method, state->url, state->body, state->auth_header,
        status_code, content_type);

    MHD_Response* mhd_resp = MHD_create_response_from_buffer(
        response.size(), (void*)response.data(), MHD_RESPMEM_MUST_COPY);
    MHD_add_response_header(mhd_resp, "Content-Type", content_type.c_str());
    MHD_add_response_header(mhd_resp, "Access-Control-Allow-Origin", "*");

    MHD_Result ret = MHD_queue_response(conn, (unsigned int)status_code, mhd_resp);
    MHD_destroy_response(mhd_resp);

    delete state;
    *ptr = nullptr;
    return ret;
}
