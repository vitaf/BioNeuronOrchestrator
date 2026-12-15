# BioNeuronOrchestrator — Release Notes

## Изменения (2026-10-13 — 2026-12-15) — #99 отказ от CUDA env-var
- Убраны CUDA_VISIBLE_DEVICES/ONEAPI_DEVICE_SELECTOR (выбор устройств — через runtime, не env).



## v0.4.2 (2026-07-01) — GPU fixes + TLS + Agent Skills
- **GPU parsing fix**: `jsonGetRaw(body, "gpu_devices")` — изоляция от hostname/volunteer_name в теле запроса
- **GPU имена через lspci**: `lspci -s PCI_ADDR -mm` → читаемые имена (CoffeeLake-H GT2, NVIDIA GeForce GTX 1650 Ti)
- **Per-backend device_index**: UNIQUE INDEX (node_id, backend_type, device_index) — Intel и NVIDIA могут быть на device 0
- **Автоочистка старых узлов**: `cleanupStaleNodes()` при инициализации оркестратора
- **nvidia-smi compute_units fix**: strtof читал VRAM вместо compute_cap → правильный парсинг 3-го поля
- **TLS/HTTPS**: self-signed сертификат с SAN (localhost + 127.0.0.1), оркестратор HTTPS, агент с проверкой
- **Agent Skills**: методология DDD + debugging triage (Orch-специфика: Intel GPU, TLS, compute_units) + planning
- **16/16 тестов**

## v0.4.1 (2026-06-25) — Унификация логирования
- **Единый лог-формат**: unixtime [LEVEL] msg (как Studio/Core)
- **Agent: 40 fprintf/printf → OLOG_INFO/WARN/ERROR**: agent_config, agent_main, agent_client, agent_executor
- **orch_log_init() в agent_main.cpp**: агент инициализирует лог-систему
- **Фикс сборки**: mysql.h include для Ubuntu 24.04 (mariadb)
- **16/16 тестов**

## v0.4.0 (2026-06-23) — Эксперименты .bexp
- `JOB_EXPERIMENT = 7`: новый тип задачи для .bexp экспериментов
- `POST /api/v1/task/create_experiment`: парсинг .bexp метаданных, создание задачи с probe config и detection thresholds
- Интеграция с MSG_LOAD_BEXP в Core daemon

## v0.3.3 — Evolution DB save + ontogenesis chain + config polish
- EvolutionEngine: запись геномов в evolution_genomes, обновление evolution_runs
- Ontogenesis: цепочка стадий через bexp_url propagation в queue complete()
- Config: web_root комментарий в orchestrator.conf.example

## v0.3.2 — P1 fixes: validation info, multi-metric efficacy, LHS, ontogenesis chain
- `handleTaskStatus`: возвращает sub_job counts + валидационную информацию
- `ScreeningEngine`: multi-metric биологический efficacy (stability 0.4 + spike_rate 0.3 + synchrony 0.3)
- Connectome: Latin Hypercube Sampling (strata-based, не uniform random)
- Ontogenesis: stage chaining в queue complete()

## v0.3.1 — E2E sweep test + screening engine tests
- E2E sweep lifecycle тест (create→claim→complete→TASK_DONE, 2 агента)
- 3 ScreeningEngine теста: load library, dispatch sub-jobs, ranked results

## v0.3.0 — MySQL implementation (14 методов) + ScreeningEngine класс
- **P0 MySQL:** createSubJob, claimNextSubJob, submitSubJobResult, getSubJobCounts, updateNodeCapabilities, getNodeCapabilities, updateTaskRequirements, getSubJobResults, updateSubJobValidation, registerVolunteer, addContribution, getLeaderboard, getVolunteerStats
- **ScreeningEngine:** `orchestrator_screening.h/cpp` — загрузка библиотеки соединений, dispatch sub-jobs, efficacy ranking

## v0.2.3 — Volunteer dashboard + registration flow
- Dashboard HTML/JS: leaderboard таблица с бейджами, панель статистики волонтёра, авто-обновление 30s, responsive grid
- Volunteer registration: агент шлёт volunteer_name → оркестратор вызывает registerVolunteer
- +tie-breaker/majority vote тесты, volunteer API flow тест, point multiplier тест

## v0.2.2 — volunteer_name в agent config
- Поле volunteer_name в AgentConfig для регистрации на лидерборде

## v0.2.1 — Stage 6: Leaderboard + Volunteers
- Таблицы volunteers, contribution_history
- API: GET /api/v1/leaderboard, GET /api/v1/volunteer/:id/stats
- Система баллов: base_points=ticks/1000 × capability_multiplier
- Бейджи: First Contribution, 10 Tasks, 1M Ticks

## v0.2.0 — Stages 1-5: Distributed Computing
**Дата:** 23 июня 2026
- **Stage 1:** sub-job модель (SweepParam, SubJobInfo, sub_jobs table), enqueueSweep с комбинаторной генерацией
- **Stage 2:** NodeCapabilities/TaskRequirements/MemoryPressure, RAM/GPU/CPU в БД, memory check
- **Stage 3:** MetricsBundle/ValidationDecision, сравнение метрик (0.1% tolerance), tie-breaker/majority vote
- **Stage 4:** EvolutionEngine (tournament, crossover, Gaussian mutation, elite, convergence), ScreeningLibrary
- **Stage 5:** OntogenesisConfig (4-stage chain), ConnectomeConfig (LHS sampling), checkpoints table
- **Тесты: +20 новых (sweep 6 + memory 4 + validation 6 + evolution 5), всего 16/16**

