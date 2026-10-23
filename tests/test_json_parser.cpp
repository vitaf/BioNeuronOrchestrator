// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_json_parser.cpp — тесты унифицированного JSON-парсера и валидации
#include <catch2/catch_test_macros.hpp>
#include "../common/json_parser.h"

using namespace json_parser;

// ── get_string ──────────────────────────────────────────────────────────────

TEST_CASE("get_string — quoted value", "[json][string]") {
    const char* json = "{\"name\":\"hello\",\"count\":5}";
    REQUIRE(get_string(json, "name") == "hello");
}

TEST_CASE("get_string — empty key returns empty", "[json][string]") {
    const char* json = "{\"name\":\"hello\"}";
    REQUIRE(get_string(json, "missing").empty());
}

TEST_CASE("get_string — empty string value", "[json][string]") {
    const char* json = "{\"name\":\"\"}";
    REQUIRE(get_string(json, "name").empty());
}

TEST_CASE("get_raw — nested JSON object", "[json][raw]") {
    const char* json = "{\"outer\":{\"inner\":42}}";
    REQUIRE(get_raw(json, "outer") == "{\"inner\":42}");
}

// ── get_int ─────────────────────────────────────────────────────────────────

TEST_CASE("get_int — positive", "[json][int]") {
    const char* json = "{\"count\":5}";
    REQUIRE(get_int(json, "count") == 5);
}

TEST_CASE("get_int — negative", "[json][int]") {
    const char* json = "{\"val\":-10}";
    REQUIRE(get_int(json, "val") == -10);
}

TEST_CASE("get_int — zero", "[json][int]") {
    const char* json = "{\"val\":0}";
    REQUIRE(get_int(json, "val") == 0);
}

TEST_CASE("get_int — missing returns default", "[json][int]") {
    const char* json = "{\"other\":5}";
    REQUIRE(get_int(json, "count", 42) == 42);
}

TEST_CASE("get_int — null returns default", "[json][int]") {
    const char* json = "{\"count\":null}";
    REQUIRE(get_int(json, "count", 99) == 99);
}

TEST_CASE("get_int — large value", "[json][int]") {
    const char* json = "{\"val\":999999}";
    REQUIRE(get_int(json, "val") == 999999);
}

// ── get_float ───────────────────────────────────────────────────────────────

TEST_CASE("get_float — basic", "[json][float]") {
    const char* json = "{\"rate\":0.5}";
    REQUIRE(get_float(json, "rate") == 0.5f);
}

TEST_CASE("get_float — integer as float", "[json][float]") {
    const char* json = "{\"rate\":1}";
    REQUIRE(get_float(json, "rate") == 1.0f);
}

TEST_CASE("get_float — missing default", "[json][float]") {
    const char* json = "{}";
    REQUIRE(get_float(json, "rate", 0.1f) == 0.1f);
}

// ── get_bool ────────────────────────────────────────────────────────────────

TEST_CASE("get_bool — true", "[json][bool]") {
    const char* json = "{\"enabled\":true}";
    REQUIRE(get_bool(json, "enabled") == true);
}

TEST_CASE("get_bool — false", "[json][bool]") {
    const char* json = "{\"enabled\":false}";
    REQUIRE(get_bool(json, "enabled") == false);
}

TEST_CASE("get_bool — numeric 1", "[json][bool]") {
    const char* json = "{\"enabled\":1}";
    REQUIRE(get_bool(json, "enabled") == true);
}

TEST_CASE("get_bool — numeric 0", "[json][bool]") {
    const char* json = "{\"enabled\":0}";
    REQUIRE(get_bool(json, "enabled") == false);
}

TEST_CASE("get_bool — missing default", "[json][bool]") {
    const char* json = "{}";
    REQUIRE(get_bool(json, "enabled", true) == true);
}

// ── get_raw ─────────────────────────────────────────────────────────────────

TEST_CASE("get_raw — JSON array", "[json][raw]") {
    const char* json = "{\"ids\":[0,1,2]}";
    REQUIRE(get_raw(json, "ids") == "[0,1,2]");
}

