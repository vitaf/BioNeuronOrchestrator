// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_api.h"
#include "common/orch_protocol.h"
#include "common/orch_types.h"
#include "common/json_parser.h"
#include <cstring>
#include <cstdio>
#include <random>
#include <ctime>
#include <cstring>
#include <sstream>

OrchestratorAPI::OrchestratorAPI(IDatabase& db, OrchestratorQueue& queue,
                                   OrchestratorCrypto& crypto)
    : db_(db), queue_(queue), crypto_(crypto) {}

// ── Простой JSON-парсинг через общий json_parser ──
namespace {
inline std::string jsonGetString(const std::string& json, const std::string& key) {
    return json_parser::get_string(json, key);
}
inline int jsonGetInt(const std::string& json, const std::string& key, int defval) {
    return json_parser::get_int(json, key, defval);
}
inline float jsonGetFloat(const std::string& json, const std::string& key, float defval) {
    return json_parser::get_float(json, key, defval);
}
inline std::string jsonGetRaw(const std::string& json, const std::string& key) {
    return json_parser::get_raw(json, key);
}
} // namespace

bool OrchestratorAPI::authenticate(const std::string& auth_header,
                                     uint32_t& node_id, uint8_t& node_type) {
    // Формат: "Bearer <node_key>"
    if (auth_header.size() < 8 || auth_header.substr(0, 7) != "Bearer ") return false;
    std::string node_key = auth_header.substr(7);
    // Убрать пробелы
    while (!node_key.empty() && node_key.back() == ' ') node_key.pop_back();

    return db_.getNodeByKey(node_key.c_str(), node_id, node_type);
}

std::string OrchestratorAPI::jsonError(uint32_t code, const std::string& msg) {
    char buf[512];
    snprintf(buf, sizeof(buf), "{\"ok\":false,\"error_code\":%u,\"error\":\"%s\"}", code, msg.c_str());
    return buf;
}

std::string OrchestratorAPI::jsonOk(const std::string& data) {
    return "{\"ok\":true" + (data.empty() ? "" : "," + data) + "}";
}

std::string OrchestratorAPI::handleRequest(const std::string& method,
                                             const std::string& path,
                                             const std::string& body,
                                             const std::string& auth_header,
                                             int& status_code,
                                             std::string& content_type) {
    content_type = "application/json; charset=utf-8";

    // ── Маршрутизация ──
    // Аутентификация для всех путей кроме dashboard и register
    uint32_t node_id = 0;
    uint8_t node_type = 0;
    bool is_public = (path == "/" || path.find("/dashboard") == 0 ||
                      path == "/api/v1/node/register" ||
                      path == "/api/v1/gpu/status");

    if (!is_public) {
        if (!authenticate(auth_header, node_id, node_type)) {
            status_code = 401;
            return jsonError(orch::ERR_UNAUTHORIZED, "Invalid or missing Bearer token");
        }
    }

    // POST /api/v1/node/register (публичный — не требует аутентификации)
    if (method == "POST" && path == "/api/v1/node/register") {
        status_code = 200;
        return handleNodeRegister(body, status_code);
    }
    // POST /api/v1/task/claim
    if (method == "POST" && path == "/api/v1/task/claim") {
        status_code = 200;
        return handleTaskClaim(body, node_id, node_type, status_code);
    }
    // POST /api/v1/task/result
    if (method == "POST" && path == "/api/v1/task/result") {
        status_code = 200;
        return handleTaskResult(body, node_id, status_code);
    }
    // POST /api/v1/task/heartbeat
    if (method == "POST" && path == "/api/v1/task/heartbeat") {
        status_code = 200;
        return handleHeartbeat(body, node_id, status_code);
    }
    // GET /api/v1/task/status/:id
    if (method == "GET" && path.find("/api/v1/task/status/") == 0) {
        status_code = 200;
        return handleTaskStatus(path, status_code);
    }
    // POST /api/v1/task/create_evolution
    if (method == "POST" && path == "/api/v1/task/create_evolution") {
        status_code = 200;
        return handleCreateEvolution(body, status_code);
    }
    // POST /api/v1/task/create_screening
    if (method == "POST" && path == "/api/v1/task/create_screening") {
        status_code = 200;
        return handleCreateScreening(body, status_code);
    }
    // POST /api/v1/task/create_ontogenesis
    if (method == "POST" && path == "/api/v1/task/create_ontogenesis") {
        status_code = 200;
        return handleCreateOntogenesis(body, status_code);
    }
    // POST /api/v1/task/create_connectome
    if (method == "POST" && path == "/api/v1/task/create_connectome") {
        status_code = 200;
        return handleCreateConnectome(body, status_code);
    }
    // POST /api/v1/task/create_experiment
    if (method == "POST" && path == "/api/v1/task/create_experiment") {
        status_code = 200;
        return handleCreateExperiment(body, status_code);
    }
    // GET /api/v1/gpu/status
    if (method == "GET" && path == "/api/v1/gpu/status") {
        status_code = 200;
        return handleGpuStatus(status_code);
    }
    // GET /api/v1/leaderboard
    if (method == "GET" && path.find("/api/v1/leaderboard") == 0) {
        status_code = 200;
        return handleLeaderboard(path, status_code);
    }
    // GET /api/v1/volunteer/:id/stats
    if (method == "GET" && path.find("/api/v1/volunteer/") == 0) {
        status_code = 200;
        return handleVolunteerStats(path, status_code);
    }
    // GET / (dashboard)
    if (method == "GET" && (path == "/" || path == "/dashboard")) {
        content_type = "text/html; charset=utf-8";
        status_code = 200;
        return handleDashboard(status_code);
    }

    status_code = 404;
    return jsonError(orch::ERR_INVALID_REQUEST, "Not found");
}