## v0.1.2 (2026-06-22) — IDatabase + MockDatabase + тестовое покрытие 11/11

- **IDatabase интерфейс:** абстрактный слой БД для dependency injection. `OrchestratorQueue` и `OrchestratorAPI` переведены на `IDatabase&`.
- **MockDatabase:** in-memory реализация (std::map + std::set + std::mutex) для юнит-тестов без MySQL.
- **DBNodeRow/DBTaskRow/DBTaskInfo:** облегчённые типы строк для дашборда и reloadFromDB.
- **Тесты: 11/11** (было 2)
  - `test_orch_crypto.cpp` — 15 тестов (AES-256-GCM, SHA-256, PBKDF2, ECDSA, nonce)
  - `test_orch_config.cpp` — 6 тестов (значения по умолчанию, JSON, валидация)
  - `test_orch_api.cpp` — 24 теста (все 6 endpoints + routing + auth + full lifecycle)
  - `test_orch_security.cpp` — 12 тестов (auth bypass, malformed JSON, chaos)
  - `test_orch_smoke.cpp` — 2 теста (бинарники существуют)
  - `test_orch_performance.cpp` — 5 тестов (queue x1000, MockDB x100)
  - `test_agent_executor.cpp` — 14 тестов (buildDaemonArgs, collectMetrics, метрики)
  - `test_agent_config.cpp` — 5 тестов (значения, JSON, валидация)
  - `test_agent_integration.cpp` — 15 тестов (extractJsonField/Int, executeTask с fake-демоном)
- **Платформа тестирования:** Catch2 v3 (system package), 11 executables через ctest.
- **Agent test friend:** `AGENT_TEST_FRIEND` для доступа к приватным методам AgentExecutor/AgentClient.

## v0.1.1 (2026-06-19) — JSON Parser + Logging

### Унификация JSON-парсеров
- `common/json_parser.h` — общий header-only парсер для всех подпроектов
- Заменил 4 дублирующихся реализации в config/api/agent
- Валидация: range-check (порты 1-65535, таймауты 10-86400), hex-ключи (64 символа SHA-256), URL, пути
- 60 unit-тестов (Catch2 v3 через FetchContent)

### Логирование с ротацией
- `common/orch_log.h` — макросы OLOG_INFO/WARN/ERROR
- Ротация по размеру (log_max_size_mb, дефолт 10MB) и количеству (log_max_files, дефолт 5)
- Конфиг: log_file, log_max_size_mb, log_max_files
- Все printf/fprintf заменены на OLOG_* (5 файлов: main, server, db, crypto, queue)
- 10 unit-тестов (инит, запись, ротация, лимит, таймстемпы)

### Баг-фиксы
- `/api/v1/node/register` — убран Bearer token (узел регистрируется впервые)
- `agent_config.cpp` — fix парсинга числовых полей JSON (был std::stoi краш)

## v0.1.0 (2026-06-19) — Initial Release

### Компоненты
- **Orchestrator Server:** HTTP API (libmicrohttpd), веб-дашборд, очередь задач
- **BioNeuron Agent:** клиент для распределённых вычислений (libcurl)

### API
- POST /api/v1/node/register — регистрация узла (валидация node_key 64 hex, hostname, node_type, gpu_count)
- POST /api/v1/task/claim — запросить задачу из очереди
- POST /api/v1/task/result — отправить результат (валидация task_id, status)
- POST /api/v1/task/heartbeat — heartbeat с метриками CPU/GPU/память
- GET /api/v1/task/status/:id — статус задачи
- GET / — веб-дашборд (статический HTML/JS)

### База данных
- MySQL/MariaDB: nodes, tasks, task_results, api_nonces
- Пользователь: mindcopy_orch (автосоздание через setup_db.sh)

### Безопасность
- Аутентификация: Bearer token (SHA-256 node_key)
- Шифрование: AES-256-GCM (совместимо с лицензированием)
- Replay protection: api_nonces

### Валидация
- node_key: 64 hex символа
- node_type: 0 (server) или 1 (user)
- gpu_count: [0, 256]
- task_id: [1, 10^7]
- status: TASK_DONE (3) или TASK_FAILED (4)

### Сборка
- CMake с локальными зависимостями (libmicrohttpd из .deb)
- Два бинарника: orchestrator-server, biocore-agent
- systemd-юниты: orchestrator.service, biocore-agent.service
- .deb-пакеты: build_orchestrator.sh, build_agent.sh


## Права и интеллектуальная собственность

© 2024–2026 **Фешин Виталий Александрович** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Тел.: +7(918)345-75-18. Краснодар, Россия / Krasnodar, Russia.

Свидетельство о государственной регистрации программы для ЭВМ (Роспатент) **№ 727894_683451**.
Коммерческое использование, распространение и сублицензирование без письменного разрешения автора запрещены.
Полный текст — см. `LICENSE` и `DISCLAIMER.md` в корне платформы.
