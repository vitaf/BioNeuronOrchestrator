-- Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
-- E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
-- Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

-- schema.sql — схема БД оркестратора (MySQL/MariaDB, InnoDB)

CREATE DATABASE IF NOT EXISTS mindcopy_orchestrator
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE mindcopy_orchestrator;

-- Вычислительные узлы
CREATE TABLE IF NOT EXISTS nodes (
    id          INT AUTO_INCREMENT PRIMARY KEY,
    node_key    VARCHAR(65) NOT NULL UNIQUE,   -- hardware key fingerprint (SHA-256 hex)
    node_type   TINYINT NOT NULL DEFAULT 0,   -- 0=server, 1=user
    hostname    VARCHAR(255) DEFAULT '',
    gpu_count   INT DEFAULT 0,
    gpu_names   JSON,                          -- массив имён GPU
    ram_bytes   BIGINT DEFAULT 0,              -- всего RAM на узле
    gpu_mem_bytes BIGINT DEFAULT 0,            -- VRAM
    cpu_cores   INT DEFAULT 1,                -- количество ядер CPU
    status      TINYINT NOT NULL DEFAULT 0,   -- 0=offline, 1=online, 2=busy
    last_seen   DATETIME,
    created_at  DATETIME DEFAULT NOW(),
    INDEX idx_node_key (node_key),
    INDEX idx_status (status)
) ENGINE=InnoDB;

-- Per-GPU устройства на узлах (production multi-GPU scheduling)
CREATE TABLE IF NOT EXISTS node_gpu_devices (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    node_id         INT NOT NULL,
    device_index    INT NOT NULL DEFAULT 0,         -- 0-based per node
    device_name     VARCHAR(128) DEFAULT '',         -- e.g. "Intel(R) UHD Graphics 630"
    vendor_id       INT DEFAULT 0,                   -- PCI vendor ID (0x8086=Intel, 0x10de=NVIDIA)
    backend_type    VARCHAR(16) DEFAULT '',           -- "intel", "cuda", "unknown"
    global_mem_bytes BIGINT DEFAULT 0,               -- VRAM in bytes
    max_compute_units INT DEFAULT 0,
    status          TINYINT NOT NULL DEFAULT 0,      -- 0=idle, 1=busy, 2=error, 3=offline
    current_task_id INT DEFAULT NULL,
    current_sub_job_id INT DEFAULT NULL,
    error_count     INT DEFAULT 0,                   -- счётчик ошибок (≥2 → offline)
    last_heartbeat  DATETIME,
    FOREIGN KEY (node_id) REFERENCES nodes(id) ON DELETE CASCADE,
    UNIQUE INDEX idx_node_gpu (node_id, backend_type, device_index),
    INDEX idx_gpu_status (status)
) ENGINE=InnoDB;

-- Задачи
CREATE TABLE IF NOT EXISTS tasks (
    id          INT AUTO_INCREMENT PRIMARY KEY,
    owner_id    INT DEFAULT 0,                -- кто создал (user_id сайта)
    task_type   TINYINT NOT NULL DEFAULT 0,  -- 0=parameter_sweep, 1=ensemble, 2=embryogenesis
    params      JSON NOT NULL,               -- параметры задачи
    priority    INT DEFAULT 0,
    status      TINYINT NOT NULL DEFAULT 0,  -- 0=pending, 1=claimed, 2=running, 3=done, 4=failed
    redundancy  INT DEFAULT 1,              -- сколько узлов должны выполнить
    timeout_s   INT DEFAULT 3600,           -- таймаут на выполнение
    est_ram_bytes BIGINT DEFAULT 0,         -- оценка потребления RAM
    est_gpu_mem_bytes BIGINT DEFAULT 0,     -- оценка потребления VRAM
    created_at  DATETIME DEFAULT NOW(),
    completed_at DATETIME,
    INDEX idx_status (status),
    INDEX idx_owner (owner_id)
) ENGINE=InnoDB;

-- Результаты (подзадачи на узлах)
CREATE TABLE IF NOT EXISTS task_results (
    id          INT AUTO_INCREMENT PRIMARY KEY,
    task_id     INT NOT NULL,
    node_id     INT NOT NULL,
    status      TINYINT NOT NULL DEFAULT 1,  -- 1=claimed, 2=running, 3=done, 4=failed
    result_data JSON,                        -- метрики
    bexp_url    VARCHAR(512) DEFAULT '',     -- ссылка на .bexp файл
    error_msg   TEXT,
    validation_status TINYINT DEFAULT 0,     -- 0=pending, 1=validated, 2=divergent
    deviation_from_consensus FLOAT DEFAULT 0,-- отклонение от консенсуса
    started_at  DATETIME,
    finished_at DATETIME,
    FOREIGN KEY (task_id) REFERENCES tasks(id) ON DELETE CASCADE,
    FOREIGN KEY (node_id) REFERENCES nodes(id) ON DELETE CASCADE,
    INDEX idx_task (task_id),
    INDEX idx_node (node_id)
) ENGINE=InnoDB;