std::string OrchestratorAPI::handleNodeRegister(const std::string& body, int& status) {
    std::string node_key = jsonGetString(body, "node_key");
    // Валидация: node_key — 64 hex символа
    if (node_key.empty() || node_key.size() != 64) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "node_key must be 64 hex characters");
    }
    for (char c : node_key) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            status = 400;
            return jsonError(orch::ERR_INVALID_REQUEST, "node_key must be hex characters only");
        }
    }
    std::string hostname = jsonGetString(body, "hostname");
    if (hostname.empty()) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "hostname is required");
    }
    int node_type = jsonGetInt(body, "node_type", orch::NODE_TYPE_USER);
    if (node_type != 0 && node_type != 1) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "node_type must be 0 (server) or 1 (user)");
    }
    int gpu_count = jsonGetInt(body, "gpu_count", -1);
    if (gpu_count < 0 || gpu_count > 256) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "gpu_count out of range [0,256]");
    }

    orch::NodeInfo info;
    memset(&info, 0, sizeof(info));
    strncpy(info.node_key, node_key.c_str(), 64);
    info.node_key[64] = '\0';
    info.node_type = (uint8_t)node_type;
    strncpy(info.hostname, hostname.c_str(), 127);
    info.hostname[127] = '\0';
    info.gpu_count = (uint32_t)gpu_count;

    uint32_t id = 0;
    if (!db_.registerNode(info, id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Database error");
    }

    // Сохраняем возможности узла (Stage 2: memory check)
    uint64_t ram_bytes = (uint64_t)jsonGetInt(body, "ram_bytes", 0);
    uint64_t gpu_mem_bytes = (uint64_t)jsonGetInt(body, "gpu_mem_bytes", 0);
    uint32_t cpu_cores = (uint32_t)jsonGetInt(body, "cpu_cores", 1);
    if (ram_bytes > 0 || gpu_mem_bytes > 0) {
        db_.updateNodeCapabilities(id, ram_bytes, gpu_mem_bytes, cpu_cores);
    }

    // Per-GPU устройства: извлекаем массив gpu_devices, затем парсим каждый объект
    std::string gpu_array = jsonGetRaw(body, "gpu_devices");
    size_t gpos = 0;
    while ((gpos = gpu_array.find("\"name\":\"", gpos)) != std::string::npos) {
        size_t s = gpu_array.rfind('{', gpos);
        if (s == std::string::npos) { gpos++; continue; }
        size_t e = s;
        for (int d = 0; e < gpu_array.size(); e++) {
            if (gpu_array[e] == '{') d++; else if (gpu_array[e] == '}') d--;
            if (d == 0) break;
        }
        if (e >= gpu_array.size()) { gpos++; continue; }
        std::string obj = gpu_array.substr(s, e - s + 1);
        std::string nm = jsonGetString(obj, "name");
        if (!nm.empty())
            db_.upsertGpuDevice(id,
                (uint32_t)jsonGetInt(obj, "device_index", 0), nm,
                (uint32_t)jsonGetInt(obj, "vendor_id", 0),
                jsonGetString(obj, "backend_type"),
                (uint64_t)strtoull(jsonGetString(obj, "global_mem_bytes").c_str(), nullptr, 10),
                (uint32_t)jsonGetInt(obj, "max_compute_units", 0));
        gpos = e + 1;
    }

    // Сессионный ключ
    std::string sk = OrchestratorCrypto::generateNonce();
    session_keys_[id] = sk;

    // Регистрация волонтёра (Stage 6)
    std::string volunteer_name = jsonGetString(body, "volunteer_name");
    if (!volunteer_name.empty()) {
        db_.registerVolunteer(id, volunteer_name);
    }

    char buf[512];
    snprintf(buf, sizeof(buf), "\"node_id\":%u,\"ram_bytes\":%lu,\"gpu_mem_bytes\":%lu,\"cpu_cores\":%u,\"session_key\":\"%s\"",
             id, (unsigned long)ram_bytes, (unsigned long)gpu_mem_bytes, cpu_cores, sk.c_str());
    return jsonOk(buf);
}

