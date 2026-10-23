# Установка BioNeuronOrchestrator

## Зависимости

```bash
sudo apt install libmicrohttpd-dev libcurl4-openssl-dev libmariadb-dev libssl-dev cmake g++
```

## Сборка

```bash
cd build
cmake .. -DMYSQL_INCLUDE_DIR=/usr/include/mariadb -DMYSQL_CLIENT_LIB=/usr/lib/x86_64-linux-gnu/libmariadb.so
make -j$(nproc)
```

## Компоненты

- **orchestrator-server** — центральный сервер оркестратора (REST API)
- **biocore-agent** — лёгкий агент для пользовательских машин

## Конфигурация

### Оркестратор (`orchestrator.conf`)
```json
{
    "listen": {"port": 8080},
    "database": {"host": "localhost", "user": "mindorc", "password": "...", "database": "mindorc"},
    "logging": {"log_file": "/var/log/orchestrator.log", "log_max_size_mb": 10, "log_max_files": 5}
}
```

### Агент (`agent.conf`)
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

## Логирование

Формат: `unixtime [LEVEL] сообщение` — единый с Core/Studio.

## GPU-бекенды

Агент использует тот же Core daemon. Поддерживаемые GPU-бекенды и инструкции по установке см. в [Core install.md](../BioNeuronCore/install.md).


## Права и интеллектуальная собственность

© 2024–2026 **Фешин Виталий Александрович** / Vitaly Alexandrovich Feshin. All rights reserved.
E-mail: feshin2004@mail.ru · vfeshin@mindcopy.ru · Тел.: +7(918)345-75-18. Краснодар, Россия / Krasnodar, Russia.

Свидетельство о государственной регистрации программы для ЭВМ (Роспатент) **№ 727894_683451**.
Коммерческое использование, распространение и сублицензирование без письменного разрешения автора запрещены.
Полный текст — см. `LICENSE` и `DISCLAIMER.md` в корне платформы.
