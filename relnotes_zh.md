# BioNeuronOrchestrator — 发布说明

## 变更 (2026-10-13 — 2026-12-15) — #99 移除 CUDA 环境变量
- 移除 CUDA_VISIBLE_DEVICES/ONEAPI_DEVICE_SELECTOR（设备选择通过运行时，而非环境变量）。



## v0.4.2 (2026-07-01) — GPU 修复 + TLS + Agent Skills
- **GPU 解析修复**：`jsonGetRaw(body, "gpu_devices")` — 与请求体中的 hostname/volunteer_name 隔离
- **通过 lspci 获取 GPU 名称**：`lspci -s PCI_ADDR -mm` → 可读名称（CoffeeLake-H GT2、NVIDIA GeForce GTX 1650 Ti）
- **按后端的 device_index**：UNIQUE INDEX (node_id, backend_type, device_index) — Intel 和 NVIDIA 可以都位于 device 0
- **自动清理旧节点**：编排器初始化时调用 `cleanupStaleNodes()`
- **nvidia-smi compute_units 修复**：strtof 读取了 VRAM 而不是 compute_cap → 正确解析第 3 个字段
- **TLS/HTTPS**：带 SAN（localhost + 127.0.0.1）的自签名证书，编排器 HTTPS，代理带验证
- **Agent Skills**：DDD 方法论 + 调试分类（Orch 特定：Intel GPU、TLS、compute_units）+ 规划
- **16/16 测试**

## v0.4.1 (2026-06-25) — 日志统一
- **统一日志格式**：unixtime [LEVEL] msg（与 Studio/Core 相同）
- **Agent：40 处 fprintf/printf → OLOG_INFO/WARN/ERROR**：agent_config、agent_main、agent_client、agent_executor
- **agent_main.cpp 中的 orch_log_init()**：代理初始化日志系统
- **构建修复**：Ubuntu 24.04 的 mysql.h include（mariadb）
- **16/16 测试**

## v0.4.0 (2026-06-23) — .bexp 实验
- `JOB_EXPERIMENT = 7`：用于 .bexp 实验的新任务类型
- `POST /api/v1/task/create_experiment`：解析 .bexp 元数据，创建带有 probe config 和 detection thresholds 的任务
- 与 Core 守护进程中的 MSG_LOAD_BEXP 集成

## v0.3.3 — Evolution 数据库保存 + 个体发生链 + 配置润色
- EvolutionEngine：将基因组写入 evolution_genomes，更新 evolution_runs
- Ontogenesis：通过 queue complete() 中的 bexp_url 传播实现阶段链
- Config：orchestrator.conf.example 中的 web_root 注释

## v0.3.2 — P1 修复：验证信息、多指标效能、LHS、个体发生链
- `handleTaskStatus`：返回 sub_job 计数 + 验证信息
- `ScreeningEngine`：多指标生物学效能（stability 0.4 + spike_rate 0.3 + synchrony 0.3）
- Connectome：拉丁超立方采样（基于分层，而非均匀随机）
- Ontogenesis：queue complete() 中的阶段链接

## v0.3.1 — E2E 扫描测试 + 筛选引擎测试
- E2E 扫描生命周期测试（create→claim→complete→TASK_DONE，2 个代理）
- 3 个 ScreeningEngine 测试：加载库、分发子任务、排名结果

## v0.3.0 — MySQL 实现（14 个方法）+ ScreeningEngine 类
- **P0 MySQL：** createSubJob、claimNextSubJob、submitSubJobResult、getSubJobCounts、updateNodeCapabilities、getNodeCapabilities、updateTaskRequirements、getSubJobResults、updateSubJobValidation、registerVolunteer、addContribution、getLeaderboard、getVolunteerStats
- **ScreeningEngine：** `orchestrator_screening.h/cpp` — 加载连接库、分发子任务、效能排名

## v0.2.3 — 志愿者仪表板 + 注册流程
- Dashboard HTML/JS：带徽章的排行榜表格、志愿者统计面板、30 秒自动刷新、响应式网格
- 志愿者注册：代理发送 volunteer_name → 编排器调用 registerVolunteer
- +决胜/多数投票测试、志愿者 API 流程测试、积分乘数测试

## v0.2.2 — 代理配置中的 volunteer_name
- AgentConfig 中的 volunteer_name 字段，用于排行榜注册

## v0.2.1 — 阶段 6：排行榜 + 志愿者
- 表 volunteers、contribution_history
- API：GET /api/v1/leaderboard、GET /api/v1/volunteer/:id/stats
- 积分系统：base_points=ticks/1000 × capability_multiplier
- 徽章：First Contribution、10 Tasks、1M Ticks

## v0.2.0 — 阶段 1-5：分布式计算
**日期：** 2026 年 6 月 23 日
- **阶段 1：** 子任务模型（SweepParam、SubJobInfo、sub_jobs 表），带组合生成的 enqueueSweep
- **阶段 2：** NodeCapabilities/TaskRequirements/MemoryPressure，数据库中的 RAM/GPU/CPU，内存检查
- **阶段 3：** MetricsBundle/ValidationDecision，指标比较（0.1% 容差），决胜/多数投票
- **阶段 4：** EvolutionEngine（锦标赛、交叉、高斯变异、精英、收敛），ScreeningLibrary
- **阶段 5：** OntogenesisConfig（4 阶段链），ConnectomeConfig（LHS 采样），checkpoints 表
- **测试：+20 个新增（sweep 6 + memory 4 + validation 6 + evolution 5），总计 16/16**