std::string OrchestratorAPI::handleTaskClaim(const std::string& body, uint32_t node_id,
                                               uint8_t node_type, int& status) {
    uint32_t task_id = 0;
    std::string params_json, bion_url;
    uint32_t sub_job_id = 0, sub_job_index = 0, duration_ticks = 0;

    if (!queue_.dequeue(node_id, node_type, task_id, params_json, bion_url,
                        sub_job_id, sub_job_index, duration_ticks)) {
        status = 200;
        return jsonOk("\"task_id\":null,\"reason\":\"no tasks available\"");
    }

    db_.updateNodeStatus(node_id, orch::NODE_BUSY, task_id);

    // Оценка потребления RAM задачи
    uint64_t est_ram = 0, est_gpu = 0;
    auto est_pos = params_json.find("\"est_ram_bytes\"");
    if (est_pos != std::string::npos) {
        auto colon = params_json.find(":", est_pos);
        if (colon != std::string::npos) {
            est_ram = (uint64_t)atoll(params_json.c_str() + colon + 1);
        }
    }

    char buf[8192];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"task_type\":0,\"params\":%s,\"bion_url\":\"%s\","
        "\"sub_job_id\":%u,\"sub_job_index\":%u,\"duration_ticks\":%u,"
        "\"est_ram_bytes\":%lu",
        task_id, params_json.c_str(), bion_url.c_str(),
        sub_job_id, sub_job_index, duration_ticks, (unsigned long)est_ram);
    return jsonOk(buf);
}

std::string OrchestratorAPI::handleTaskResult(const std::string& body, uint32_t node_id,
                                                int& status) {
    uint32_t task_id = (uint32_t)jsonGetInt(body, "task_id", 0);
    if (task_id == 0) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "Missing or invalid task_id");
    }
    if (task_id > 10'000'000) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "task_id out of range");
    }

    uint8_t result_status = (uint8_t)jsonGetInt(body, "status", orch::TASK_DONE);
    if (result_status != orch::TASK_DONE && result_status != orch::TASK_FAILED) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "status must be 3 (done) or 4 (failed)");
    }
    std::string result_json = jsonGetString(body, "result_data");
    std::string bexp_url = jsonGetString(body, "bexp_url");
    std::string error_msg = jsonGetString(body, "error_msg");
    uint32_t sub_job_id = (uint32_t)jsonGetInt(body, "sub_job_id", 0);

    if (!queue_.complete(task_id, node_id, result_status, result_json, bexp_url,
                         error_msg, sub_job_id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Database error");
    }

    // Вернуть узел в online
    db_.updateNodeStatus(node_id, orch::NODE_ONLINE);

    return jsonOk("");
}

std::string OrchestratorAPI::handleHeartbeat(const std::string& body, uint32_t node_id,
                                               int& status) {
    float cpu_load = (float)jsonGetInt(body, "cpu_load", 0) / 100.0f;
    float gpu_load = (float)jsonGetInt(body, "gpu_load", 0) / 100.0f;
    uint64_t mem_used = (uint64_t)jsonGetInt(body, "mem_used_bytes", 0);

    db_.updateNodeHeartbeat(node_id, cpu_load, gpu_load, mem_used);

    // Проверить, есть ли новые задачи для этого узла
    uint32_t pending = 0;
    db_.getPendingTaskCount(pending);

    char buf[128];
    snprintf(buf, sizeof(buf), "\"pending_tasks\":%u", pending);
    return jsonOk(buf);
}

std::string OrchestratorAPI::handleTaskStatus(const std::string& path, int& status) {
    // Извлечь id из /api/v1/task/status/123
    auto pos = path.rfind('/');
    if (pos == std::string::npos) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "Missing task_id");
    }
    uint32_t task_id = (uint32_t)std::stoul(path.substr(pos + 1));

    orch::TaskStatus info;
    if (!db_.getTaskInfo(task_id, info)) {
        status = 404;
        return jsonError(orch::ERR_TASK_NOT_FOUND, "Task not found");
    }

    // Собираем информацию о валидации sub_jobs
    uint32_t validated = 0, divergent = 0;
    uint32_t total_sj = 0, done_sj = 0, failed_sj = 0;
    db_.getSubJobCounts(task_id, total_sj, done_sj, failed_sj);

    char buf[1024];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"status\":%u,\"total\":%u,\"done\":%u,\"failed\":%u"
        ",\"sub_jobs\":%u,\"sub_jobs_done\":%u,\"sub_jobs_failed\":%u"
        ",\"created_at\":%llu,\"completed_at\":%llu",
        info.task_id, info.status, info.total_subtasks,
        info.completed_subtasks, info.failed_subtasks,
        total_sj, done_sj, failed_sj,
        (unsigned long long)info.created_at, (unsigned long long)info.completed_at);
    return jsonOk(buf);
}