-- Подзадачи (sub-jobs) для parameter sweep / ensemble
CREATE TABLE IF NOT EXISTS sub_jobs (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    task_id         INT NOT NULL,
    sub_job_index   INT NOT NULL DEFAULT 0,       -- 0-based индекс
    params_json     JSON NOT NULL,                 -- параметры этого sub-job
    status          TINYINT NOT NULL DEFAULT 0,    -- 0=pending, 1=claimed, 2=done, 3=failed
    node_id         INT DEFAULT NULL,
    gpu_device_id   INT DEFAULT NULL,                   -- какой GPU выполнял
    result_data     JSON,                                -- метрики результата
    validation_status TINYINT DEFAULT 0,                -- 0=pending, 1=validated, 2=divergent
    deviation_from_consensus FLOAT DEFAULT 0,           -- отклонение от консенсуса
    started_at      DATETIME,
    finished_at     DATETIME,
    FOREIGN KEY (task_id) REFERENCES tasks(id) ON DELETE CASCADE,
    FOREIGN KEY (node_id) REFERENCES nodes(id) ON DELETE SET NULL,
    INDEX idx_subjob_task (task_id, sub_job_index),
    INDEX idx_subjob_status (status)
) ENGINE=InnoDB;

-- ── Эволюционные запуски (Stage 4) ──
CREATE TABLE IF NOT EXISTS evolution_runs (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    task_id         INT NOT NULL,
    name            VARCHAR(128) DEFAULT '',
    population_size INT DEFAULT 100,
    generations     INT DEFAULT 50,
    current_gen     INT DEFAULT 0,
    best_fitness    FLOAT DEFAULT 0,
    status          TINYINT DEFAULT 0,          -- 0=running, 3=done
    config_json     JSON,
    created_at      DATETIME DEFAULT NOW(),
    FOREIGN KEY (task_id) REFERENCES tasks(id) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS evolution_genomes (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    run_id          INT NOT NULL,
    generation      INT NOT NULL,
    genome_index    INT NOT NULL,
    genes           JSON NOT NULL,              -- [g1, g2, ...]
    fitness         FLOAT DEFAULT 0,
    sub_job_id      INT DEFAULT NULL,
    FOREIGN KEY (run_id) REFERENCES evolution_runs(id) ON DELETE CASCADE,
    FOREIGN KEY (sub_job_id) REFERENCES sub_jobs(id) ON DELETE SET NULL,
    INDEX idx_run_gen (run_id, generation)
) ENGINE=InnoDB;

-- ── Скрининг (Stage 4) ──
CREATE TABLE IF NOT EXISTS screening_runs (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    task_id         INT NOT NULL,
    name            VARCHAR(128) DEFAULT '',
    compound_count  INT DEFAULT 0,
    completed_count INT DEFAULT 0,
    status          TINYINT DEFAULT 0,
    created_at      DATETIME DEFAULT NOW(),
    FOREIGN KEY (task_id) REFERENCES tasks(id) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ── Чекпоинты для длинных задач (Stage 5) ──
CREATE TABLE IF NOT EXISTS checkpoints (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    task_id         INT NOT NULL,
    sub_job_id      INT NOT NULL,
    node_id         INT DEFAULT NULL,
    tick_progress   BIGINT NOT NULL DEFAULT 0,
    bion_url        VARCHAR(512) DEFAULT '',
    created_at      DATETIME DEFAULT NOW(),
    FOREIGN KEY (task_id) REFERENCES tasks(id) ON DELETE CASCADE,
    FOREIGN KEY (sub_job_id) REFERENCES sub_jobs(id) ON DELETE CASCADE,
    INDEX idx_task_checkpoint (task_id, tick_progress)
) ENGINE=InnoDB;

-- ── Волонтёры (Stage 6) ──
CREATE TABLE IF NOT EXISTS volunteers (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    node_id         INT NOT NULL UNIQUE,
    display_name    VARCHAR(64) DEFAULT '',
    email           VARCHAR(128) DEFAULT '',
    joined_at       DATETIME DEFAULT NOW(),
    total_tasks     INT DEFAULT 0,
    total_ticks     BIGINT DEFAULT 0,
    total_points    INT DEFAULT 0,
    badges          JSON,                       -- ["First Contribution","100K Ticks",...]
    FOREIGN KEY (node_id) REFERENCES nodes(id) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS contribution_history (
    id              INT AUTO_INCREMENT PRIMARY KEY,
    volunteer_id    INT NOT NULL,
    task_id         INT NOT NULL,
    sub_job_id      INT DEFAULT NULL,
    ticks_completed BIGINT DEFAULT 0,
    points_earned   INT DEFAULT 0,
    created_at      DATETIME DEFAULT NOW(),
    FOREIGN KEY (volunteer_id) REFERENCES volunteers(id) ON DELETE CASCADE,
    INDEX idx_vol_date (volunteer_id, created_at)
) ENGINE=InnoDB;

-- Таблица для предотвращения повторной выдачи (nonce)
CREATE TABLE IF NOT EXISTS api_nonces (
    id          INT AUTO_INCREMENT PRIMARY KEY,
    nonce       VARCHAR(64) NOT NULL UNIQUE,
    created_at  DATETIME DEFAULT NOW(),
    INDEX idx_nonce (nonce)
) ENGINE=InnoDB;