TEST_CASE("get_raw — nested array", "[json][raw]") {
    const char* json = "{\"matrix\":[[1,2],[3,4]]}";
    REQUIRE(get_raw(json, "matrix") == "[[1,2],[3,4]]");
}

TEST_CASE("get_raw — object", "[json][raw]") {
    const char* json = "{\"cfg\":{\"a\":1}}";
    REQUIRE(get_raw(json, "cfg") == "{\"a\":1}");
}

TEST_CASE("get_raw — number", "[json][raw]") {
    const char* json = "{\"val\":42}";
    REQUIRE(get_raw(json, "val") == "42");
}

// ── has_key ─────────────────────────────────────────────────────────────────

TEST_CASE("has_key — exists", "[json][has_key]") {
    const char* json = "{\"key1\":1,\"key2\":2}";
    REQUIRE(has_key(json, "key1") == true);
    REQUIRE(has_key(json, "key2") == true);
}

TEST_CASE("has_key — missing", "[json][has_key]") {
    const char* json = "{\"key1\":1}";
    REQUIRE(has_key(json, "key3") == false);
}

// ── validate_string ─────────────────────────────────────────────────────────

TEST_CASE("validate_string — valid", "[json][validate]") {
    const char* json = "{\"name\":\"hello\"}";
    std::string out, err;
    REQUIRE(validate_string(json, "name", out, err) == true);
    REQUIRE(out == "hello");
    REQUIRE(err.empty());
}

TEST_CASE("validate_string — empty fails", "[json][validate]") {
    const char* json = "{\"name\":\"\"}";
    std::string out, err;
    REQUIRE(validate_string(json, "name", out, err) == false);
    REQUIRE_FALSE(err.empty());
}

TEST_CASE("validate_string — missing fails", "[json][validate]") {
    const char* json = "{}";
    std::string out, err;
    REQUIRE(validate_string(json, "name", out, err) == false);
}

TEST_CASE("validate_string — too short", "[json][validate]") {
    const char* json = "{\"key\":\"ab\"}";
    std::string out, err;
    REQUIRE(validate_string(json, "key", out, err, 4) == false); // min 4
    REQUIRE_FALSE(err.empty());
}

TEST_CASE("validate_string — too long", "[json][validate]") {
    const char* json = "{\"key\":\"12345678901\"}";
    std::string out, err;
    REQUIRE(validate_string(json, "key", out, err, 0, 5) == false); // max 5
    REQUIRE_FALSE(err.empty());
}

// ── validate_hex_string ─────────────────────────────────────────────────────

TEST_CASE("validate_hex — valid 64-char", "[json][validate]") {
    std::string h64(64, 'a');
    std::string json = "{\"key\":\"" + h64 + "\"}";
    std::string out, err;
    REQUIRE(validate_hex_string(json, "key", out, err) == true);
    REQUIRE(out == h64);
}

TEST_CASE("validate_hex — wrong length", "[json][validate]") {
    const char* json = "{\"key\":\"abc\"}";
    std::string out, err;
    REQUIRE(validate_hex_string(json, "key", out, err) == false);
    REQUIRE_FALSE(err.empty());
}

TEST_CASE("validate_hex — invalid chars", "[json][validate]") {
    std::string bad(64, 'g');
    std::string json = "{\"key\":\"" + bad + "\"}";
    std::string out, err;
    REQUIRE(validate_hex_string(json, "key", out, err) == false);
}

// ── validate_int ────────────────────────────────────────────────────────────

TEST_CASE("validate_int — valid", "[json][validate]") {
    const char* json = "{\"port\":8080}";
    int out; std::string err;
    REQUIRE(validate_int(json, "port", out, err, 1, 65535) == true);
    REQUIRE(out == 8080);
}

TEST_CASE("validate_int — below min", "[json][validate]") {
    const char* json = "{\"port\":0}";
    int out; std::string err;
    REQUIRE(validate_int(json, "port", out, err, 1, 65535) == false);
}