std::string OrchestratorAPI::handleDashboard(int& status) {
    auto esc = [](const std::string& s) -> std::string {
        std::string r;
        for (char c : s) { if (c=='<') r+="&lt;"; else if (c=='>') r+="&gt;"; else if (c=='&') r+="&amp;"; else r+=c; }
        return r;
    };
    const char* nodeStatus[] = {"offline","online","busy"};
    const char* nodeColor[]  = {"#888","#0f0","#ffa500"};
    const char* taskStatus[] = {"pending","claimed","running","done","failed","p.valid","valid","divergent"};
    const char* taskColor[]  = {"#888","#ffa500","#00d4ff","#0f0","#f00","#ff0","#0f0","#f0f"};
    const char* taskType[]   = {"sweep","ensemble","embryo","evolution","screening","ontogenesis","connectome"};

    std::vector<DBNodeRow> nodes;
    db_.getAllNodes(nodes);
    std::vector<DBTaskRow> tasks;
    db_.getRecentTasks(tasks, 20);

    std::stringstream html;
    html << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"UTF-8\">"
         << "<title>MindCopy Orchestrator</title>"
         << "<style>"
         << "body{font-family:system-ui,monospace;max-width:1100px;margin:20px auto;padding:0 20px;background:#1a1a2e;color:#e0e0e0}"
         << "h1{color:#00d4ff;font-size:24px}h2{color:#7ec8e3;margin:0 0 10px 0;font-size:18px}"
         << ".card{background:#16213e;border-radius:8px;padding:15px;margin:10px 0}"
         << ".badge{display:inline-block;padding:2px 8px;border-radius:4px;font-size:11px;font-weight:bold;margin:1px}"
         << "table{width:100%;border-collapse:collapse;font-size:13px}"
         << "th,td{padding:6px 8px;text-align:left;border-bottom:1px solid #222}"
         << "th{color:#7ec8e3;position:sticky;top:0;background:#16213e}"
         << "tr:hover{background:#1e2d4a}"
         << ".empty{color:#666;font-style:italic;padding:10px}"
         << ".grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}"
         << "@media(max-width:800px){.grid{grid-template-columns:1fr}}"
         << ".rank{font-size:18px;font-weight:bold;color:#00d4ff}"
         << ".pts{color:#ffa500;font-weight:bold}"
         << "#status-bar{display:flex;gap:20px;flex-wrap:wrap}"
         << "#status-bar span{font-weight:bold;color:#00d4ff}"
         << "</style></head><body>"
         << "<h1>MindCopy Orchestrator</h1>"

         << "<div class=\"card\" id=\"status-bar\">"
         << "<div>Queue: <span id=\"q-pending\">" << queue_.pendingCount() << "</span></div>"
         << "<div>Nodes: <span id=\"q-nodes\">" << nodes.size() << "</span></div>"
         << "<div>Tasks: <span id=\"q-tasks\">" << tasks.size() << "</span></div>"
         << "<div>Volunteers: <span id=\"q-vols\">-</span></div>"
         << "<div>Total ticks: <span id=\"q-ticks\">-</span></div>"
         << "<div>API v" << orch::API_VERSION << "</div>"
         << "</div>"

         << "<div class=\"grid\">"

         // Leaderboard
         << "<div class=\"card\">"
         << "<h2>Volunteer Leaderboard</h2>"
         << "<div id=\"leaderboard\"><div class=\"empty\">Loading...</div></div>"
         << "</div>"

         // Volunteer stats
         << "<div class=\"card\">"
         << "<h2>Volunteer Stats</h2>"
         << "<div id=\"vol-stats\"><div class=\"empty\">Click a volunteer name to see stats</div></div>"
         << "</div>"

         << "</div>"

         // Nodes
         << "<div class=\"card\">"
         << "<h2>Compute Nodes</h2>";
    if (nodes.empty()) {
        html << "<div class=\"empty\">No nodes registered</div>";
    } else {
        html << "<table><tr><th>ID</th><th>Key</th><th>Type</th><th>Hostname</th><th>Status</th><th>Last Seen</th></tr>";
        for (auto& n : nodes) {
            html << "<tr>"
                 << "<td>" << n.id << "</td>"
                 << "<td><code>" << n.key.substr(0,16) << "...</code></td>"
                 << "<td>" << (n.type == 0 ? "server" : "user") << "</td>"
                 << "<td>" << esc(n.hostname) << "</td>"
                 << "<td><span class=\"badge\" style=\"background:" << nodeColor[n.status] << ";color:#000\">"
                 << nodeStatus[n.status] << "</span></td>"
                 << "<td>" << n.last_seen << "</td>"
                 << "</tr>";
        }
        html << "</table>";
    }
    html << "</div>"

         // Tasks
         << "<div class=\"card\">"
         << "<h2>Recent Tasks</h2>";
    if (tasks.empty()) {
        html << "<div class=\"empty\">No tasks</div>";
    } else {
        html << "<table><tr><th>ID</th><th>Type</th><th>Status</th><th>Priority</th><th>Created</th></tr>";
        for (auto& t : tasks) {
            int ts = (t.status < 8) ? t.status : 0;
            int tt = (t.type < 7) ? t.type : 0;
            html << "<tr>"
                 << "<td>" << t.id << "</td>"
                 << "<td>" << taskType[tt] << "</td>"
                 << "<td><span class=\"badge\" style=\"background:" << taskColor[ts] << ";color:#000\">"
                 << taskStatus[ts] << "</span></td>"
                 << "<td>" << t.priority << "</td>"
                 << "<td>" << t.created << "</td>"
                 << "</tr>";
        }
        html << "</table>";
    }
    html << "</div>"

         << "<details class=\"card\"><summary>API Reference</summary>"
         << "<table>"
         << "<tr><td>POST</td><td>/api/v1/node/register</td><td>Register node</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/claim</td><td>Claim task</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/result</td><td>Submit result</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/heartbeat</td><td>Heartbeat</td></tr>"
         << "<tr><td>GET</td><td>/api/v1/task/status/:id</td><td>Task status</td></tr>"
         << "<tr><td>GET</td><td>/api/v1/leaderboard</td><td>Leaderboard (public)</td></tr>"
         << "<tr><td>GET</td><td>/api/v1/volunteer/:id/stats</td><td>Volunteer stats (public)</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/create_sweep</td><td>Create parameter sweep</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/create_evolution</td><td>Create evolution run</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/create_screening</td><td>Create screening run</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/create_ontogenesis</td><td>Create ontogenesis run</td></tr>"
         << "<tr><td>POST</td><td>/api/v1/task/create_connectome</td><td>Create connectome run</td></tr>"
         << "</table></details>"

         // JavaScript: leaderboard auto-refresh
         << "<script>"
         << "const API='';"
         << "const badgeColors={"
         << "'First Contribution':'#4CAF50','10 Tasks':'#2196F3','100K Ticks':'#FF9800',"
         << "'1M Ticks':'#E91E63','Validated':'#00BCD4','Ontogeny Pioneer':'#9C27B0',"
         << "'Evolution Master':'#FF5722','7-Day Streak':'#FFD700'"
         << "};"
         << "async function loadLeaderboard(){"
         << "try{"
         << "const r=await fetch(API+'/api/v1/leaderboard?limit=50');"
         << "const data=await r.json();"
         << "if(!Array.isArray(data)||data.length===0){"
         << "document.getElementById('leaderboard').innerHTML='<div class=empty>No volunteers yet</div>';"
         << "return;}"
         << "let h='<table><tr><th>#</th><th>Volunteer</th><th>Points</th><th>Tasks</th><th>Ticks</th><th>Badges</th></tr>';"
         << "data.forEach(v=>{"
         << "v.badges=v.badges||[];"
         << "let bhtml=v.badges.map(b=>`<span class=badge style=background:${badgeColors[b]||'#666'};color:#000>${b}</span>`).join('');"
         << "h+=`<tr><td class=rank>${v.rank}</td><td><a href=javascript:showVol(${v.node_id||0}) style=color:#7ec8e3>${escJS(v.name)}</a></td><td class=pts>${v.points.toLocaleString()}</td>"
         << "<td>${v.tasks}</td><td>${(v.ticks||0).toLocaleString()}</td>"
         << "<td>${bhtml||'-'}</td></tr>`;"
         << "});"
         << "h+='</table>';"
         << "document.getElementById('leaderboard').innerHTML=h;"
         << "}catch(e){console.error(e);}"
         << "}"
         << "async function showVol(nodeId){"
         << "try{"
         << "const r=await fetch(API+'/api/v1/volunteer/'+nodeId+'/stats');"
         << "const v=await r.json();"
         << "if(v.error){document.getElementById('vol-stats').innerHTML='<div class=empty>'+v.error+'</div>';return;}"
         << "let b=(v.badges||[]).map(b=>`<span class=badge style=background:${badgeColors[b]||'#666'};color:#000>${b}</span>`).join('');"
         << "document.getElementById('vol-stats').innerHTML="
         << "`<table><tr><td>Name:</td><td><b>${v.name}</b></td></tr>"
         << "<tr><td>Points:</td><td class=pts>${v.total_points.toLocaleString()}</td></tr>"
         << "<tr><td>Tasks:</td><td>${v.total_tasks}</td></tr>"
         << "<tr><td>Ticks:</td><td>${(v.total_ticks||0).toLocaleString()}</td></tr>"
         << "<tr><td>Badges:</td><td>${b||'none'}</td></tr></table>`;"
         << "}catch(e){console.error(e);}"
         << "}"
         << "function escJS(s){const d=document.createElement('div');d.textContent=s;return d.innerHTML;}"
         << "loadLeaderboard();"
         << "setInterval(loadLeaderboard,30000);"
         << "</script>"

         << "</body></html>";
    return html.str();
}

