// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_screening.h"
#include "common/orch_log.h"
#include "common/json_parser.h"
#include <algorithm>
#include <sstream>
#include <cmath>

ScreeningEngine::ScreeningEngine(IDatabase& db, uint32_t task_id)
    : db_(db), task_id_(task_id) {}

bool ScreeningEngine::loadLibrary(const std::string& compounds_json) {
    compounds_.clear();
    const char* p = compounds_json.c_str();
    while (*p) {
        while (*p && *p != '{') p++;
        if (!*p) break;

        const char* start = p;
        int depth = 1; p++;
        while (*p && depth > 0) {
            if (*p == '{') depth++;
            if (*p == '}') depth--;
            p++;
        }
        std::string entry(start, p - start);

        CompoundEntry c;
        c.name   = json_parser::get_string(entry, "name");
        c.target = json_parser::get_string(entry, "target");
        c.action = json_parser::get_string(entry, "action");
        c.ic50   = json_parser::get_float(entry, "ic50", 1.0f);
        c.emax   = json_parser::get_float(entry, "emax", 1.0f);

        if (!c.name.empty() && !c.target.empty()) {
            compounds_.push_back(c);
        }
    }
    OLOG_INFO("[Screening] Loaded %zu compounds from library", compounds_.size());
    return !compounds_.empty();
}

uint32_t ScreeningEngine::dispatch(const std::string& bion_url, uint32_t duration_ticks,
    std::function<bool(const std::string&, uint32_t&)> createSubJob) {
    uint32_t count = 0;
    for (size_t i = 0; i < compounds_.size(); i++) {
        std::stringstream js;
        js << "{"
           << "\"compound\":\"" << compounds_[i].name << "\","
           << "\"target\":\"" << compounds_[i].target << "\","
           << "\"action\":\"" << compounds_[i].action << "\","
           << "\"ic50\":" << compounds_[i].ic50 << ","
           << "\"emax\":" << compounds_[i].emax << ","
           << "\"bion_url\":\"" << bion_url << "\","
           << "\"duration_ticks\":" << duration_ticks
           << "}";
        uint32_t sj_id = 0;
        if (createSubJob(js.str(), sj_id)) {
            compounds_[i].sub_job_id = sj_id;
            count++;
        }
    }
    OLOG_INFO("[Screening] Dispatched %u/%zu compound sub-jobs", count, compounds_.size());
    return count;
}

void ScreeningEngine::submitResult(uint32_t compound_index, float efficacy,
                                    const std::string& result_json) {
    if (compound_index >= compounds_.size()) return;
    compounds_[compound_index].efficacy_score = efficacy;
    compounds_[compound_index].result_json = result_json;
}

std::vector<CompoundEntry> ScreeningEngine::rankedResults() const {
    auto ranked = compounds_;
    std::sort(ranked.begin(), ranked.end(),
              [](const CompoundEntry& a, const CompoundEntry& b) {
                  return a.efficacy_score > b.efficacy_score;
              });
    return ranked;
}

float ScreeningEngine::computeEfficacy(const std::string& result_json) const {
    // Многофакторный биологический efficacy score:
    // 1. Стабильность мембраны (0.4): |V_m - V_rest| / 65 — нормированное отклонение от покоя
    // 2. Spike rate (0.3): нормализованная частота спайков (0=нет спайков→хорошо для стабильности)
    // 3. Synchrony index (0.3): мера синхронности сети (0=асинхронно, 1=полностью синхронно)
    float mean_vm = json_parser::get_float(result_json, "mean_vm", -65.0f);
    float spike_count = json_parser::get_float(result_json, "spike_count", 0.0f);
    float synchrony = json_parser::get_float(result_json, "synchrony", 0.5f);

    // Стабильность: 0 = далеко от покоя, 1 = идеальный покой
    float vm_dev = std::fabs(mean_vm - (-65.0f));
    float stability_score = 1.0f / (1.0f + vm_dev);

    // Частота спайков: нормируем — 0 спайков = 1.0, много спайков → 0
    float spike_score = 1.0f / (1.0f + spike_count * 0.1f);

    // Synchrony: для противосудорожных — низкая синхронность лучше.
    // Для нейропротекторов — зависит от контекста. По умолчанию: выше синхронность = хуже (эпилепсия)
    float synchrony_score = 1.0f - synchrony;

    // Взвешенная сумма
    return 0.4f * stability_score + 0.3f * spike_score + 0.3f * synchrony_score;
}
