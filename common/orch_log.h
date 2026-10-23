// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
// orch_log.h — логирование оркестратора с ротацией по размеру и количеству файлов

#pragma once
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <cstring>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#define ORCH_LOG_DEFAULT_MAX_SIZE   (10 * 1024 * 1024)   // 10 MB
#define ORCH_LOG_DEFAULT_MAX_FILES  5

struct OrchLogCtx {
    FILE*   file = nullptr;
    char    path[640] = {};
    int64_t max_size = ORCH_LOG_DEFAULT_MAX_SIZE;
    int     max_files = ORCH_LOG_DEFAULT_MAX_FILES;
    int64_t current_size = 0;
    bool    use_stdout = true;
};

static OrchLogCtx g_olog;

// Создать директории для лога рекурсивно
inline void orch_log_ensure_dir(const char* log_path) {
    char dir[640];
    strncpy(dir, log_path, sizeof(dir) - 1);
    dir[sizeof(dir) - 1] = '\0';
    char* slash = strrchr(dir, '/');
    if (!slash) return;
    *slash = '\0';
    char tmp[640];
    snprintf(tmp, sizeof(tmp), "%s", dir);
    for (char* p = tmp + 1; *p; p++) {
        if (*p == '/') { *p = '\0'; mkdir(tmp, 0755); *p = '/'; }
    }
    mkdir(tmp, 0755);
}

// Ротация: log → log.1 → log.2 → ... → log.N
inline void orch_log_rotate() {
    char old[700];
    snprintf(old, sizeof(old), "%s.%d", g_olog.path, g_olog.max_files - 1);
    unlink(old);
    for (int i = g_olog.max_files - 2; i >= 0; i--) {
        char src[700], dst[700];
        if (i == 0) snprintf(src, sizeof(src), "%s", g_olog.path);
        else        snprintf(src, sizeof(src), "%s.%d", g_olog.path, i);
        snprintf(dst, sizeof(dst), "%s.%d", g_olog.path, i + 1);
        rename(src, dst);
    }
}

inline void orch_log_reopen() {
    if (g_olog.file) { fclose(g_olog.file); g_olog.file = nullptr; }
    g_olog.file = fopen(g_olog.path, "a");
    g_olog.current_size = 0;
    if (!g_olog.file) g_olog.use_stdout = true;
}

// Инициализация
inline void orch_log_init(const char* path, int64_t max_size, int max_files) {
    g_olog.max_size  = (max_size < 1048576) ? 1048576 : max_size;
    g_olog.max_files = (max_files < 2) ? 2 : (max_files > 20 ? 20 : max_files);

    if (path && path[0]) {
        strncpy(g_olog.path, path, sizeof(g_olog.path) - 1);
        g_olog.path[sizeof(g_olog.path) - 1] = '\0';
        orch_log_ensure_dir(path);
        g_olog.use_stdout = false;
    } else {
        g_olog.path[0] = '\0';
        g_olog.use_stdout = true;
    }

    if (!g_olog.use_stdout) {
        orch_log_reopen();
        if (!g_olog.file) g_olog.use_stdout = true;
    }
}

// Запись в лог
inline void orch_log_write(const char* level, const char* fmt, ...) {
    char msg[4096];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    if (n < 0) return;

    // Формат: unixtime [важность] [сообщение]
    time_t now = time(nullptr);
    char line[4608];
    int total = snprintf(line, sizeof(line), "[%lld] [%s] %s\n", (long long)now, level, msg);

    if (!g_olog.use_stdout && g_olog.file) {
        if (g_olog.current_size + total > g_olog.max_size) {
            fflush(g_olog.file);
            orch_log_rotate();
            orch_log_reopen();
        }
        if (g_olog.file) {
            fputs(line, g_olog.file);
            fflush(g_olog.file);
            g_olog.current_size += total;
        }
    }

    // Всегда дублируем в stdout/stderr
    if (level[0] == 'E' || level[0] == 'W')
        fputs(line, stderr);
    else
        fputs(line, stdout);
}

// Макросы
#define OLOG_INFO(fmt, ...)  orch_log_write("INFO",  fmt, ##__VA_ARGS__)
#define OLOG_WARN(fmt, ...)  orch_log_write("WARN",  fmt, ##__VA_ARGS__)
#define OLOG_ERROR(fmt, ...) orch_log_write("ERROR", fmt, ##__VA_ARGS__)

// Закрытие
inline void orch_log_close() {
    if (g_olog.file) { fflush(g_olog.file); fclose(g_olog.file); g_olog.file = nullptr; }
}

// Для тестов: получить состояние и сбросить
inline const OrchLogCtx& orch_log_ctx() { return g_olog; }
inline void orch_log_reset() {
    if (g_olog.file) { fclose(g_olog.file); g_olog.file = nullptr; }
    g_olog.path[0] = '\0';
    g_olog.current_size = 0;
    g_olog.max_size = ORCH_LOG_DEFAULT_MAX_SIZE;
    g_olog.max_files = ORCH_LOG_DEFAULT_MAX_FILES;
    g_olog.use_stdout = true;
}
// Тестовый init без клампинга min 1MB
inline void orch_log_init_test(const char* path, int64_t max_size, int max_files) {
    g_olog.max_size  = max_size;
    g_olog.max_files = (max_files < 2) ? 2 : (max_files > 20 ? 20 : max_files);
    if (path && path[0]) {
        strncpy(g_olog.path, path, sizeof(g_olog.path) - 1);
        g_olog.path[sizeof(g_olog.path) - 1] = '\0';
        orch_log_ensure_dir(path);
        g_olog.use_stdout = false;
    } else {
        g_olog.path[0] = '\0';
        g_olog.use_stdout = true;
    }
    if (!g_olog.use_stdout) {
        orch_log_reopen();
        if (!g_olog.file) g_olog.use_stdout = true;
    }
}