// ── Stage 4: Evolution ──

std::string OrchestratorAPI::handleCreateEvolution(const std::string& body, int& status) {
    // Парсим конфигурацию эволюции
    orch::EvolutionConfig cfg;
    cfg.population_size = (uint32_t)jsonGetInt(body, "population_size", 100);
    cfg.generations = (uint32_t)jsonGetInt(body, "generations", 50);
    cfg.mutation_rate = (float)jsonGetFloat(body, "mutation_rate", 0.05f);
    cfg.crossover_rate = (float)jsonGetFloat(body, "crossover_rate", 0.7f);
    cfg.tournament_size = (uint32_t)jsonGetInt(body, "tournament_size", 3);
    cfg.elite_fraction = (float)jsonGetFloat(body, "elite_fraction", 0.1f);

    if (cfg.population_size == 0 || cfg.population_size > 10000) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "population_size must be 1..10000");
    }
    if (cfg.generations == 0 || cfg.generations > 1000) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "generations must be 1..1000");
    }

    // Читаем имена генов, min, max из JSON
    std::string gene_names_raw = jsonGetRaw(body, "gene_names");
    std::string gene_mins_raw = jsonGetRaw(body, "gene_mins");
    std::string gene_maxs_raw = jsonGetRaw(body, "gene_maxs");

    std::vector<std::string> gene_names;
    std::vector<float> gene_mins, gene_maxs;
    // Простая парсинг JSON-массивов (без полноценного парсера)
    auto parseFloatArray = [](const std::string& s, std::vector<float>& out) {
        const char* p = s.c_str();
        while (*p) {
            while (*p && *p != '[' && (*p < '0' || *p > '9') && *p != '-' && *p != '.') p++;
            if (!*p || *p == ']') break;
            char* end;
            out.push_back(strtof(p, &end));
            p = end;
        }
    };
    auto parseStringArray = [](const std::string& s, std::vector<std::string>& out) {
        const char* p = s.c_str();
        while (*p) {
            while (*p && *p != '"') p++;
            if (!*p) break;
            p++;
            const char* start = p;
            while (*p && *p != '"') p++;
            if (*p == '"') { out.push_back(std::string(start, p - start)); p++; }
        }
    };
    parseStringArray(gene_names_raw, gene_names);
    parseFloatArray(gene_mins_raw, gene_mins);
    parseFloatArray(gene_maxs_raw, gene_maxs);

    if (gene_names.empty()) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "gene_names array required");
    }

    cfg.genome_length = (uint32_t)gene_names.size();
    std::string bion_url = jsonGetString(body, "bion_url");
    uint32_t duration_ticks = (uint32_t)jsonGetInt(body, "duration_ticks", 10000);

    // Создаём родительскую задачу
    orch::TaskParams tp;
    tp.task_type = orch::JOB_EVOLUTION;
    tp.priority = (uint32_t)jsonGetInt(body, "priority", 5);
    tp.redundancy = 1;
    tp.timeout_s = 86400; // 24h на поколение

    // Сохраняем конфигурацию в params_json
    char params_buf[8192];
    snprintf(params_buf, sizeof(params_buf),
        "{\"type\":\"evolution\",\"population\":%u,\"generations\":%u,"
        "\"genome_length\":%zu,\"mutation_rate\":%.4f,\"crossover_rate\":%.4f,"
        "\"bion_url\":\"%s\",\"duration_ticks\":%u}",
        cfg.population_size, cfg.generations, gene_names.size(),
        cfg.mutation_rate, cfg.crossover_rate, bion_url.c_str(), duration_ticks);

    uint32_t task_id = 0;
    if (!db_.createTask(tp, params_buf, bion_url, 0, task_id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Failed to create evolution task");
    }

    // Создаём sub_jobs для первого поколения (случайная популяция)
    auto rng = std::mt19937((uint32_t)time(nullptr));
    uint32_t sj_count = 0;
    for (uint32_t i = 0; i < cfg.population_size; i++) {
        std::stringstream gjson;
        gjson << "{";
        for (uint32_t j = 0; j < gene_names.size(); j++) {
            if (j > 0) gjson << ",";
            float lo = j < gene_mins.size() ? gene_mins[j] : 0.0f;
            float hi = j < gene_maxs.size() ? gene_maxs[j] : 1.0f;
            std::uniform_real_distribution<float> dist(lo, hi);
            gjson << "\"" << gene_names[j] << "\":" << dist(rng);
        }
        gjson << "}";
        uint32_t sj_id = 0;
        if (db_.createSubJob(task_id, i, gjson.str(), sj_id)) sj_count++;
    }

    char buf[512];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"type\":\"evolution\",\"population_size\":%u,"
        "\"generations\":%u,\"sub_jobs_created\":%u",
        task_id, cfg.population_size, cfg.generations, sj_count);
    return jsonOk(buf);
}

