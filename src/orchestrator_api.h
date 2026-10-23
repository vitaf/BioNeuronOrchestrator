// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_api.h — REST API оркестратора
#include "orchestrator_db_interface.h"
#include "orchestrator_queue.h"
#include "orchestrator_crypto.h"
#include <map>
#include <string>
#include <functional>

class OrchestratorAPI {
public:
    OrchestratorAPI(IDatabase& db, OrchestratorQueue& queue, OrchestratorCrypto& crypto);

    // Обработать HTTP-запрос. Возвращает тело ответа (JSON).
    std::string handleRequest(const std::string& method,
                               const std::string& path,
                               const std::string& body,
                               const std::string& auth_header,
                               int& status_code,
                               std::string& content_type);

    // Хелперы JSON (публичные для тестирования)
    static std::string jsonError(uint32_t code, const std::string& msg);
    static std::string jsonOk(const std::string& data);

private:
    IDatabase& db_;
    OrchestratorQueue& queue_;
    OrchestratorCrypto& crypto_;

    // Per-node session keys (AES-256, hex-encoded). Выдаются при регистрации.
    std::map<uint32_t, std::string> session_keys_;

    // Аутентификация: извлечь и проверить ключ узла
    bool authenticate(const std::string& auth_header, uint32_t& node_id, uint8_t& node_type);

    // Обработчики эндпоинтов
    std::string handleNodeRegister(const std::string& body, int& status);
    std::string handleTaskClaim(const std::string& body, uint32_t node_id, uint8_t node_type, int& status);
    std::string handleTaskResult(const std::string& body, uint32_t node_id, int& status);
    std::string handleHeartbeat(const std::string& body, uint32_t node_id, int& status);
    std::string handleTaskStatus(const std::string& path, int& status);
    std::string handleDashboard(int& status);
    std::string handleGpuStatus(int& status);

    // Stage 4 endpoints
    std::string handleCreateEvolution(const std::string& body, int& status);
    std::string handleCreateScreening(const std::string& body, int& status);

    // Stage 5 endpoints
    std::string handleCreateOntogenesis(const std::string& body, int& status);
    std::string handleCreateConnectome(const std::string& body, int& status);

    // Stage 6 endpoints
    std::string handleLeaderboard(const std::string& path, int& status);
    std::string handleVolunteerStats(const std::string& path, int& status);

    // Experiment (.bexp) endpoint
    std::string handleCreateExperiment(const std::string& body, int& status);
};