TEST_CASE("validate_int — above max", "[json][validate]") {
    const char* json = "{\"port\":99999}";
    int out; std::string err;
    REQUIRE(validate_int(json, "port", out, err, 1, 65535) == false);
}

TEST_CASE("validate_int — not a number", "[json][validate]") {
    const char* json = "{\"port\":\"abc\"}";
    int out; std::string err;
    REQUIRE(validate_int(json, "port", out, err, 1, 65535) == false);
}

TEST_CASE("validate_int — optional missing ok", "[json][validate]") {
    const char* json = "{}";
    int out; std::string err;
    REQUIRE(validate_int(json, "port", out, err, 1, 65535, false) == true);
}

TEST_CASE("validate_int — null with required false", "[json][validate]") {
    const char* json = "{\"port\":null}";
    int out; std::string err;
    REQUIRE(validate_int(json, "port", out, err, 1, 65535, false) == true);
}

// ── validate_float ──────────────────────────────────────────────────────────

TEST_CASE("validate_float — valid", "[json][validate]") {
    const char* json = "{\"load\":0.75}";
    float out; std::string err;
    REQUIRE(validate_float(json, "load", out, err, 0.0f, 1.0f) == true);
    REQUIRE(out == 0.75f);
}

TEST_CASE("validate_float — out of range", "[json][validate]") {
    const char* json = "{\"load\":1.5}";
    float out; std::string err;
    REQUIRE(validate_float(json, "load", out, err, 0.0f, 1.0f) == false);
}

// ── validate_port ───────────────────────────────────────────────────────────

TEST_CASE("validate_port — valid", "[json][validate]") {
    const char* json = "{\"port\":6789}";
    int out; std::string err;
    REQUIRE(validate_port(json, "port", out, err) == true);
    REQUIRE(out == 6789);
}

TEST_CASE("validate_port — port 0 invalid", "[json][validate]") {
    const char* json = "{\"port\":0}";
    int out; std::string err;
    REQUIRE(validate_port(json, "port", out, err) == false);
}

TEST_CASE("validate_port — port 70000 invalid", "[json][validate]") {
    const char* json = "{\"port\":70000}";
    int out; std::string err;
    REQUIRE(validate_port(json, "port", out, err) == false);
}

// ── validate_url ────────────────────────────────────────────────────────────

TEST_CASE("validate_url — valid http", "[json][validate]") {
    const char* json = "{\"url\":\"http://example.com\"}";
    std::string out, err;
    REQUIRE(validate_url(json, "url", out, err) == true);
    REQUIRE(out == "http://example.com");
}

TEST_CASE("validate_url — missing ://", "[json][validate]") {
    const char* json = "{\"url\":\"not-a-url\"}";
    std::string out, err;
    REQUIRE(validate_url(json, "url", out, err) == false);
}

TEST_CASE("validate_url — optional empty ok", "[json][validate]") {
    const char* json = "{}";
    std::string out, err;
    REQUIRE(validate_url(json, "url", out, err, false) == true);
}

// ── Real-world config scenarios ────────────────────────────────────────────

TEST_CASE("real — orchestrator config", "[json][integration]") {
    const char* json = R"({
        "bind_host": "127.0.0.1",
        "bind_port": 8090,
        "web_root": "/opt/mindcopy/share/orchestrator-web",
        "db_host": "127.0.0.1",
        "db_port": 3306,
        "db_name": "mindcopy_orchestrator",
        "db_user": "mindcopy_orch",
        "db_password": "test",
        "data_dir": "/var/lib/biocore/orchestrator",
        "max_queue_size": 10000,
        "default_timeout": 3600,
        "max_retries": 3,
        "result_ttl_days": 30,
        "heartbeat_timeout": 90
    })";

    int port; std::string err;
    REQUIRE(validate_port(json, "bind_port", port, err));
    REQUIRE(port == 8090);

    int timeout;
    REQUIRE(validate_int(json, "default_timeout", timeout, err, 10, 86400));
    REQUIRE(timeout == 3600);
}

