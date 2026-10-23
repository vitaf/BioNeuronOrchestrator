# BioNeuronOrchestrator v0.4.2

Central orchestrator of distributed computing for MindCopy.

## Purpose

Manages the task queue and distributes work to compute nodes:
- **Server nodes:** BioNeuronCore daemon with multi-client/multi-GPU
- **User nodes:** lightweight agent + Core daemon

The orchestrator provides: parameter sweep, ensemble simulations, embryogenesis.

## Components

| Component | Binary | Purpose |
|-----------|----------|-----------|
| Orchestrator Server | `orchestrator-server` | HTTP API, web dashboard, task queue |
| BioNeuron Agent | `biocore-agent` | Client agent for compute nodes |

## Dependencies

- CMake 3.16+, GCC 13+
- OpenSSL 3.0+
- libmicrohttpd 1.0+
- libcurl 8+
- MySQL/MariaDB client (libmysqlclient or libmariadb)
- Catch2 v3 (optional, for tests)

## Build

```bash
cd BioNeuronOrchestrator/build
cmake .. -DBUILD_TESTING=OFF
make -j$(nproc)
```

Two binaries: `orchestrator-server` and `biocore-agent`.

## Database

```bash
sudo bash db/setup_db.sh
```

Creates the `mindcopy_orchestrator` database and the `mindcopy_orch` user.

## API

```
POST /api/v1/node/register     — node registration
POST /api/v1/task/claim        — request a task
POST /api/v1/task/result       — submit a result
POST /api/v1/task/heartbeat    — heartbeat
GET  /api/v1/task/status/:id   — task status
```

Authentication: `Authorization: Bearer <node_key>` (SHA-256 hex).

## Configuration

See `orchestrator.conf.example` and `agent/agent.conf.example`.

### Logging

The orchestrator writes logs with rotation by size and number of files (like Studio/Core):

```json
"log_file": "/var/log/orchestrator.log",
"log_max_size_mb": 10,
"log_max_files": 5
```

Macros: `OLOG_INFO`, `OLOG_WARN`, `OLOG_ERROR`. Format: `[timestamp] [LEVEL] message`.

### Config validation

All JSON configs are validated through the shared `common/json_parser.h` (header-only):
- Fields with ranges (ports 1-65535, timeouts 10-86400, intervals 1-3600)
- Hex keys (SHA-256, 64 characters)
- URLs (with `://` check)
- Required/optional fields

## Tests

```bash
cd build && cmake .. -DBUILD_TESTING=ON && make test_json_parser && ./test_json_parser
```

16 test files: JSON parser (70), API, config, crypto, security, smoke, performance, agent config/executor/integration, evolution, leaderboard, memory check, sweep jobs, validation. 16/16 PASS. Catch2 v3 via FetchContent.

## systemd

```bash
sudo systemctl start orchestrator
sudo systemctl start biocore-agent
```

## License

Copyright (c) 2026 Vitaly Alexandrovich Feshin. All rights reserved. See LICENSE.

---

## Rights and intellectual property

© 2024–2026 **Vitaly Alexandrovich Feshin**. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Tel.: +7(918)345-75-18. Krasnodar, Russia.

Certificate of state registration of computer program (Rospatent) **No. 727894_683451**.
Commercial use, distribution and sublicensing without the author's written permission are prohibited.
Full text — see `LICENSE` and `DISCLAIMER.md` in the platform root.