// ── Stage 4: Virtual Screening ──

std::string OrchestratorAPI::handleCreateScreening(const std::string& body, int& status) {
    std::string bion_url = jsonGetString(body, "bion_url");
    uint32_t duration_ticks = (uint32_t)jsonGetInt(body, "duration_ticks", 10000);
    std::string compounds_raw = jsonGetRaw(body, "compounds");

    if (compounds_raw.empty()) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "compounds array required");
    }

    // Простой парсинг массива соединений: [{target, action, ic50, emax}, ...]
    std::vector<std::string> compound_jsons;
    const char* cp = compounds_raw.c_str();
    while (*cp) {
        while (*cp && *cp != '{') cp++;
        if (!*cp) break;
        const char* start = cp;
        int depth = 1;
        cp++;
        while (*cp && depth > 0) {
            if (*cp == '{') depth++;
            if (*cp == '}') depth--;
            cp++;
        }
        compound_jsons.push_back(std::string(start, cp - start));
    }

    if (compound_jsons.empty()) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "No compounds found in array");
    }

    // Создаём родительскую задачу
    orch::TaskParams tp;
    tp.task_type = orch::JOB_SCREENING;
    tp.priority = (uint32_t)jsonGetInt(body, "priority", 5);
    tp.redundancy = 1;
    tp.timeout_s = 86400;

    char params_buf[4096];
    snprintf(params_buf, sizeof(params_buf),
        "{\"type\":\"screening\",\"compound_count\":%zu,\"bion_url\":\"%s\",\"duration_ticks\":%u}",
        compound_jsons.size(), bion_url.c_str(), duration_ticks);

    uint32_t task_id = 0;
    if (!db_.createTask(tp, params_buf, bion_url, 0, task_id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Failed to create screening task");
    }

    // Создаём sub_jobs для каждого соединения
    for (size_t i = 0; i < compound_jsons.size(); i++) {
        uint32_t sj_id = 0;
        db_.createSubJob(task_id, (uint32_t)i, compound_jsons[i], sj_id);
    }

    char buf[512];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"type\":\"screening\",\"compounds\":%zu,\"sub_jobs_created\":%zu",
        task_id, compound_jsons.size(), compound_jsons.size());
    return jsonOk(buf);
}

