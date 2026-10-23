// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "agent_client.h"
#include "common/json_parser.h"
#include "common/orch_log.h"
#include <algorithm>
#include <curl/curl.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

AgentClient::AgentClient(const std::string& orchestrator_url)
    : orchestrator_url_(orchestrator_url) {}

// ── curl helpers ──

static size_t curlWriteCb(void* data, size_t sz, size_t nmemb, void* userp) {
    auto* s = static_cast<std::string*>(userp);
    s->append((const char*)data, sz * nmemb);
    return sz * nmemb;
}

static size_t curlWriteFile(void* data, size_t sz, size_t nmemb, void* userp) {
    auto* f = static_cast<std::FILE*>(userp);
    return fwrite(data, sz, nmemb, f);
}

std::string AgentClient::httpPost(const std::string& path, const std::string& body) {
    CURL* curl = curl_easy_init();
    if (!curl) return "{}";
    std::string url = orchestrator_url_ + path;
    std::string response;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (!node_key_.empty()) {
        std::string auth = "Authorization: Bearer " + node_key_;
        headers = curl_slist_append(headers, auth.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)body.size());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    if (tls_enabled_) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        if (!tls_ca_file_.empty())
            curl_easy_setopt(curl, CURLOPT_CAINFO, tls_ca_file_.c_str());
    }

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        OLOG_ERROR("[AgentClient] POST %s failed: %s", path.c_str(), curl_easy_strerror(res));
        return "{}";
    }
    return response;
}

std::string AgentClient::httpGet(const std::string& path) {
    CURL* curl = curl_easy_init();
    if (!curl) return "{}";
    std::string url = orchestrator_url_ + path;
    std::string response;

    struct curl_slist* headers = nullptr;
    if (!node_key_.empty()) {
        std::string auth = "Authorization: Bearer " + node_key_;
        headers = curl_slist_append(headers, auth.c_str());
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    if (tls_enabled_) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        if (!tls_ca_file_.empty())
            curl_easy_setopt(curl, CURLOPT_CAINFO, tls_ca_file_.c_str());
    }

    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        OLOG_ERROR("[AgentClient] GET %s failed: %s", path.c_str(), curl_easy_strerror(res));
        return "{}";
    }
    return response;
}

// ── API методы ──

bool AgentClient::registerNode(const std::string& hostname, int gpu_count,
                                 uint32_t& node_id, bool is_server,
                                 uint64_t ram_bytes, uint64_t gpu_mem, uint32_t cpu_cores,
                                 const std::string& volunteer_name) {
    char body[1280];
    snprintf(body, sizeof(body),
        "{\"node_key\":\"%s\",\"node_type\":%d,\"hostname\":\"%s\",\"gpu_count\":%d,"
        "\"ram_bytes\":%lu,\"gpu_mem_bytes\":%lu,\"cpu_cores\":%u,\"volunteer_name\":\"%s\"}",
        node_key_.c_str(), is_server ? 0 : 1, hostname.c_str(), gpu_count,
        (unsigned long)ram_bytes, (unsigned long)gpu_mem, cpu_cores, volunteer_name.c_str());

    std::string resp = httpPost("/api/v1/node/register", body);
    node_id = (uint32_t)json_parser::get_int(resp, "node_id", 0);

    bool ok = (json_parser::get_string(resp, "ok") == "true");
    OLOG_INFO("[AgentClient] Node %sregistered: id=%u", ok ? "" : "NOT ", node_id);
    return ok && node_id > 0;
}