TEST_CASE("real — agent config", "[json][integration]") {
    const char* json = R"({
        "orchestrator_url": "http://127.0.0.1:8090",
        "node_key_path": "/etc/biocore/node_key",
        "core_daemon_path": "/opt/mindcopy/bin/biocore-daemon",
        "core_config_path": "/etc/biocore/biocore.conf",
        "bion_cache_dir": "/var/cache/biocore/tasks",
        "results_dir": "/var/lib/biocore/results",
        "poll_interval": 10,
        "heartbeat_period": 30,
        "max_cpu_load": 0.9,
        "max_gpu_temp": 85
    })";

    std::string out, err;
    REQUIRE(validate_url(json, "orchestrator_url", out, err));

    int poll;
    REQUIRE(validate_int(json, "poll_interval", poll, err, 1, 3600));
    REQUIRE(poll == 10);

    float load;
    REQUIRE(validate_float(json, "max_cpu_load", load, err, 0.0f, 1.0f));
    REQUIRE(load == 0.9f);
}

TEST_CASE("real — daemon config", "[json][integration]") {
    const char* json = R"({
        "listen": {
            "unix_socket": "/tmp/biocore.sock",
            "tcp_host": "127.0.0.1",
            "tcp_port": 6789
        },
        "simulation": {
            "default_dt": 0.1,
            "default_mode": 0,
            "consolidation_interval": 10000,
            "plugins_path": "plugins/builtin/",
            "gpu_enabled": false,
            "max_sessions": 16
        },
        "logging": {
            "log_file": "/var/log/biocore.log",
            "log_level": "info",
            "log_max_size_mb": 10,
            "log_max_files": 5
        }
    })";

    // daemon парсит секции по имени — проверим что ключи находятся
    REQUIRE(has_key(json, "listen"));
    REQUIRE(has_key(json, "simulation"));
    REQUIRE(has_key(json, "logging"));

    // get_raw для секции возвращает объект целиком
    std::string sec_listen = get_raw(json, "listen");
    REQUIRE(sec_listen.find("unix_socket") != std::string::npos);
}

TEST_CASE("real — API node register body", "[json][integration]") {
    std::string h64(64, 'f');
    std::string json = R"({"node_key":")" + h64 + R"(","node_type":1,"hostname":"test-node","gpu_count":2})";

    std::string key, err;
    REQUIRE(validate_hex_string(json, "node_key", key, err));
    REQUIRE(key == h64);

    std::string host;
    REQUIRE(validate_string(json, "hostname", host, err));
    REQUIRE(host == "test-node");

    int ntype;
    REQUIRE(validate_int(json, "node_type", ntype, err, 0, 1));
    REQUIRE(ntype == 1);
}

TEST_CASE("real — invalid node_key rejected", "[json][integration]") {
    const char* json = "{\"node_key\":\"short\",\"node_type\":1,\"hostname\":\"test\",\"gpu_count\":2}";
    std::string key, err;
    REQUIRE(validate_hex_string(json, "node_key", key, err) == false);
}

TEST_CASE("real — invalid node_type rejected", "[json][integration]") {
    std::string h64(64, 'a');
    std::string json = "{\"node_key\":\"" + h64 + "\",\"node_type\":5,\"hostname\":\"test\",\"gpu_count\":2}";
    int ntype; std::string err;
    REQUIRE(validate_int(json, "node_type", ntype, err, 0, 1) == false);
}

TEST_CASE("real — invalid gpu_count rejected", "[json][integration]") {
    std::string h64(64, 'b');
    std::string json = "{\"node_key\":\"" + h64 + "\",\"node_type\":1,\"hostname\":\"test\",\"gpu_count\":-1}";
    int gpu; std::string err;
    REQUIRE(validate_int(json, "gpu_count", gpu, err, 0, 256) == false);
}

// ── Edge cases ──────────────────────────────────────────────────────────────

TEST_CASE("edge — whitespace around values", "[json][edge]") {
    const char* json = "{\"key\" :  42  }";
    REQUIRE(get_int(json, "key") == 42);
}