## v0.1.2 (2026-06-22) — IDatabase + MockDatabase + 测试覆盖率 11/11

- **IDatabase 接口：** 用于依赖注入的抽象数据库层。`OrchestratorQueue` 和 `OrchestratorAPI` 已迁移至 `IDatabase&`。
- **MockDatabase：** 内存实现（std::map + std::set + std::mutex），用于无需 MySQL 的单元测试。
- **DBNodeRow/DBTaskRow/DBTaskInfo：** 用于仪表板和 reloadFromDB 的轻量级行类型。
- **测试：11/11**（之前为 2）
  - `test_orch_crypto.cpp` — 15 个测试（AES-256-GCM、SHA-256、PBKDF2、ECDSA、nonce）
  - `test_orch_config.cpp` — 6 个测试（默认值、JSON、验证）
  - `test_orch_api.cpp` — 24 个测试（全部 6 个端点 + 路由 + 认证 + 完整生命周期）
  - `test_orch_security.cpp` — 12 个测试（认证绕过、格式错误的 JSON、混沌）
  - `test_orch_smoke.cpp` — 2 个测试（二进制文件存在）
  - `test_orch_performance.cpp` — 5 个测试（队列 x1000、MockDB x100）
  - `test_agent_executor.cpp` — 14 个测试（buildDaemonArgs、collectMetrics、指标）
  - `test_agent_config.cpp` — 5 个测试（值、JSON、验证）
  - `test_agent_integration.cpp` — 15 个测试（extractJsonField/Int、使用假守护进程的 executeTask）
- **测试框架：** Catch2 v3（系统包），通过 ctest 运行 11 个可执行文件。
- **Agent test friend：** `AGENT_TEST_FRIEND`，用于访问 AgentExecutor/AgentClient 的私有方法。

## v0.1.1 (2026-06-19) — JSON 解析器 + 日志

### JSON 解析器统一
- `common/json_parser.h` — 所有子项目共享的 header-only 解析器
- 替换了 config/api/agent 中 4 个重复实现
- 验证：范围检查（端口 1-65535、超时 10-86400）、十六进制密钥（64 个 SHA-256 字符）、URL、路径
- 60 个单元测试（通过 FetchContent 使用 Catch2 v3）

### 带轮转的日志
- `common/orch_log.h` — OLOG_INFO/WARN/ERROR 宏
- 按大小（log_max_size_mb，默认 10MB）和数量（log_max_files，默认 5）轮转
- 配置：log_file、log_max_size_mb、log_max_files
- 所有 printf/fprintf 替换为 OLOG_*（5 个文件：main、server、db、crypto、queue）
- 10 个单元测试（初始化、写入、轮转、限制、时间戳）

### 错误修复
- `/api/v1/node/register` — 移除 Bearer token（节点首次注册）
- `agent_config.cpp` — 修复 JSON 数字字段解析（之前为 std::stoi 崩溃）

## v0.1.0 (2026-06-19) — 初始版本

### 组件
- **Orchestrator Server：** HTTP API（libmicrohttpd）、Web 仪表板、任务队列
- **BioNeuron Agent：** 分布式计算客户端（libcurl）

### API
- POST /api/v1/node/register — 节点注册（验证：node_key 64 位十六进制、hostname、node_type、gpu_count）
- POST /api/v1/task/claim — 从队列请求任务
- POST /api/v1/task/result — 提交结果（验证：task_id、status）
- POST /api/v1/task/heartbeat — 带 CPU/GPU/内存指标的心跳
- GET /api/v1/task/status/:id — 任务状态
- GET / — Web 仪表板（静态 HTML/JS）

### 数据库
- MySQL/MariaDB：nodes、tasks、task_results、api_nonces
- 用户：mindcopy_orch（通过 setup_db.sh 自动创建）

### 安全
- 身份验证：Bearer token（SHA-256 node_key）
- 加密：AES-256-GCM（与许可机制兼容）
- 重放保护：api_nonces

### 验证
- node_key：64 个十六进制字符
- node_type：0（服务器）或 1（用户）
- gpu_count：[0, 256]
- task_id：[1, 10^7]
- status：TASK_DONE (3) 或 TASK_FAILED (4)

### 构建
- CMake 与本地依赖（来自 .deb 的 libmicrohttpd）
- 两个二进制文件：orchestrator-server、biocore-agent
- systemd 单元：orchestrator.service、biocore-agent.service
- .deb 包：build_orchestrator.sh、build_agent.sh


## 权利与知识产权

© 2024–2026 **Vitaly Alexandrovich Feshin**。保留所有权利。
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · 电话：+7(918)345-75-18。俄罗斯克拉斯诺达尔 / Krasnodar, Russia。

计算机程序国家注册证书（Rospatent）**№ 727894_683451**。
未经作者书面许可，禁止商业使用、分发和再许可。
全文请参阅平台根目录下的 `LICENSE` 和 `DISCLAIMER.md`。