bool AgentClient::registerNodeWithGpus(const std::string& hostname,
                        uint32_t& node_id, bool is_server,
                        uint64_t ram_bytes, uint32_t cpu_cores,
                        const std::string& gpu_devices_json,
                        const std::string& volunteer_name) {
    // Формат: gpu_devices_json = "[{...},{...}]" — массив AgentGpuInfo
    std::string body = "{"
        "\"node_key\":\"" + node_key_ + "\","
        "\"node_type\":" + std::to_string(is_server ? 0 : 1) + ","
        "\"hostname\":\"" + hostname + "\","
        "\"gpu_count\":" + std::to_string(
            // Быстрый подсчёт: считаем '{' в JSON массиве
            std::count(gpu_devices_json.begin(), gpu_devices_json.end(), '{')
        ) + ","
        "\"ram_bytes\":" + std::to_string(ram_bytes) + ","
        "\"cpu_cores\":" + std::to_string(cpu_cores) + ","
        "\"gpu_devices\":" + gpu_devices_json + ","
        "\"volunteer_name\":\"" + volunteer_name + "\""
        "}";

    std::string resp = httpPost("/api/v1/node/register", body);
    node_id = (uint32_t)json_parser::get_int(resp, "node_id", 0);

    // Сохраняем сессионный ключ для AES-шифрования результатов
    std::string sk = json_parser::get_string(resp, "session_key");
    if (!sk.empty() && sk.size() == 64) session_key_ = sk;

    bool ok = (json_parser::get_string(resp, "ok") == "true");
    OLOG_INFO("[AgentClient] Node %sregistered (with %d GPUs): id=%u",
              ok ? "" : "NOT ",
              (int)std::count(gpu_devices_json.begin(), gpu_devices_json.end(), '{'),
              node_id);
    return ok && node_id > 0;
}

bool AgentClient::claimTask(uint32_t& task_id, std::string& params_json, std::string& bion_url,
                              uint32_t& sub_job_id, uint32_t& sub_job_index,
                              uint32_t& duration_ticks) {
    std::string resp = httpPost("/api/v1/task/claim", "{}");
    std::string tid_str = json_parser::get_string(resp, "task_id");
    if (tid_str.empty() || tid_str == "null") {
        return false;
    }

    task_id = (uint32_t)std::stoul(tid_str);
    params_json = json_parser::get_string(resp, "params");
    bion_url = json_parser::get_string(resp, "bion_url");
    sub_job_id = json_parser::get_int(resp, "sub_job_id", 0);
    sub_job_index = json_parser::get_int(resp, "sub_job_index", 0);
    duration_ticks = json_parser::get_int(resp, "duration_ticks", 10000);

    OLOG_INFO("[AgentClient] Task claimed: id=%u, sub_job=%u (idx %u), %u ticks",
           task_id, sub_job_id, sub_job_index, duration_ticks);
    return true;
}

bool AgentClient::submitResult(uint32_t task_id, bool success,
                                 const std::string& result_json,
                                 const std::string& bexp_path,
                                 const std::string& error_msg,
                                 uint32_t sub_job_id) {
    char body[16384];
    std::string escaped_result;
    for (char c : result_json) {
        if (c == '"') escaped_result += "\\\"";
        else if (c == '\n') escaped_result += "\\n";
        else escaped_result += c;
    }
    snprintf(body, sizeof(body),
        "{\"task_id\":%u,\"status\":%d,\"result_data\":\"%s\","
        "\"bexp_url\":\"%s\",\"error_msg\":\"%s\",\"sub_job_id\":%u}",
        task_id, success ? 3 : 4, escaped_result.c_str(),
        bexp_path.c_str(), error_msg.c_str(), sub_job_id);

    std::string resp = httpPost("/api/v1/task/result", body);
    bool ok = (json_parser::get_string(resp, "ok") == "true");
    OLOG_INFO("[AgentClient] Result submitted for task %u: %s", task_id, ok ? "OK" : "FAIL");
    return ok;
}

bool AgentClient::heartbeat(float cpu_load, float gpu_load, uint64_t mem_used,
                              uint32_t& pending_tasks) {
    char body[256];
    snprintf(body, sizeof(body),
        "{\"cpu_load\":%d,\"gpu_load\":%d,\"mem_used_bytes\":%llu}",
        (int)(cpu_load * 100), (int)(gpu_load * 100), (unsigned long long)mem_used);

    std::string resp = httpPost("/api/v1/task/heartbeat", body);
    pending_tasks = (uint32_t)json_parser::get_int(resp, "pending_tasks", 0);
    return (json_parser::get_string(resp, "ok") == "true");
}

bool AgentClient::downloadFile(const std::string& url, const std::string& dest_path) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    FILE* f = fopen(dest_path.c_str(), "wb");
    if (!f) { curl_easy_cleanup(curl); return false; }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteFile);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);  // 5 минут на скачивание

    CURLcode res = curl_easy_perform(curl);
    fclose(f);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        OLOG_ERROR("[AgentClient] Download failed: %s", curl_easy_strerror(res));
        unlink(dest_path.c_str());
        return false;
    }
    OLOG_INFO("[AgentClient] Downloaded: %s → %s", url.c_str(), dest_path.c_str());
    return true;
}
