# BioNeuronOrchestrator — Release Notes

## Changes (2026-10-13 — 2026-12-15) — #99 CUDA env-var removal
- Removed CUDA_VISIBLE_DEVICES/ONEAPI_DEVICE_SELECTOR (device selection via runtime, not env).



## v0.4.2 (2026-07-01) — GPU fixes + TLS + Agent Skills
- **GPU parsing fix**: `jsonGetRaw(body, "gpu_devices")` — isolation from hostname/volunteer_name in the request body
- **GPU names via lspci**: `lspci -s PCI_ADDR -mm` → readable names (CoffeeLake-H GT2, NVIDIA GeForce GTX 1650 Ti)
- **Per-backend device_index**: UNIQUE INDEX (node_id, backend_type, device_index) — Intel and NVIDIA can both be on device 0
- **Auto-cleanup of stale nodes**: `cleanupStaleNodes()` on orchestrator initialization
- **nvidia-smi compute_units fix**: strtof read VRAM instead of compute_cap → correct parsing of the 3rd field
- **TLS/HTTPS**: self-signed certificate with SAN (localhost + 127.0.0.1), orchestrator HTTPS, agent with verification
- **Agent Skills**: DDD methodology + debugging triage (Orch-specific: Intel GPU, TLS, compute_units) + planning
- **16/16 tests**

## v0.4.1 (2026-06-25) — Logging unification
- **Unified log format**: unixtime [LEVEL] msg (like Studio/Core)
- **Agent: 40 fprintf/printf → OLOG_INFO/WARN/ERROR**: agent_config, agent_main, agent_client, agent_executor
- **orch_log_init() in agent_main.cpp**: the agent initializes the logging system
- **Build fix**: mysql.h include for Ubuntu 24.04 (mariadb)
- **16/16 tests**

## v0.4.0 (2026-06-23) — .bexp experiments
- `JOB_EXPERIMENT = 7`: new task type for .bexp experiments
- `POST /api/v1/task/create_experiment`: parsing .bexp metadata, creating a task with probe config and detection thresholds
- Integration with MSG_LOAD_BEXP in the Core daemon

## v0.3.3 — Evolution DB save + ontogenesis chain + config polish
- EvolutionEngine: writing genomes to evolution_genomes, updating evolution_runs
- Ontogenesis: stage chain via bexp_url propagation in queue complete()
- Config: web_root comment in orchestrator.conf.example

## v0.3.2 — P1 fixes: validation info, multi-metric efficacy, LHS, ontogenesis chain
- `handleTaskStatus`: returns sub_job counts + validation information
- `ScreeningEngine`: multi-metric biological efficacy (stability 0.4 + spike_rate 0.3 + synchrony 0.3)
- Connectome: Latin Hypercube Sampling (strata-based, not uniform random)
- Ontogenesis: stage chaining in queue complete()

## v0.3.1 — E2E sweep test + screening engine tests
- E2E sweep lifecycle test (create→claim→complete→TASK_DONE, 2 agents)
- 3 ScreeningEngine tests: load library, dispatch sub-jobs, ranked results

## v0.3.0 — MySQL implementation (14 methods) + ScreeningEngine class
- **P0 MySQL:** createSubJob, claimNextSubJob, submitSubJobResult, getSubJobCounts, updateNodeCapabilities, getNodeCapabilities, updateTaskRequirements, getSubJobResults, updateSubJobValidation, registerVolunteer, addContribution, getLeaderboard, getVolunteerStats
- **ScreeningEngine:** `orchestrator_screening.h/cpp` — loading the connection library, dispatching sub-jobs, efficacy ranking

## v0.2.3 — Volunteer dashboard + registration flow
- Dashboard HTML/JS: leaderboard table with badges, volunteer statistics panel, 30s auto-refresh, responsive grid
- Volunteer registration: agent sends volunteer_name → orchestrator calls registerVolunteer
- +tie-breaker/majority vote tests, volunteer API flow test, point multiplier test

## v0.2.2 — volunteer_name in agent config
- volunteer_name field in AgentConfig for leaderboard registration

## v0.2.1 — Stage 6: Leaderboard + Volunteers
- Tables volunteers, contribution_history
- API: GET /api/v1/leaderboard, GET /api/v1/volunteer/:id/stats
- Points system: base_points=ticks/1000 × capability_multiplier
- Badges: First Contribution, 10 Tasks, 1M Ticks

## v0.2.0 — Stages 1-5: Distributed Computing
**Date:** June 23, 2026
- **Stage 1:** sub-job model (SweepParam, SubJobInfo, sub_jobs table), enqueueSweep with combinatorial generation
- **Stage 2:** NodeCapabilities/TaskRequirements/MemoryPressure, RAM/GPU/CPU in DB, memory check
- **Stage 3:** MetricsBundle/ValidationDecision, metric comparison (0.1% tolerance), tie-breaker/majority vote
- **Stage 4:** EvolutionEngine (tournament, crossover, Gaussian mutation, elite, convergence), ScreeningLibrary
- **Stage 5:** OntogenesisConfig (4-stage chain), ConnectomeConfig (LHS sampling), checkpoints table
- **Tests: +20 new (sweep 6 + memory 4 + validation 6 + evolution 5), 16/16 total**

