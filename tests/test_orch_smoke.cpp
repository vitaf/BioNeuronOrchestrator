// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_orch_smoke.cpp — быстрые проверки здоровья оркестратора.
#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

TEST_CASE("Orchestrator binary exists", "[smoke]") {
    REQUIRE(access("./orchestrator-server", X_OK) == 0);
}

TEST_CASE("Agent binary exists", "[smoke]") {
    REQUIRE(access("./biocore-agent", X_OK) == 0);
}
