#!/bin/bash
# setup_db.sh — создание БД оркестратора и пользователя
# Запуск: sudo bash setup_db.sh [password]
# Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.

set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
DB_PASS="${1:-mindcopy_orch_2026}"

echo "=== MindCopy Orchestrator DB Setup ==="

mysql << EOF
CREATE DATABASE IF NOT EXISTS mindcopy_orchestrator
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

CREATE USER IF NOT EXISTS 'mindcopy_orch'@'localhost' IDENTIFIED BY '${DB_PASS}';
GRANT ALL PRIVILEGES ON mindcopy_orchestrator.* TO 'mindcopy_orch'@'localhost';
FLUSH PRIVILEGES;
EOF

echo "Database 'mindcopy_orchestrator' created."
echo "User 'mindcopy_orch'@'localhost' created with password: ${DB_PASS}"

# Залить схему
mysql mindcopy_orchestrator < "$SCRIPT_DIR/schema.sql"
echo "Schema loaded."

# Проверить таблицы
mysql mindcopy_orchestrator -e "SHOW TABLES;"
echo "=== Setup complete ==="
echo "Update orchestrator.conf with:"
echo "  db_user = mindcopy_orch"
echo "  db_password = ${DB_PASS}"