TEST_CASE("edge — multiple keys, order independence", "[json][edge]") {
    const char* json = "{\"b\":2,\"a\":1,\"c\":3}";
    REQUIRE(get_int(json, "a") == 1);
    REQUIRE(get_int(json, "c") == 3);
}

TEST_CASE("edge — key as substring of another key", "[json][edge]") {
    const char* json = "{\"port\":80,\"port_alt\":443}";
    REQUIRE(get_int(json, "port") == 80);
    REQUIRE(get_int(json, "port_alt") == 443);
}

TEST_CASE("edge — string with colons and brackets", "[json][edge]") {
    const char* json = "{\"url\":\"http://host:8080/path?q=1\"}";
    REQUIRE(get_string(json, "url") == "http://host:8080/path?q=1");
}

TEST_CASE("edge — JSON with newlines", "[json][edge]") {
    const char* json = "{\n  \"key\":\n  \"value\"\n}";
    REQUIRE(get_string(json, "key") == "value");
}

TEST_CASE("edge — empty JSON", "[json][edge]") {
    const char* json = "{}";
    REQUIRE(get_string(json, "any").empty());
    REQUIRE(get_int(json, "any", -1) == -1);
}

TEST_CASE("edge — escaped quotes in string", "[json][edge]") {
    const char* json = "{\"msg\":\"hello \\\"world\\\"\"}";
    std::string result = get_string(json, "msg");
    // Простой парсер не обрабатывает экранирование — это документированное ограничение
    REQUIRE_FALSE(result.empty());
}

// ── Logging tests ───────────────────────────────────────────────────────────

#include "../common/orch_log.h"
#include <fstream>
#include <cstdio>

TEST_CASE("log — init creates file", "[log]") {
    orch_log_reset();
    const char* tmp_log = "/tmp/test_orch_init.log";
    unlink(tmp_log);

    orch_log_init(tmp_log, 1024*1024, 2);
    REQUIRE(g_olog.use_stdout == false);
    REQUIRE(g_olog.file != nullptr);
    REQUIRE(g_olog.current_size == 0);

    // Файл должен существовать
    std::ifstream test(tmp_log);
    REQUIRE(test.good());

    orch_log_reset();
    unlink(tmp_log);
}

TEST_CASE("log — write to file", "[log]") {
    orch_log_reset();
    const char* tmp_log = "/tmp/test_orch_write.log";
    unlink(tmp_log);

    orch_log_init(tmp_log, 1024*1024, 3);
    orch_log_write("TEST", "hello %s", "world");
    orch_log_close();

    std::ifstream f(tmp_log);
    std::string line;
    std::getline(f, line);
    REQUIRE(line.find("[TEST]") != std::string::npos);
    REQUIRE(line.find("hello world") != std::string::npos);

    orch_log_reset();
    unlink(tmp_log);
}

TEST_CASE("log — rotation on size", "[log]") {
    orch_log_reset();
    const char* tmp_log = "/tmp/test_orch_rotate.log";
    unlink(tmp_log);
    unlink((std::string(tmp_log) + ".1").c_str());

    // Маленький размер для теста — 150 байт (без production-клампинга 1MB)
    orch_log_init_test(tmp_log, 150, 3);

    // Записать много строк чтобы точно превысить лимит
    for (int i = 0; i < 20; i++) {
        orch_log_write("TEST", "line %d padding text to fill space", i);
    }

    orch_log_close();

    // Основной файл должен существовать
    std::ifstream f0(tmp_log);
    REQUIRE(f0.good());

    // .1 должен существовать (была ротация)
    std::ifstream f1(std::string(tmp_log) + ".1");
    REQUIRE(f1.good());

    orch_log_reset();
    unlink(tmp_log);
    unlink((std::string(tmp_log) + ".1").c_str());
    unlink((std::string(tmp_log) + ".2").c_str());
}

