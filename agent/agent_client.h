// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// agent_client.h — HTTP-клиент к API оркестратора
#include <string>
#include <cstdint>

class AgentClient {
public:
    #ifdef AGENT_TEST_FRIEND
    friend struct AgentClientTestHelper;
    #endif
    AgentClient(const std::string& orchestrator_url);

    // Установить ключ узла для аутентификации
    void setNodeKey(const std::string& key) { node_key_ = key; }
    void setTls(bool enabled, const std::string& ca_file = "") {
        tls_enabled_ = enabled; tls_ca_file_ = ca_file;
    }

    // POST /api/v1/node/register — зарегистрировать узел (legacy, без per-GPU info)
    bool registerNode(const std::string& hostname, int gpu_count,
                      uint32_t& node_id, bool is_server = false,
                      uint64_t ram_bytes = 0, uint64_t gpu_mem = 0, uint32_t cpu_cores = 1,
                      const std::string& volunteer_name = "");

    // POST /api/v1/node/register — с per-GPU информацией (gpu_devices JSON)
    bool registerNodeWithGpus(const std::string& hostname,
                      uint32_t& node_id, bool is_server,
                      uint64_t ram_bytes, uint32_t cpu_cores,
                      const std::string& gpu_devices_json,
                      const std::string& volunteer_name = "");

    // POST /api/v1/task/claim — запросить задачу (возвращает sub-job info)
    bool claimTask(uint32_t& task_id, std::string& params_json, std::string& bion_url,
                   uint32_t& sub_job_id, uint32_t& sub_job_index, uint32_t& duration_ticks);

    // POST /api/v1/task/result — отправить результат
    bool submitResult(uint32_t task_id, bool success,
                      const std::string& result_json,
                      const std::string& bexp_path,
                      const std::string& error_msg = "",
                      uint32_t sub_job_id = 0);

    // POST /api/v1/task/heartbeat — heartbeat
    bool heartbeat(float cpu_load, float gpu_load, uint64_t mem_used,
                   uint32_t& pending_tasks);

    // Скачать файл по URL (BION с оркестратора)
    bool downloadFile(const std::string& url, const std::string& dest_path);

private:
    std::string orchestrator_url_;
    std::string node_key_;
    std::string session_key_;    // AES-256 ключ (hex) на сессию
    bool        tls_enabled_ = false;
    std::string tls_ca_file_;

    std::string httpPost(const std::string& path, const std::string& body);
    std::string httpGet(const std::string& path);
};
