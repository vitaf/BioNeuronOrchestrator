// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_screening.h — движок виртуального скрининга библиотек соединений
#include "orchestrator_db_interface.h"
#include "common/orch_types.h"
#include <vector>
#include <string>
#include <functional>

struct CompoundEntry {
    std::string name;
    std::string target;   // e.g., "Kv7", "GABA-A", "NMDA"
    std::string action;   // "block", "open", "modulate"
    float       ic50;     // концентрация полу-эффекта (µM)
    float       emax;     // максимальный эффект (кратность проводимости)
    uint32_t    sub_job_id = 0;
    float       efficacy_score = 0.0f;  // после симуляции
    std::string result_json;
};

class ScreeningEngine {
public:
    ScreeningEngine(IDatabase& db, uint32_t task_id);

    // Загрузить библиотеку соединений из JSON
    // Формат: [{"name":"...","target":"...","action":"...","ic50":X,"emax":Y}, ...]
    bool loadLibrary(const std::string& compounds_json);

    // Создать sub_jobs для всех соединений
    uint32_t dispatch(const std::string& bion_url, uint32_t duration_ticks,
                      std::function<bool(const std::string& params_json, uint32_t& sub_job_id)> createSubJob);

    // Принять результат симуляции для соединения
    void submitResult(uint32_t compound_index, float efficacy, const std::string& result_json);

    // Получить ранжированный список (по убыванию efficacy)
    std::vector<CompoundEntry> rankedResults() const;

    // Количество соединений
    size_t compoundCount() const { return compounds_.size(); }

private:
    IDatabase& db_;
    uint32_t task_id_;
    std::vector<CompoundEntry> compounds_;

    // Вычислить efficacy score из метрик
    float computeEfficacy(const std::string& result_json) const;
};