TEST_CASE("log — max files limit", "[log]") {
    orch_log_reset();
    const char* tmp_log = "/tmp/test_orch_maxfiles.log";
    for (int i = 0; i < 5; i++) {
        std::string p = tmp_log + (i == 0 ? "" : "." + std::to_string(i));
        unlink(p.c_str());
    }

    // 3 файла, 100 байт каждый — записать много раз
    orch_log_init_test(tmp_log, 100, 3);
    for (int i = 0; i < 30; i++) {
        orch_log_write("TEST", "padding text to exceed size quickly %d", i);
    }
    orch_log_close();

    // .3 не должен существовать (max_files=3, индексы 0,1,2)
    std::ifstream f3(std::string(tmp_log) + ".3");
    REQUIRE_FALSE(f3.good());

    orch_log_reset();
    for (int i = 0; i < 5; i++) {
        std::string p = tmp_log + (i == 0 ? "" : "." + std::to_string(i));
        unlink(p.c_str());
    }
}

TEST_CASE("log — empty path uses stdout only", "[log]") {
    orch_log_reset();
    orch_log_init("", 1024*1024, 5);
    REQUIRE(g_olog.use_stdout == true);
    REQUIRE(g_olog.file == nullptr);
    orch_log_reset();
}

TEST_CASE("log — default values", "[log]") {
    orch_log_reset();
    REQUIRE(g_olog.max_size == ORCH_LOG_DEFAULT_MAX_SIZE);
    REQUIRE(g_olog.max_files == ORCH_LOG_DEFAULT_MAX_FILES);
    REQUIRE(g_olog.use_stdout == true);
}

TEST_CASE("log — size clamped to min 1MB", "[log]") {
    orch_log_reset();
    orch_log_init("/tmp/test_clamp.log", 100, 5);  // слишком маленький
    REQUIRE(g_olog.max_size >= 1048576);
    orch_log_reset();
    unlink("/tmp/test_clamp.log");
}

TEST_CASE("log — files clamped to min 2 max 20", "[log]") {
    orch_log_reset();
    orch_log_init("/tmp/test_files_clamp.log", 10*1024*1024, 1);  // слишком мало
    REQUIRE(g_olog.max_files == 2);
    orch_log_reset();
    orch_log_init("/tmp/test_files_clamp.log", 10*1024*1024, 30);  // слишком много
    REQUIRE(g_olog.max_files == 20);
    orch_log_reset();
    unlink("/tmp/test_files_clamp.log");
}

TEST_CASE("log — OLOG macros produce expected level", "[log]") {
    orch_log_reset();
    const char* tmp_log = "/tmp/test_orch_macros.log";
    unlink(tmp_log);

    orch_log_init(tmp_log, 1024*1024, 2);
    OLOG_INFO("info message");
    OLOG_WARN("warning message");
    OLOG_ERROR("error message");
    orch_log_close();

    std::ifstream f(tmp_log);
    std::string content((std::istreambuf_iterator<char>(f)),
                         std::istreambuf_iterator<char>());
    REQUIRE(content.find("[INFO]") != std::string::npos);
    REQUIRE(content.find("[WARN]") != std::string::npos);
    REQUIRE(content.find("[ERROR]") != std::string::npos);

    orch_log_reset();
    unlink(tmp_log);
}

TEST_CASE("log — timestamps in output", "[log]") {
    orch_log_reset();
    const char* tmp_log = "/tmp/test_orch_ts.log";
    unlink(tmp_log);

    orch_log_init(tmp_log, 1024*1024, 2);
    orch_log_write("TEST", "timestamped");
    orch_log_close();

    std::ifstream f(tmp_log);
    std::string line;
    std::getline(f, line);
    // Проверить наличие unixtime в формате [%lld] [LEVEL] message
    bool has_ts = false;
    if (line.size() >= 12 && line[0] == '[') {
        // Ищем цифры после '[' до '] ['
        const char* p = line.c_str() + 1;
        while (*p >= '0' && *p <= '9') p++;
        if (*p == ']' && *(p+1) == ' ' && *(p+2) == '[') has_ts = true;
    }
    REQUIRE(has_ts);

    orch_log_reset();
    unlink(tmp_log);
}
