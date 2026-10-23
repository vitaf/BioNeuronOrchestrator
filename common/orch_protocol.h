// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orch_protocol.h — протокол оркестратора: константы API, типы сообщений
#include <cstdint>

namespace orch {

// ── Версия API ──
constexpr uint32_t API_VERSION = 1;

// ── Статусы задачи ──
constexpr uint8_t TASK_PENDING  = 0;
constexpr uint8_t TASK_CLAIMED  = 1;
constexpr uint8_t TASK_RUNNING  = 2;
constexpr uint8_t TASK_DONE     = 3;
constexpr uint8_t TASK_FAILED   = 4;
constexpr uint8_t TASK_PARTIALLY_VALIDATED = 5;
constexpr uint8_t TASK_FULLY_VALIDATED     = 6;
constexpr uint8_t TASK_VALIDATED           = 6;  // синоним
constexpr uint8_t TASK_DIVERGENT           = 7;  // результаты не сошлись

// ── Статусы sub-job ──
constexpr uint8_t SUBJOB_PENDING = 0;
constexpr uint8_t SUBJOB_CLAIMED = 1;
constexpr uint8_t SUBJOB_DONE    = 2;
constexpr uint8_t SUBJOB_FAILED  = 3;

// ── Статусы узла ──
constexpr uint8_t NODE_OFFLINE  = 0;
constexpr uint8_t NODE_ONLINE   = 1;
constexpr uint8_t NODE_BUSY     = 2;

// ── Типы задач ──
constexpr uint8_t JOB_PARAMETER_SWEEP = 0;
constexpr uint8_t JOB_ENSEMBLE        = 1;
constexpr uint8_t JOB_EMBRYOGENESIS   = 2;
constexpr uint8_t JOB_EVOLUTION       = 3;  // генетический алгоритм
constexpr uint8_t JOB_SCREENING       = 4;  // виртуальный скрининг
constexpr uint8_t JOB_ONTOGENESIS      = 5;  // онтогенетическая траектория
constexpr uint8_t JOB_CONNECTOME       = 6;  // коннектом-исследование
constexpr uint8_t JOB_EXPERIMENT       = 7;  // .bexp эксперимент

// ── Допуск валидации метрик ──
constexpr float VALIDATION_TOLERANCE = 0.001f;   // 0.1%

// ── Типы узлов ──
constexpr uint8_t NODE_TYPE_SERVER = 0;
constexpr uint8_t NODE_TYPE_USER   = 1;

// ── Коды ошибок ──
constexpr uint32_t ERR_OK                  = 0;
constexpr uint32_t ERR_INVALID_REQUEST     = 1;
constexpr uint32_t ERR_UNAUTHORIZED        = 2;
constexpr uint32_t ERR_NODE_NOT_FOUND      = 3;
constexpr uint32_t ERR_TASK_NOT_FOUND      = 4;
constexpr uint32_t ERR_NO_TASKS_AVAILABLE  = 5;
constexpr uint32_t ERR_TASK_TIMEOUT        = 6;
constexpr uint32_t ERR_RESULT_TOO_LARGE    = 7;
constexpr uint32_t ERR_INSUFFICIENT_MEMORY   = 8;
constexpr uint32_t ERR_TASK_TOO_LARGE        = 9;
constexpr uint32_t ERR_INTERNAL            = 99;

// ── Таймауты (сек) ──
constexpr int HEARTBEAT_INTERVAL = 30;
constexpr int TASK_CLAIM_TIMEOUT = 3600;   // 1 час на выполнение по умолчанию
constexpr int NODE_STALE_TIMEOUT = 90;     // 3× heartbeat — узел считается offline

} // namespace orch
