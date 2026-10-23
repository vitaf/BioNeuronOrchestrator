# Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
# E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
# Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

cmake_minimum_required(VERSION 3.16)
project(BioNeuronOrchestrator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")

# ── Системные зависимости ──
find_package(OpenSSL REQUIRED)
find_package(PkgConfig REQUIRED)

# libmicrohttpd
pkg_check_modules(MHD REQUIRED libmicrohttpd)

# libcurl
pkg_check_modules(CURL REQUIRED libcurl)

# MySQL/MariaDB
find_library(MYSQL_CLIENT_LIB NAMES mysqlclient mariadbclient)
if(NOT MYSQL_CLIENT_LIB)
    message(FATAL_ERROR "libmysqlclient not found")
endif()
find_path(MYSQL_INCLUDE_DIR NAMES mysql.h)
if(NOT MYSQL_INCLUDE_DIR)
    message(FATAL_ERROR "mysql/mysql.h not found")
endif()

# ── Include paths ──
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MHD_INCLUDE_DIR}
    ${CURL_INCLUDE_DIRS}
    ${MYSQL_INCLUDE_DIR}
)

# ── Orchestrator Server ──
add_executable(orchestrator-server
    src/orchestrator_main.cpp
    src/orchestrator_config.cpp
    src/orchestrator_db.cpp
    src/orchestrator_db_sqlite.cpp
    src/orchestrator_crypto.cpp
    src/orchestrator_queue.cpp
    src/orchestrator_api.cpp
    src/orchestrator_server.cpp
)

target_link_libraries(orchestrator-server
    OpenSSL::SSL OpenSSL::Crypto
    -lmicrohttpd
    -lsqlite3
    ${MYSQL_CLIENT_LIB}
    pthread
)

# ── BioNeuron Agent ──
add_executable(biocore-agent
    agent/agent_main.cpp
    agent/agent_config.cpp
    agent/agent_client.cpp
    agent/agent_executor.cpp
    agent/agent_gpu_probe.cpp
    src/orchestrator_config.cpp
)

target_link_libraries(biocore-agent
    ${CURL_LIBRARIES}
    pthread
)

