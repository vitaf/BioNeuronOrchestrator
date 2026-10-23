# BioNeuronOrchestrator v0.4.2

MindCopy 的中央分布式计算编排器。

## 用途

管理任务队列并将工作分发给计算节点：
- **服务器节点：** 具有 multi-client/multi-GPU 的 BioNeuronCore 守护进程
- **用户节点：** 轻量级代理 + Core 守护进程

编排器提供：参数扫描、集成模拟、胚胎发生。

## 组件

| 组件 | 二进制文件 | 用途 |
|-----------|----------|-----------|
| Orchestrator Server | `orchestrator-server` | HTTP API、Web 仪表板、任务队列 |
| BioNeuron Agent | `biocore-agent` | 用于计算节点的客户端代理 |

## 依赖

- CMake 3.16+、GCC 13+
- OpenSSL 3.0+
- libmicrohttpd 1.0+
- libcurl 8+
- MySQL/MariaDB 客户端（libmysqlclient 或 libmariadb）
- Catch2 v3（可选，用于测试）

## 构建

```bash
cd BioNeuronOrchestrator/build
cmake .. -DBUILD_TESTING=OFF
make -j$(nproc)
```

两个二进制文件：`orchestrator-server` 和 `biocore-agent`。

## 数据库

```bash
sudo bash db/setup_db.sh
```

创建 `mindcopy_orchestrator` 数据库和 `mindcopy_orch` 用户。

## API

```
POST /api/v1/node/register     — 节点注册
POST /api/v1/task/claim        — 请求任务
POST /api/v1/task/result       — 提交结果
POST /api/v1/task/heartbeat    — 心跳
GET  /api/v1/task/status/:id   — 任务状态
```

身份验证：`Authorization: Bearer <node_key>`（SHA-256 十六进制）。

## 配置

请参阅 `orchestrator.conf.example` 和 `agent/agent.conf.example`。

### 日志记录

编排器按大小和文件数量进行日志轮转（与 Studio/Core 相同）：

```json
"log_file": "/var/log/orchestrator.log",
"log_max_size_mb": 10,
"log_max_files": 5
```

宏：`OLOG_INFO`、`OLOG_WARN`、`OLOG_ERROR`。格式：`[timestamp] [LEVEL] message`。

### 配置验证

所有 JSON 配置均通过共享的 `common/json_parser.h`（header-only）进行验证：
- 带范围的字段（端口 1-65535、超时 10-86400、间隔 1-3600）
- 十六进制密钥（SHA-256，64 个字符）
- URL（检查 `://`）
- 必填/可选字段

## 测试

```bash
cd build && cmake .. -DBUILD_TESTING=ON && make test_json_parser && ./test_json_parser
```

16 个测试文件：JSON 解析器（70）、API、配置、加密、安全、冒烟、性能、代理配置/执行器/集成、进化、排行榜、内存检查、扫描任务、验证。16/16 通过。通过 FetchContent 使用 Catch2 v3。

## systemd

```bash
sudo systemctl start orchestrator
sudo systemctl start biocore-agent
```

## 许可证

Copyright (c) 2026 Vitaly Alexandrovich Feshin. All rights reserved. 请参阅 LICENSE。

---

## 权利与知识产权

© 2024–2026 **Vitaly Alexandrovich Feshin**。保留所有权利。
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · 电话：+7(918)345-75-18。俄罗斯克拉斯诺达尔 / Krasnodar, Russia。

计算机程序国家注册证书（Rospatent）**№ 727894_683451**。
未经作者书面许可，禁止商业使用、分发和再许可。
全文请参阅平台根目录下的 `LICENSE` 和 `DISCLAIMER.md`。
