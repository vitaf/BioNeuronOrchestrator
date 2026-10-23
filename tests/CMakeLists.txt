-- Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
-- E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
-- Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

cmake_minimum_required(VERSION 3.16)

find_package(Catch2 3 REQUIRED)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)

add_executable(test_orchestrator_queue
    test_orchestrator_queue.cpp
    ../src/orchestrator_db.cpp
    ../src/orchestrator_queue.cpp
    ../src/orchestrator_config.cpp
    ../src/orchestrator_crypto.cpp
)

target_link_libraries(test_orchestrator_queue
    Catch2::Catch2
    OpenSSL::SSL OpenSSL::Crypto
    pthread
)

add_test(NAME orchestrator_queue COMMAND test_orchestrator_queue)

# ── Sweep/sub-job unit tests ──
add_executable(test_sweep_jobs
    test_sweep_jobs.cpp
    ../src/orchestrator_db.cpp
    ../src/orchestrator_queue.cpp
    ../src/orchestrator_config.cpp
    ../src/orchestrator_crypto.cpp
)
target_link_libraries(test_sweep_jobs
    Catch2::Catch2
    OpenSSL::SSL OpenSSL::Crypto
    pthread
)
add_test(NAME sweep_jobs COMMAND test_sweep_jobs)

# JSON parser unit tests (no external dependencies)
add_executable(test_json_parser
    test_json_parser.cpp
)

target_link_libraries(test_json_parser Catch2::Catch2)

add_test(NAME json_parser COMMAND test_json_parser)

# Crypto unit tests (OpenSSL required)
add_executable(test_orch_crypto
    test_orch_crypto.cpp
    ../src/orchestrator_crypto.cpp
)
target_link_libraries(test_orch_crypto
    Catch2::Catch2
    OpenSSL::SSL OpenSSL::Crypto
    pthread
)
add_test(NAME orch_crypto COMMAND test_orch_crypto)
