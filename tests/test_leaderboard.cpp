// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_leaderboard.cpp — Stage 6: volunteer registration, contributions, leaderboard, badges
#include "src/mock_database.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Leaderboard: volunteer registration", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    REQUIRE(db.registerVolunteer(1, "TestVolunteer") == true);
    REQUIRE(db.registerVolunteer(2, "SecondVolunteer") == true);

    std::string json;
    REQUIRE(db.getLeaderboard(10, json) == true);
    REQUIRE(json.find("TestVolunteer") != std::string::npos);
    REQUIRE(json.find("SecondVolunteer") != std::string::npos);
}

TEST_CASE("Leaderboard: contributions increase points", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    REQUIRE(db.registerVolunteer(1, "Contributor") == true);
    REQUIRE(db.addContribution(1, 100, 1, 50000, 50) == true);
    REQUIRE(db.addContribution(1, 101, 2, 100000, 100) == true);

    std::string json;
    REQUIRE(db.getVolunteerStats(1, json) == true);
    REQUIRE(json.find("\"total_points\":150") != std::string::npos);
    REQUIRE(json.find("\"total_tasks\":2") != std::string::npos);
    REQUIRE(json.find("\"total_ticks\":150000") != std::string::npos);
}

TEST_CASE("Leaderboard: badges awarded", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    REQUIRE(db.registerVolunteer(1, "Badged") == true);

    // 1 задача → First Contribution
    REQUIRE(db.addContribution(1, 1, 1, 1000, 1) == true);
    std::string json;
    REQUIRE(db.getVolunteerStats(1, json) == true);
    REQUIRE(json.find("First Contribution") != std::string::npos);

    // 10 задач → 10 Tasks
    for (int i = 2; i <= 10; i++)
        REQUIRE(db.addContribution(1, (uint32_t)i, (uint32_t)i, 1000, 1) == true);
    REQUIRE(db.getVolunteerStats(1, json) == true);
    REQUIRE(json.find("10 Tasks") != std::string::npos);
}

TEST_CASE("Leaderboard: sorted by points descending", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    REQUIRE(db.registerVolunteer(1, "Low") == true);
    REQUIRE(db.registerVolunteer(2, "Mid") == true);
    REQUIRE(db.registerVolunteer(3, "High") == true);

    REQUIRE(db.addContribution(1, 1, 1, 1000, 10) == true);
    REQUIRE(db.addContribution(2, 2, 1, 50000, 500) == true);
    REQUIRE(db.addContribution(3, 3, 1, 100000, 1000) == true);

    std::string json;
    REQUIRE(db.getLeaderboard(10, json) == true);

    // High должен быть первым
    auto pos_high = json.find("High");
    auto pos_mid = json.find("Mid");
    auto pos_low = json.find("Low");
    REQUIRE(pos_high < pos_mid);
    REQUIRE(pos_mid < pos_low);
}

TEST_CASE("Leaderboard: unknown volunteer stats", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    std::string json;
    REQUIRE(db.getVolunteerStats(99999, json) == false);
    REQUIRE(json.find("not found") != std::string::npos);
}

TEST_CASE("Leaderboard: 1M ticks badge", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    REQUIRE(db.registerVolunteer(1, "MillionTicker") == true);
    REQUIRE(db.addContribution(1, 1, 1, 1000000, 1000) == true);

    std::string json;
    REQUIRE(db.getVolunteerStats(1, json) == true);
    REQUIRE(json.find("1M Ticks") != std::string::npos);
}

TEST_CASE("Leaderboard: volunteer registers via API flow", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    // Симулируем API-поток: registerNode → registerVolunteer → addContribution
    orch::NodeInfo info;
    memset(&info, 0, sizeof(info));
    strncpy(info.node_key, "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc", 65);
    info.node_type = orch::NODE_TYPE_USER;
    strncpy(info.hostname, "volunteer-pc", 128);
    info.gpu_count = 1;

    uint32_t node_id = 0;
    REQUIRE(db.registerNode(info, node_id) == true);
    REQUIRE(node_id > 0);

    // Волонтёр регистрируется с именем
    REQUIRE(db.registerVolunteer(node_id, "TestVolunteer") == true);

    // Вносит вклад
    REQUIRE(db.addContribution(node_id, 100, 1, 100000, 100) == true);

    // Проверяем статистику
    std::string json;
    REQUIRE(db.getVolunteerStats(node_id, json) == true);
    REQUIRE(json.find("TestVolunteer") != std::string::npos);
    REQUIRE(json.find("\"total_points\":100") != std::string::npos);

    // Проверяем лидерборд
    REQUIRE(db.getLeaderboard(10, json) == true);
    REQUIRE(json.find("TestVolunteer") != std::string::npos);
}

TEST_CASE("Leaderboard: point multiplier for low-end nodes", "[leaderboard]") {
    MockDatabase db;
    db.connect("", "", "", "");

    // Серверный узел: 0.5x multiplier
    REQUIRE(db.registerVolunteer(1, "ServerNode") == true);
    REQUIRE(db.addContribution(1, 1, 1, 100000, 50) == true); // 100K ticks × 0.5 = 50 pts

    // Домашний ПК: 1.0x multiplier
    REQUIRE(db.registerVolunteer(2, "HomePC") == true);
    REQUIRE(db.addContribution(2, 2, 1, 100000, 100) == true); // 100K ticks × 1.0 = 100 pts

    // Слабый ПК: 2.0x multiplier
    REQUIRE(db.registerVolunteer(3, "LowEndPC") == true);
    REQUIRE(db.addContribution(3, 3, 1, 100000, 200) == true); // 100K ticks × 2.0 = 200 pts

    std::string json;
    REQUIRE(db.getLeaderboard(10, json) == true);
    // LowEndPC должен быть первым (200 pts)
    auto pos_lo = json.find("LowEndPC");
    auto pos_home = json.find("HomePC");
    auto pos_srv = json.find("ServerNode");
    REQUIRE(pos_lo < pos_home);
    REQUIRE(pos_home < pos_srv);
}
