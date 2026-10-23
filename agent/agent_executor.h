// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// agent_executor.h — запуск и мониторинг Core daemon для выполнения задачи
#include <string>
#include <cstdint>

class AgentExecutor {
public:
    AgentExecutor(const std::string& daemon_path, const std::string& config_path);

    // Выполнить задачу: запустить демон, дождаться, собрать результат
    bool executeTask(uint32_t task_id, const std::string& bion_path,
                     const std::string& params_json,
                     uint32_t duration_ticks, uint32_t timeout_s,
                     std::string& result_json, std::string& bexp_path,
                     std::string& error_msg,
                     const std::string& resume_from = "",
                     uint32_t checkpoint_interval = 0,
                     int gpu_device_index = -1,
                     const std::string& backend_type = "");

    // Проверить, жив ли процесс демона
    bool isRunning() const;

    // Принудительно завершить
    void kill();

    // Системные метрики
    static float getCpuLoad();
    static float getGpuLoad();
    static uint64_t getMemUsed();

    // ── Тестирование (юнит-тесты buildDaemonArgs + collectMetrics) ──
    #ifdef AGENT_TEST_FRIEND
    friend struct AgentExecutorTest;
    #endif

private:
    std::string daemon_path_;
    std::string config_path_;
    int child_pid_ = -1;

    std::string buildDaemonArgs(uint32_t task_id, const std::string& bion_path,
                                 const std::string& params_json,
                                 uint32_t duration_ticks,
                                 int gpu_device_index = -1,
                                 const std::string& backend_type = "");

    std::string collectMetrics(const std::string& bexp_path);
};