# ── Тесты ──
option(BUILD_TESTING "Build tests" ON)
if(BUILD_TESTING)
    enable_testing()
    include(FetchContent)
    FetchContent_Declare(
        catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.0
        EXCLUDE_FROM_ALL
    )
    FetchContent_MakeAvailable(catch2)

    add_executable(test_orchestrator_queue
        tests/test_orchestrator_queue.cpp
        src/orchestrator_db.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_orchestrator_queue
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        ${MYSQL_CLIENT_LIB}
        pthread
    )
    add_test(NAME orchestrator_queue COMMAND test_orchestrator_queue)

    # Parameter sweep / sub-job unit tests
    add_executable(test_sweep_jobs
        tests/test_sweep_jobs.cpp
        src/orchestrator_db.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_sweep_jobs
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        ${MYSQL_CLIENT_LIB}
        pthread
    )
    add_test(NAME sweep_jobs COMMAND test_sweep_jobs)

    # Memory check unit tests (Stage 2)
    add_executable(test_memory_check
        tests/test_memory_check.cpp
        src/orchestrator_db.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_memory_check
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        ${MYSQL_CLIENT_LIB}
        pthread
    )
    add_test(NAME memory_check COMMAND test_memory_check)

    # Validation logic unit tests (Stage 3)
    add_executable(test_validation_logic
        tests/test_validation_logic.cpp
        src/orchestrator_db.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_validation_logic
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        ${MYSQL_CLIENT_LIB}
        pthread
    )
    add_test(NAME validation_logic COMMAND test_validation_logic)

    # Evolution + Screening unit tests (Stage 4)
    add_executable(test_evolution
        tests/test_evolution.cpp
        src/orchestrator_evolution.cpp
        src/orchestrator_screening.cpp
        src/orchestrator_db.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_evolution
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        ${MYSQL_CLIENT_LIB}
        pthread
    )
    add_test(NAME evolution COMMAND test_evolution)

    # Leaderboard + Volunteers unit tests (Stage 6)
    add_executable(test_leaderboard
        tests/test_leaderboard.cpp
        src/orchestrator_db.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_leaderboard
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        ${MYSQL_CLIENT_LIB}
        pthread
    )
    add_test(NAME leaderboard COMMAND test_leaderboard)

    # JSON parser unit tests (no DB/SSL)
    add_executable(test_json_parser
        tests/test_json_parser.cpp
    )
    target_link_libraries(test_json_parser Catch2::Catch2WithMain)
    add_test(NAME json_parser COMMAND test_json_parser)

    # Crypto unit tests (OpenSSL required)
    add_executable(test_orch_crypto
        tests/test_orch_crypto.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_orch_crypto
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        pthread
    )
    add_test(NAME orch_crypto COMMAND test_orch_crypto)

    # Config unit tests
    add_executable(test_orch_config
        tests/test_orch_config.cpp
        src/orchestrator_config.cpp
    )
    target_link_libraries(test_orch_config Catch2::Catch2WithMain)
    add_test(NAME orch_config COMMAND test_orch_config)

    # Agent executor unit tests
    add_executable(test_agent_executor
        tests/test_agent_executor.cpp
        agent/agent_executor.cpp
    )
    target_link_libraries(test_agent_executor Catch2::Catch2WithMain pthread)
    add_test(NAME agent_executor COMMAND test_agent_executor)

    # Agent config unit tests
    add_executable(test_agent_config
        tests/test_agent_config.cpp
        agent/agent_config.cpp
    )
    target_link_libraries(test_agent_config Catch2::Catch2WithMain)
    add_test(NAME agent_config COMMAND test_agent_config)

    # API integration tests (uses MockDatabase, no MySQL required)
    add_executable(test_orch_api
        tests/test_orch_api.cpp
        src/orchestrator_api.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_orch_api
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        pthread
    )
    add_test(NAME orch_api COMMAND test_orch_api)

    # Security/Chaos tests
    add_executable(test_orch_security
        tests/test_orch_security.cpp
        src/orchestrator_api.cpp
        src/orchestrator_queue.cpp
        src/orchestrator_config.cpp
        src/orchestrator_crypto.cpp
    )
    target_link_libraries(test_orch_security
        Catch2::Catch2WithMain
        OpenSSL::SSL OpenSSL::Crypto
        pthread
    )
    add_test(NAME orch_security COMMAND test_orch_security)

    # Smoke tests (binary existence)
    add_executable(test_orch_smoke tests/test_orch_smoke.cpp)
    target_link_libraries(test_orch_smoke Catch2::Catch2WithMain)
    add_test(NAME orch_smoke COMMAND test_orch_smoke)
    set_tests_properties(orch_smoke PROPERTIES WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

    # Performance tests
    add_executable(test_orch_performance
        tests/test_orch_performance.cpp
        src/orchestrator_queue.cpp
    )
    target_link_libraries(test_orch_performance Catch2::Catch2WithMain pthread)
    add_test(NAME orch_performance COMMAND test_orch_performance)
    set_tests_properties(orch_performance PROPERTIES TIMEOUT 30)

    # Agent integration tests (HTTP-independent: JSON parsing + fake daemon)
    add_executable(test_agent_integration
        tests/test_agent_integration.cpp
        agent/agent_executor.cpp
        agent/agent_client.cpp
    )
    target_link_libraries(test_agent_integration
        Catch2::Catch2WithMain
        ${CURL_LIBRARIES}
        pthread
    )
    add_test(NAME agent_integration COMMAND test_agent_integration)
    set_tests_properties(agent_integration PROPERTIES TIMEOUT 30)

    # DB new methods tests (SQLite in-memory)
    add_executable(test_db_new_methods
        tests/test_db_new_methods.cpp
        src/orchestrator_db_sqlite.cpp
        src/orchestrator_crypto.cpp
    )
    target_include_directories(test_db_new_methods PRIVATE src common)
    target_link_libraries(test_db_new_methods
        Catch2::Catch2WithMain
        sqlite3
        OpenSSL::SSL OpenSSL::Crypto
        pthread
    )
    add_test(NAME db_new_methods COMMAND test_db_new_methods)
endif()
