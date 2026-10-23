// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
// json_parser.h — унифицированный парсер JSON-конфигов (header-only)

#pragma once
#include <string>
#include <cstdlib>
#include <cstring>
#include <cctype>

namespace json_parser {

namespace detail {

// Найти позицию значения после ключа. Возвращает указатель на первый символ значения.
inline const char* find_value_pos(const char* json, const char* key) {
    std::string search = "\"";
    search += key;
    search += "\"";
    const char* p = strstr(json, search.c_str());
    if (!p) return nullptr;
    p = strchr(p + search.size(), ':');
    if (!p) return nullptr;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

} // namespace detail

// ── Парсинг без валидации ──────────────────────────────────────────────────

inline std::string get_string(const char* json, const char* key) {
    const char* p = detail::find_value_pos(json, key);
    if (!p) return "";
    if (*p == '"') {
        p++;
        const char* end = strchr(p, '"');
        if (!end) return "";
        return std::string(p, end - p);
    }
    // bare value (number, true, false, null)
    const char* end = p;
    while (*end && *end != ',' && *end != '}' && *end != ']' &&
           *end != '\n' && *end != '\r' && *end != ' ' && *end != '\t')
        end++;
    return std::string(p, end - p);
}

inline std::string get_string(const std::string& json, const std::string& key) {
    return get_string(json.c_str(), key.c_str());
}

inline int get_int(const char* json, const char* key, int default_val = 0) {
    std::string s = get_string(json, key);
    if (s.empty() || s == "null") return default_val;
    return std::atoi(s.c_str());
}

inline int get_int(const std::string& json, const std::string& key, int default_val = 0) {
    return get_int(json.c_str(), key.c_str(), default_val);
}

inline float get_float(const char* json, const char* key, float default_val = 0.0f) {
    std::string s = get_string(json, key);
    if (s.empty() || s == "null") return default_val;
    return std::atof(s.c_str());
}

inline float get_float(const std::string& json, const std::string& key, float default_val = 0.0f) {
    return get_float(json.c_str(), key.c_str(), default_val);
}

inline bool get_bool(const char* json, const char* key, bool default_val = false) {
    std::string s = get_string(json, key);
    if (s.empty()) return default_val;
    return s == "true" || s == "1";
}

inline bool get_bool(const std::string& json, const std::string& key, bool default_val = false) {
    return get_bool(json.c_str(), key.c_str(), default_val);
}

// "Сырое" значение: строка в кавычках, число, массив [...] или объект {...}
inline std::string get_raw(const char* json, const char* key) {
    const char* p = detail::find_value_pos(json, key);
    if (!p) return "";
    if (*p == '"') return get_string(json, key);
    if (*p == '[' || *p == '{') {
        char open = *p;
        char close = (open == '[') ? ']' : '}';
        const char* end = p + 1;
        int depth = 1;
        while (*end && depth > 0) {
            if (*end == open) depth++;
            else if (*end == close) depth--;
            end++;
        }
        return std::string(p, end - p);
    }
    // Число/true/false/null
    const char* end = p;
    while (*end && *end != ',' && *end != '}' && *end != ']' &&
           *end != '\n' && *end != '\r') end++;
    while (end > p && (end[-1] == ' ' || end[-1] == '\t')) end--;
    return std::string(p, end - p);
}

inline std::string get_raw(const std::string& json, const std::string& key) {
    return get_raw(json.c_str(), key.c_str());
}

// ── Валидация ──────────────────────────────────────────────────────────────

struct ValidationError {
    std::string field;
    std::string message;
};

// Проверить, что ключ существует в JSON
inline bool has_key(const char* json, const char* key) {
    return detail::find_value_pos(json, key) != nullptr;
}

inline bool has_key(const std::string& json, const std::string& key) {
    return has_key(json.c_str(), key.c_str());
}

// Проверить строковое поле: не пустое, опционально длина
inline bool validate_string(const char* json, const char* key,
                            std::string& out, std::string& error,
                            size_t min_len = 0, size_t max_len = 1024) {
    out = get_string(json, key);
    if (out.empty()) {
        error = std::string(key) + " is required and must not be empty";
        return false;
    }
    if (out.size() < min_len) {
        error = std::string(key) + " too short (min " +
                std::to_string(min_len) + ", got " + std::to_string(out.size()) + ")";
        return false;
    }
    if (out.size() > max_len) {
        error = std::string(key) + " too long (max " +
                std::to_string(max_len) + ", got " + std::to_string(out.size()) + ")";
        return false;
    }
    return true;
}

inline bool validate_string(const std::string& json, const std::string& key,
                            std::string& out, std::string& error,
                            size_t min_len = 0, size_t max_len = 1024) {
    return validate_string(json.c_str(), key.c_str(), out, error, min_len, max_len);
}

// Проверить hex-строку (64 символа для SHA-256)
inline bool validate_hex_string(const char* json, const char* key,
                                std::string& out, std::string& error,
                                size_t exact_len = 64) {
    out = get_string(json, key);
    if (out.empty()) {
        error = std::string(key) + " is required";
        return false;
    }
    if (out.size() != exact_len) {
        error = std::string(key) + " must be " + std::to_string(exact_len) +
                " hex chars (got " + std::to_string(out.size()) + ")";
        return false;
    }
    for (char c : out) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            error = std::string(key) + " must be hex characters only";
            return false;
        }
    }
    return true;
}

