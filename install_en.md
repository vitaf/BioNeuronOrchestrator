# BioNeuronOrchestrator Installation

## Dependencies

```bash
sudo apt install libmicrohttpd-dev libcurl4-openssl-dev libmariadb-dev libssl-dev cmake g++
```

## Build

```bash
cd build
cmake .. -DMYSQL_INCLUDE_DIR=/usr/include/mariadb -DMYSQL_CLIENT_LIB=/usr/lib/x86_64-linux-gnu/libmariadb.so
make -j$(nproc)
```

## Components

- **orchestrator-server** — central orchestrator server (REST API)
- **biocore-agent** — lightweight agent for user machines

## Configuration

### Orchestrator (`orchestrator.conf`)
```json
{
    "listen": {"port": 8080},
    "database": {"host": "localhost", "user": "mindorc", "password": "...", "database": "mindorc"},
    "logging": {"log_file": "/var/log/orchestrator.log", "log_max_size_mb": 10, "log_max_files": 5}
}
```

### Agent (`agent.conf`)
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

## Logging

Format: `unixtime [LEVEL] message` — unified with Core/Studio.

## GPU backends

The agent uses the same Core daemon. For supported GPU backends and installation instructions, see [Core install.md](../BioNeuronCore/install.md).


## Rights and intellectual property

© 2024–2026 **Vitaly Alexandrovich Feshin**. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Tel.: +7(918)345-75-18. Krasnodar, Russia.

Certificate of state registration of computer program (Rospatent) **No. 727894_683451**.
Commercial use, distribution and sublicensing without the author's written permission are prohibited.
Full text — see `LICENSE` and `DISCLAIMER.md` in the platform root.