## v0.1.2 (2026-06-22) — IDatabase + MockDatabase + test coverage 11/11

- **IDatabase interface:** abstract DB layer for dependency injection. `OrchestratorQueue` and `OrchestratorAPI` moved to `IDatabase&`.
- **MockDatabase:** in-memory implementation (std::map + std::set + std::mutex) for unit tests without MySQL.
- **DBNodeRow/DBTaskRow/DBTaskInfo:** lightweight row types for the dashboard and reloadFromDB.
- **Tests: 11/11** (was 2)
  - `test_orch_crypto.cpp` — 15 tests (AES-256-GCM, SHA-256, PBKDF2, ECDSA, nonce)
  - `test_orch_config.cpp` — 6 tests (default values, JSON, validation)
  - `test_orch_api.cpp` — 24 tests (all 6 endpoints + routing + auth + full lifecycle)
  - `test_orch_security.cpp` — 12 tests (auth bypass, malformed JSON, chaos)
  - `test_orch_smoke.cpp` — 2 tests (binaries exist)
  - `test_orch_performance.cpp` — 5 tests (queue x1000, MockDB x100)
  - `test_agent_executor.cpp` — 14 tests (buildDaemonArgs, collectMetrics, metrics)
  - `test_agent_config.cpp` — 5 tests (values, JSON, validation)
  - `test_agent_integration.cpp` — 15 tests (extractJsonField/Int, executeTask with a fake daemon)
- **Test framework:** Catch2 v3 (system package), 11 executables via ctest.
- **Agent test friend:** `AGENT_TEST_FRIEND` for access to private AgentExecutor/AgentClient methods.

## v0.1.1 (2026-06-19) — JSON Parser + Logging

### JSON parser unification
- `common/json_parser.h` — shared header-only parser for all subprojects
- Replaced 4 duplicate implementations in config/api/agent
- Validation: range-check (ports 1-65535, timeouts 10-86400), hex keys (64 SHA-256 characters), URL, paths
- 60 unit tests (Catch2 v3 via FetchContent)

### Logging with rotation
- `common/orch_log.h` — OLOG_INFO/WARN/ERROR macros
- Rotation by size (log_max_size_mb, default 10MB) and count (log_max_files, default 5)
- Config: log_file, log_max_size_mb, log_max_files
- All printf/fprintf replaced with OLOG_* (5 files: main, server, db, crypto, queue)
- 10 unit tests (init, write, rotation, limit, timestamps)

### Bug fixes
- `/api/v1/node/register` — removed Bearer token (the node registers for the first time)
- `agent_config.cpp` — fixed JSON numeric field parsing (was std::stoi crash)

## v0.1.0 (2026-06-19) — Initial Release

### Components
- **Orchestrator Server:** HTTP API (libmicrohttpd), web dashboard, task queue
- **BioNeuron Agent:** client for distributed computing (libcurl)

### API
- POST /api/v1/node/register — node registration (validation: node_key 64 hex, hostname, node_type, gpu_count)
- POST /api/v1/task/claim — request a task from the queue
- POST /api/v1/task/result — submit a result (validation: task_id, status)
- POST /api/v1/task/heartbeat — heartbeat with CPU/GPU/memory metrics
- GET /api/v1/task/status/:id — task status
- GET / — web dashboard (static HTML/JS)

### Database
- MySQL/MariaDB: nodes, tasks, task_results, api_nonces
- User: mindcopy_orch (auto-created via setup_db.sh)

### Security
- Authentication: Bearer token (SHA-256 node_key)
- Encryption: AES-256-GCM (compatible with licensing)
- Replay protection: api_nonces

### Validation
- node_key: 64 hex characters
- node_type: 0 (server) or 1 (user)
- gpu_count: [0, 256]
- task_id: [1, 10^7]
- status: TASK_DONE (3) or TASK_FAILED (4)

### Build
- CMake with local dependencies (libmicrohttpd from .deb)
- Two binaries: orchestrator-server, biocore-agent
- systemd units: orchestrator.service, biocore-agent.service
- .deb packages: build_orchestrator.sh, build_agent.sh


## Rights and intellectual property

© 2024–2026 **Vitaly Alexandrovich Feshin**. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Tel.: +7(918)345-75-18. Krasnodar, Russia.

Certificate of state registration of computer program (Rospatent) **No. 727894_683451**.
Commercial use, distribution and sublicensing without the author's written permission are prohibited.
Full text — see `LICENSE` and `DISCLAIMER.md` in the platform root.
