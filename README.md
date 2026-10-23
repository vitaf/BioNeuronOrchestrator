# BioNeuronOrchestrator v0.4.2

Центральный оркестратор распределённых вычислений для MindCopy.

## Назначение

Управляет очередью задач и раздаёт работу вычислительным узлам:
- **Серверные узлы:** демон BioNeuronCore с multi-client/multi-GPU
- **Пользовательские узлы:** лёгкий агент + Core daemon

Оркестратор обеспечивает: parameter sweep, ensemble-симуляции, эмбриогенез.

## Компоненты

| Компонент | Бинарник | Назначение |
|-----------|----------|-----------|
| Orchestrator Server | `orchestrator-server` | HTTP API, веб-дашборд, очередь задач |
| BioNeuron Agent | `biocore-agent` | Клиентский агент для вычислительных узлов |

## Зависимости

- CMake 3.16+, GCC 13+
- OpenSSL 3.0+
- libmicrohttpd 1.0+
- libcurl 8+
- MySQL/MariaDB client (libmysqlclient или libmariadb)
- Catch2 v3 (опционально, для тестов)

## Сборка

```bash
cd BioNeuronOrchestrator/build
cmake .. -DBUILD_TESTING=OFF
make -j$(nproc)
```

Два бинарника: `orchestrator-server` и `biocore-agent`.

## База данных

```bash
sudo bash db/setup_db.sh
```

Создаёт БД `mindcopy_orchestrator` и пользователя `mindcopy_orch`.

## API

```
POST /api/v1/node/register     — регистрация узла
POST /api/v1/task/claim        — запросить задачу
POST /api/v1/task/result       — отправить результат
POST /api/v1/task/heartbeat    — heartbeat
GET  /api/v1/task/status/:id   — статус задачи
```

Аутентификация: `Authorization: Bearer <node_key>` (SHA-256 hex).

## Конфигурация

См. `orchestrator.conf.example` и `agent/agent.conf.example`.

### Логирование

Оркестратор пишет логи с ротацией по размеру и количеству файлов (как Studio/Core):

```json
"log_file": "/var/log/orchestrator.log",
"log_max_size_mb": 10,
"log_max_files": 5
```

Макросы: `OLOG_INFO`, `OLOG_WARN`, `OLOG_ERROR`. Формат: `[timestamp] [LEVEL] message`.

### Валидация конфигов

Все JSON-конфиги валидируются через общий `common/json_parser.h` (header-only):
- Поля с диапазонами (порты 1-65535, таймауты 10-86400, интервалы 1-3600)
- Hex-ключи (SHA-256, 64 символа)
- URL (с проверкой `://`)
- Обязательные/опциональные поля

## Тесты

```bash
cd build && cmake .. -DBUILD_TESTING=ON && make test_json_parser && ./test_json_parser
```

16 тестовых файлов: JSON-парсер (70), API, config, crypto, security, smoke, performance, agent config/executor/integration, evolution, leaderboard, memory check, sweep jobs, validation. 16/16 PASS. Catch2 v3 через FetchContent.

## systemd

```bash
sudo systemctl start orchestrator
sudo systemctl start biocore-agent
```

## Лицензия

Copyright (c) 2026 Фешин Виталий Александрович. Все права защищены. См. LICENSE.

---

## Права и интеллектуальная собственность

© 2024–2026 **Фешин Виталий Александрович** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Тел.: +7(918)345-75-18. Краснодар, Россия / Krasnodar, Russia.

Свидетельство о государственной регистрации программы для ЭВМ (Роспатент) **№ 727894_683451**.
Коммерческое использование, распространение и сублицензирование без письменного разрешения автора запрещены.
Полный текст — см. `LICENSE` и `DISCLAIMER.md` в корне платформы.