// ── Stage 5: Ontogenesis ──

std::string OrchestratorAPI::handleCreateOntogenesis(const std::string& body, int& status) {
    uint32_t stage_ticks[4] = {
        (uint32_t)jsonGetInt(body, "stage_0_ticks", 100000),
        (uint32_t)jsonGetInt(body, "stage_1_ticks", 500000),
        (uint32_t)jsonGetInt(body, "stage_2_ticks", 500000),
        (uint32_t)jsonGetInt(body, "stage_3_ticks", 1000000)
    };
    uint32_t total_ticks = stage_ticks[0] + stage_ticks[1] + stage_ticks[2] + stage_ticks[3];
    uint32_t ckpt_interval = (uint32_t)jsonGetInt(body, "checkpoint_interval", 50000);
    std::string bion_url = jsonGetString(body, "bion_url");

    orch::TaskParams tp;
    tp.task_type = orch::JOB_ONTOGENESIS;
    tp.priority = (uint32_t)jsonGetInt(body, "priority", 5);
    tp.redundancy = 1;
    tp.timeout_s = 86400;

    char params_buf[2048];
    snprintf(params_buf, sizeof(params_buf),
        "{\"type\":\"ontogenesis\",\"stages\":[%u,%u,%u,%u],\"total_ticks\":%u,"
        "\"checkpoint_interval\":%u}",
        stage_ticks[0], stage_ticks[1], stage_ticks[2], stage_ticks[3],
        total_ticks, ckpt_interval);

    uint32_t task_id = 0;
    if (!db_.createTask(tp, params_buf, bion_url, 0, task_id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Failed to create task");
    }

    for (int s = 0; s < 4; s++) {
        char sj_params[512];
        snprintf(sj_params, sizeof(sj_params),
            "{\"stage\":%d,\"ticks\":%u,\"checkpoint_interval\":%u}",
            s, stage_ticks[s], ckpt_interval);
        uint32_t sj_id = 0;
        db_.createSubJob(task_id, (uint32_t)s, sj_params, sj_id);
    }

    char buf[512];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"type\":\"ontogenesis\",\"total_ticks\":%u,\"stages\":4",
        task_id, total_ticks);
    return jsonOk(buf);
}

// ── Stage 5: Connectome ──

std::string OrchestratorAPI::handleCreateConnectome(const std::string& body, int& status) {
    uint32_t cell_types = (uint32_t)jsonGetInt(body, "cell_types", 85);
    uint32_t sample_count = (uint32_t)jsonGetInt(body, "sample_count", 100);
    std::string bion_url = jsonGetString(body, "bion_url");

    if (cell_types == 0 || cell_types > 500) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "cell_types must be 1..500");
    }

    orch::TaskParams tp;
    tp.task_type = orch::JOB_CONNECTOME;
    tp.priority = (uint32_t)jsonGetInt(body, "priority", 5);
    tp.redundancy = 1;
    tp.timeout_s = 86400;

    char params_buf[1024];
    snprintf(params_buf, sizeof(params_buf),
        "{\"type\":\"connectome\",\"cell_types\":%u,\"sample_count\":%u}",
        cell_types, sample_count);

    uint32_t task_id = 0;
    if (!db_.createTask(tp, params_buf, bion_url, 0, task_id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Failed to create task");
    }

    // Latin Hypercube Sampling (LHS) для коннектома:
    // Делим каждое измерение [0,1] на sample_count равных страт,
    // в каждой страте берём одну случайную точку.
    // Для cell_types измерений генерируем независимые LHS.
    auto rng = std::mt19937((uint32_t)time(nullptr));
    for (uint32_t s = 0; s < sample_count; s++) {
        std::stringstream mat;
        mat << "{\"sample\":" << s << ",\"method\":\"LHS\",\"connections\":[";

        for (uint32_t i = 0; i < cell_types; i++) {
            if (i > 0) mat << ",";
            // LHS: страта i имеет границы [i/N, (i+1)/N)
            // Случайная точка внутри страты
            float stratum_lo = (float)s / (float)sample_count;
            float stratum_hi = (float)(s + 1) / (float)sample_count;
            std::uniform_real_distribution<float> dist(stratum_lo, stratum_hi);
            mat << dist(rng);
        }
        mat << "]}";
        uint32_t sj_id = 0;
        db_.createSubJob(task_id, s, mat.str(), sj_id);
    }

    char buf[512];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"type\":\"connectome\",\"cell_types\":%u,\"samples\":%u",
        task_id, cell_types, sample_count);
    return jsonOk(buf);
}