inline bool validate_hex_string(const std::string& json, const std::string& key,
                                std::string& out, std::string& error,
                                size_t exact_len = 64) {
    return validate_hex_string(json.c_str(), key.c_str(), out, error, exact_len);
}

// Проверить целочисленное поле с диапазоном
inline bool validate_int(const char* json, const char* key,
                         int& out, std::string& error,
                         int min_val = 0, int max_val = 0x7FFFFFFF,
                         bool required = true) {
    std::string s = get_string(json, key);
    if (s.empty() || s == "null") {
        if (!required) return true; // ok, опциональное
        error = std::string(key) + " is required";
        return false;
    }
    // Проверить что все символы — цифры (с опциональным минусом)
    const char* cs = s.c_str();
    if (*cs == '-') cs++;
    while (*cs) {
        if (!isdigit((unsigned char)*cs)) {
            error = std::string(key) + " must be an integer, got '" + s + "'";
            return false;
        }
        cs++;
    }
    out = std::atoi(s.c_str());
    if (out < min_val || out > max_val) {
        error = std::string(key) + " out of range [" +
                std::to_string(min_val) + ", " + std::to_string(max_val) +
                "], got " + std::to_string(out);
        return false;
    }
    return true;
}

inline bool validate_int(const std::string& json, const std::string& key,
                         int& out, std::string& error,
                         int min_val = 0, int max_val = 0x7FFFFFFF,
                         bool required = true) {
    return validate_int(json.c_str(), key.c_str(), out, error, min_val, max_val, required);
}

// Проверить float с диапазоном
inline bool validate_float(const char* json, const char* key,
                           float& out, std::string& error,
                           float min_val = 0.0f, float max_val = 1e9f,
                           bool required = true) {
    std::string s = get_string(json, key);
    if (s.empty() || s == "null") {
        if (!required) return true;
        error = std::string(key) + " is required";
        return false;
    }
    out = std::atof(s.c_str());
    if (out < min_val || out > max_val) {
        error = std::string(key) + " out of range [" +
                std::to_string(min_val) + ", " + std::to_string(max_val) +
                "], got " + std::to_string(out);
        return false;
    }
    return true;
}

inline bool validate_float(const std::string& json, const std::string& key,
                           float& out, std::string& error,
                           float min_val = 0.0f, float max_val = 1e9f,
                           bool required = true) {
    return validate_float(json.c_str(), key.c_str(), out, error, min_val, max_val, required);
}

// Проверить bool
inline bool validate_bool(const char* json, const char* key,
                          bool& out, std::string& error) {
    std::string s = get_string(json, key);
    if (s.empty()) {
        error = std::string(key) + " is required (true/false)";
        return false;
    }
    if (s == "true" || s == "1") { out = true; return true; }
    if (s == "false" || s == "0") { out = false; return true; }
    error = std::string(key) + " must be true or false, got '" + s + "'";
    return false;
}

inline bool validate_bool(const std::string& json, const std::string& key,
                          bool& out, std::string& error) {
    return validate_bool(json.c_str(), key.c_str(), out, error);
}

// Проверить порт TCP (1-65535)
inline bool validate_port(const char* json, const char* key,
                          int& out, std::string& error,
                          bool required = true) {
    return validate_int(json, key, out, error, 1, 65535, required);
}

inline bool validate_port(const std::string& json, const std::string& key,
                          int& out, std::string& error,
                          bool required = true) {
    return validate_port(json.c_str(), key.c_str(), out, error, required);
}

// Проверить URL (базовая проверка)
inline bool validate_url(const char* json, const char* key,
                         std::string& out, std::string& error,
                         bool required = true) {
    out = get_string(json, key);
    if (out.empty()) {
        if (!required) return true;
        error = std::string(key) + " is required";
        return false;
    }
    if (out.find("://") == std::string::npos) {
        error = std::string(key) + " must be a valid URL (missing ://)";
        return false;
    }
    return true;
}

inline bool validate_url(const std::string& json, const std::string& key,
                         std::string& out, std::string& error,
                         bool required = true) {
    return validate_url(json.c_str(), key.c_str(), out, error, required);
}

// Проверить путь (не пустой)
inline bool validate_path(const char* json, const char* key,
                          std::string& out, std::string& error,
                          bool required = true) {
    out = get_string(json, key);
    if (out.empty()) {
        if (!required) return true;
        error = std::string(key) + " is required";
        return false;
    }
    return true;
}

inline bool validate_path(const std::string& json, const std::string& key,
                          std::string& out, std::string& error,
                          bool required = true) {
    return validate_path(json.c_str(), key.c_str(), out, error, required);
}

} // namespace json_parser
