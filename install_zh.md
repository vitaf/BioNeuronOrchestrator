# BioNeuronOrchestrator 安装

## 依赖

```bash
sudo apt install libmicrohttpd-dev libcurl4-openssl-dev libmariadb-dev libssl-dev cmake g++
```

## 构建

```bash
cd build
cmake .. -DMYSQL_INCLUDE_DIR=/usr/include/mariadb -DMYSQL_CLIENT_LIB=/usr/lib/x86_64-linux-gnu/libmariadb.so
make -j$(nproc)
```

## 组件

- **orchestrator-server** — 中央编排器服务器（REST API）
- **biocore-agent** — 用于用户机器的轻量级代理

## 配置

### 编排器（`orchestrator.conf`）
```json
{
    "listen": {"port": 8080},
    "database": {"host": "localhost", "user": "mindorc", "password": "...", "database": "mindorc"},
    "logging": {"log_file": "/var/log/orchestrator.log", "log_max_size_mb": 10, "log_max_files": 5}
}
```

### 代理（`agent.conf`）
```json
{
    "orchestrator_url": "https://orchestrator.example.com",
    "node_key_path": "/etc/biocore/node.key",
    "core_daemon_path": "/usr/bin/biocore-daemon",
    "core_config_path": "/etc/biocore/biocore.conf",
    "poll_interval": 10,
    "heartbeat_period": 60
}
```

## 日志记录

格式：`unixtime [LEVEL] message` — 与 Core/Studio 统一。

## GPU 后端

代理使用相同的 Core 守护进程。有关支持的 GPU 后端及安装说明，请参阅 [Core install.md](../BioNeuronCore/install.md)。


## 权利与知识产权

© 2024–2026 **Vitaly Alexandrovich Feshin**。保留所有权利。
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · 电话：+7(918)345-75-18。俄罗斯克拉斯诺达尔 / Krasnodar, Russia。

计算机程序国家注册证书（Rospatent）**№ 727894_683451**。
未经作者书面许可，禁止商业使用、分发和再许可。
全文请参阅平台根目录下的 `LICENSE` 和 `DISCLAIMER.md`。