// ── Stage 6: Leaderboard & Volunteers ──

std::string OrchestratorAPI::handleLeaderboard(const std::string& path, int& status) {
    int limit = 100;
    auto qpos = path.find("?limit=");
    if (qpos != std::string::npos) limit = atoi(path.c_str() + qpos + 7);
    if (limit < 1) limit = 1;
    if (limit > 1000) limit = 1000;

    std::string json;
    db_.getLeaderboard(limit, json);
    return json;
}

std::string OrchestratorAPI::handleVolunteerStats(const std::string& path, int& status) {
    // Извлекаем node_id из /api/v1/volunteer/:id/stats
    auto last_slash = path.rfind('/');
    auto prev_slash = path.rfind('/', last_slash - 1);
    std::string id_str = path.substr(prev_slash + 1, last_slash - prev_slash - 1);
    uint32_t node_id = (uint32_t)atoi(id_str.c_str());

    std::string json;
    if (!db_.getVolunteerStats(node_id, json)) {
        status = 404;
        return jsonError(orch::ERR_NODE_NOT_FOUND, "Volunteer not found");
    }
    return json;
}

// ── Experiment (.bexp) ──

std::string OrchestratorAPI::handleCreateExperiment(const std::string& body, int& status) {
    std::string bexp_url = jsonGetString(body, "bexp_url");
    std::string bion_url = jsonGetString(body, "bion_url");
    uint32_t duration_ticks = (uint32_t)jsonGetInt(body, "duration_ticks", 10000);

    if (bexp_url.empty() && bion_url.empty()) {
        status = 400;
        return jsonError(orch::ERR_INVALID_REQUEST, "bexp_url or bion_url required");
    }

    // Парсим detection-конфигурацию (опционально — если .bexp загружен)
    std::string probe_config = jsonGetString(body, "probe_config");
    float expected_min = (float)jsonGetFloat(body, "expected_min", 0.0f);
    float expected_max = (float)jsonGetFloat(body, "expected_max", 0.0f);
    std::string metric_name = jsonGetString(body, "metric_name");
    std::string exp_name = jsonGetString(body, "name");

    // Создаём задачу
    orch::TaskParams tp;
    tp.task_type = orch::JOB_EXPERIMENT;
    tp.priority = (uint32_t)jsonGetInt(body, "priority", 5);
    tp.redundancy = (uint8_t)jsonGetInt(body, "redundancy", 1);
    tp.timeout_s = (uint32_t)jsonGetInt(body, "timeout_s", 86400);

    char params_buf[4096];
    snprintf(params_buf, sizeof(params_buf),
        "{\"type\":\"experiment\",\"name\":\"%s\",\"bexp_url\":\"%s\","
        "\"bion_url\":\"%s\",\"duration_ticks\":%u,"
        "\"probe_config\":%s,\"expected_min\":%.4f,\"expected_max\":%.4f,"
        "\"metric_name\":\"%s\"}",
        exp_name.c_str(), bexp_url.c_str(), bion_url.c_str(), duration_ticks,
        probe_config.empty() ? "{}" : probe_config.c_str(),
        expected_min, expected_max, metric_name.c_str());

    uint32_t task_id = 0;
    if (!db_.createTask(tp, params_buf, bion_url.empty() ? bexp_url : bion_url, 0, task_id)) {
        status = 500;
        return jsonError(orch::ERR_INTERNAL, "Failed to create experiment task");
    }

    // Создаём sub_job для верификации
    uint32_t sj_id = 0;
    db_.createSubJob(task_id, 0, params_buf, sj_id);

    char buf[512];
    snprintf(buf, sizeof(buf),
        "\"task_id\":%u,\"type\":\"experiment\",\"name\":\"%s\",\"sub_job_id\":%u",
        task_id, exp_name.c_str(), sj_id);
    return jsonOk(buf);
}

std::string OrchestratorAPI::handleGpuStatus(int& status) {
    (void)status;
    std::vector<DBNodeRow> nodes;
    db_.getAllNodes(nodes);
    std::string json = "{\"gpus\":[";
    bool first = true;
    for (auto& node : nodes) {
        if (node.status != 1) continue;
        std::vector<DBGpuDeviceRow> devices;
        db_.getNodeGpuDevices(node.id, devices);
        for (auto& d : devices) {
            if (!first) json += ","; first = false;
            char buf[512];
            snprintf(buf, sizeof(buf),
                "{\"id\":%u,\"node_id\":%u,\"node\":\"%s\",\"name\":\"%s\",\"backend\":\"%s\","
                "\"vram_mb\":%lu,\"compute_units\":%u,\"status\":\"%s\",\"error_count\":%d,\"task_id\":%u}",
                d.id, node.id, node.hostname.c_str(), d.device_name.c_str(), d.backend_type.c_str(),
                (unsigned long)(d.global_mem_bytes/1048576ULL), d.max_compute_units,
                (d.status==0?"idle":d.status==1?"busy":d.status==2?"error":"offline"),
                d.error_count, d.current_task_id);
            json += buf;
        }
    }
    json += "]}";
    return json;
}
