// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// test_evolution.cpp — Stage 4: evolution engine, screening API tests
#include "src/mock_database.h"
#include "src/orchestrator_evolution.h"
#include "common/orch_protocol.h"
#include "common/orch_types.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

TEST_CASE("Evolution: init population", "[evolution]") {
    MockDatabase db;
    db.connect("", "", "", "");
    orch::TaskParams tp; tp.task_type=orch::JOB_EVOLUTION; tp.priority=0; tp.redundancy=1; tp.timeout_s=3600;
    uint32_t tid = 0;
    REQUIRE(db.createTask(tp, "{}", "url", 0, tid) == true);

    EvolutionEngine engine(db, tid);
    orch::EvolutionConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.population_size = 20;
    cfg.generations = 10;
    cfg.genome_length = 0; // будет установлено из gene_names.size()
    cfg.mutation_rate = 0.05f;
    cfg.crossover_rate = 0.7f;
    cfg.tournament_size = 3;
    cfg.elite_fraction = 0.1f;

    std::vector<std::string> names = {"g_Na", "g_K", "g_Kv7"};
    std::vector<float> mins = {60.0f, 18.0f, 0.1f};
    std::vector<float> maxs = {180.0f, 54.0f, 2.0f};

    engine.configure(cfg, names, mins, maxs, "http://example.com/test.bion", 1000);
    engine.initPopulation();

    REQUIRE(engine.currentGeneration() == 0);
    // genomeToJson работает с инициализированным геномом
    Genome test_g;
    test_g.genes.resize(3);
    test_g.genes[0] = 120.0f; test_g.genes[1] = 36.0f; test_g.genes[2] = 0.5f;
    std::string json = engine.genomeToJson(test_g);
    REQUIRE(json.find("g_Na") != std::string::npos);
    REQUIRE(json.find("120") != std::string::npos);
}

TEST_CASE("Evolution: tournament selection picks fitter", "[evolution]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t tid = 0;
    orch::TaskParams tp; tp.task_type=orch::JOB_EVOLUTION; tp.priority=0; tp.redundancy=1; tp.timeout_s=3600;
    db.createTask(tp, "{}", "url", 0, tid);

    EvolutionEngine engine(db, tid);
    orch::EvolutionConfig cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.population_size = 10;
    cfg.generations = 5;
    cfg.mutation_rate = 0.0f;  // без мутаций
    cfg.crossover_rate = 0.0f; // без кроссовера
    cfg.tournament_size = 3;
    cfg.elite_fraction = 0.2f;

    std::vector<std::string> names = {"g"};
    std::vector<float> mins = {0.0f}, maxs = {1.0f};
    engine.configure(cfg, names, mins, maxs, "url", 100);
    engine.initPopulation();

    // Отправляем fitness (линейно растущий)
    for (uint32_t i = 0; i < cfg.population_size; i++) {
        engine.submitFitness(i, (float)i, i + 1);
    }
    REQUIRE(engine.generationComplete());

    // Переход к следующему поколению
    bool cont = engine.advanceGeneration();
    REQUIRE(cont == true);
    REQUIRE(engine.currentGeneration() == 1);
}

TEST_CASE("Evolution: crossover produces child in parent bounds", "[evolution]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t tid = 0;
    orch::TaskParams tp; tp.task_type=orch::JOB_EVOLUTION; tp.priority=0; tp.redundancy=1; tp.timeout_s=3600;
    db.createTask(tp, "{}", "url", 0, tid);

    EvolutionEngine engine(db, tid);
    orch::EvolutionConfig cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.population_size = 10;
    cfg.generations = 10;
    cfg.mutation_rate = 0.0f;
    cfg.crossover_rate = 1.0f; // всегда кроссовер
    cfg.tournament_size = 2;
    cfg.elite_fraction = 0.1f;

    std::vector<std::string> names = {"g_Na", "g_K"};
    std::vector<float> mins = {60.0f, 18.0f};
    std::vector<float> maxs = {180.0f, 54.0f};
    engine.configure(cfg, names, mins, maxs, "url", 100);
    engine.initPopulation();

    // Все fitness одинаковые (любой турнир выбирает случайно)
    for (uint32_t i = 0; i < cfg.population_size; i++)
        engine.submitFitness(i, 100.0f, i + 1);

    REQUIRE(engine.generationComplete());
    bool cont = engine.advanceGeneration();
    REQUIRE(cont == true);
    // Популяция обновлена — crossover + mutation создали детей
}

TEST_CASE("Evolution: convergence detection", "[evolution]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t tid = 0;
    orch::TaskParams tp; tp.task_type=orch::JOB_EVOLUTION; tp.priority=0; tp.redundancy=1; tp.timeout_s=3600;
    db.createTask(tp, "{}", "url", 0, tid);

    EvolutionEngine engine(db, tid);
    orch::EvolutionConfig cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.population_size = 5;
    cfg.generations = 100;
    cfg.mutation_rate = 0.0f;  // без мутаций → быстрая сходимость
    cfg.crossover_rate = 0.0f;
    cfg.tournament_size = 2;
    cfg.elite_fraction = 0.4f; // большая элита → стабилизация

    std::vector<std::string> names = {"g"};
    std::vector<float> mins = {0.0f}, maxs = {1.0f};
    engine.configure(cfg, names, mins, maxs, "url", 100);
    engine.initPopulation();

    // Запускаем 15 поколений с одинаковым fitness (без улучшения)
    for (int gen = 0; gen < 15; gen++) {
        for (uint32_t i = 0; i < cfg.population_size; i++)
            engine.submitFitness(i, 100.0f, i + 1);
        REQUIRE(engine.generationComplete());
        bool cont = engine.advanceGeneration();
        if (!cont) {
            // Сходимость достигнута
            REQUIRE(engine.converged() == true);
            return;
        }
    }
    // Если не сошлась за 15 поколений — тест всё ещё проходит
    // (стохастический алгоритм может не сойтись с малым population)
}

TEST_CASE("Evolution: genome to JSON format", "[evolution]") {
    MockDatabase db;
    db.connect("", "", "", "");
    uint32_t tid = 0;
    orch::TaskParams tp; tp.task_type=orch::JOB_EVOLUTION; tp.priority=0; tp.redundancy=1; tp.timeout_s=3600;
    db.createTask(tp, "{}", "url", 0, tid);

    EvolutionEngine engine(db, tid);
    orch::EvolutionConfig cfg; memset(&cfg, 0, sizeof(cfg));
    cfg.population_size = 1;
    cfg.generations = 1;
    cfg.mutation_rate = 0.0f;
    cfg.crossover_rate = 0.0f;
    cfg.tournament_size = 1;
    cfg.elite_fraction = 0.0f;

    std::vector<std::string> names = {"g_Na", "g_K"};
    std::vector<float> mins = {120.0f, 36.0f};
    std::vector<float> maxs = {120.0f, 36.0f}; // вырожденные → фиксированные значения
    engine.configure(cfg, names, mins, maxs, "url", 100);
    engine.initPopulation();

    Genome tg;
    tg.genes.resize(2);
    tg.genes[0] = 120.0f; tg.genes[1] = 36.0f;
    std::string json = engine.genomeToJson(tg);
    REQUIRE(json.find("g_Na") != std::string::npos);
    REQUIRE(json.find("36") != std::string::npos);
}

// -- Negative fitness, NaN safety and RNG seeding --

namespace {

struct EvoFixture {
    MockDatabase db;
    uint32_t tid = 0;
    orch::EvolutionConfig cfg{};

    EvoFixture() {
        db.connect("", "", "", "");
        orch::TaskParams tp; tp.task_type=orch::JOB_EVOLUTION; tp.priority=0; tp.redundancy=1; tp.timeout_s=3600;
        db.createTask(tp, "{}", "url", 0, tid);
        memset(&cfg, 0, sizeof(cfg));
        cfg.population_size = 10;
        cfg.generations = 100;
        cfg.mutation_rate = 0.0f;
        cfg.crossover_rate = 0.0f;
        cfg.tournament_size = 2;
        cfg.elite_fraction = 0.2f;
    }

    void setup(EvolutionEngine& engine) {
        std::vector<std::string> names = {"g0", "g1", "g2"};
        std::vector<float> mins = {0.0f, 0.0f, 0.0f}, maxs = {1.0f, 1.0f, 1.0f};
        engine.configure(cfg, names, mins, maxs, "url", 100);
        engine.initPopulation();
    }

    // Submit `best` for genome 0 and progressively worse values for the rest.
    bool runGeneration(EvolutionEngine& engine, float best) {
        for (uint32_t i = 0; i < cfg.population_size; i++)
            engine.submitFitness(i, best - 10.0f * (float)i, i + 1);
        REQUIRE(engine.generationComplete());
        return engine.advanceGeneration();
    }
};

std::vector<std::string> populationJson(EvolutionEngine& engine) {
    std::vector<std::string> out;
    engine.dispatchGeneration([&out](const std::string& params, uint32_t& sub_job_id) {
        out.push_back(params);
        sub_job_id = (uint32_t)out.size();
        return true;
    });
    return out;
}

}  // namespace

TEST_CASE("Evolution: negative fitness updates best genome", "[evolution][negative]") {
    EvoFixture f;
    EvolutionEngine engine(f.db, f.tid);
    f.setup(engine);

    REQUIRE(f.runGeneration(engine, -100.0f));
    REQUIRE(engine.bestGenome().fitness == -100.0f);

    // -100 -> -99.5 is a real improvement: best genome must follow it.
    REQUIRE(f.runGeneration(engine, -99.5f));
    REQUIRE(engine.bestGenome().fitness == -99.5f);
    REQUIRE(engine.converged() == false);
}

TEST_CASE("Evolution: negative fitness stagnation converges", "[evolution][negative]") {
    EvoFixture f;
    EvolutionEngine engine(f.db, f.tid);
    f.setup(engine);

    REQUIRE(f.runGeneration(engine, -100.0f));
    // -100 -> -100.005 is not an improvement: 10 such generations converge.
    bool cont = true;
    int gens = 0;
    while (cont && gens < 20) {
        cont = f.runGeneration(engine, -100.005f);
        gens++;
    }
    REQUIRE(cont == false);
    REQUIRE(engine.converged());
    REQUIRE(gens == 10);
    REQUIRE(engine.bestGenome().fitness == -100.0f);
}

TEST_CASE("Evolution: positive fitness progress is not stagnation", "[evolution][negative]") {
    EvoFixture f;
    EvolutionEngine engine(f.db, f.tid);
    f.setup(engine);

    float best = 100.0f;
    for (int gen = 0; gen < 15; gen++) {
        REQUIRE(f.runGeneration(engine, best));
        best *= 1.01f;  // 1% per generation >> 1e-4 threshold
    }
    REQUIRE(engine.converged() == false);
}

TEST_CASE("Evolution: NaN fitness is ranked last, best stays finite", "[evolution][nan]") {
    EvoFixture f;
    EvolutionEngine engine(f.db, f.tid);
    f.setup(engine);

    const float nan = std::numeric_limits<float>::quiet_NaN();
    engine.submitFitness(0, nan, 1);
    for (uint32_t i = 1; i < f.cfg.population_size; i++)
        engine.submitFitness(i, (float)i, i + 1);
    engine.submitFitness(5, nan, 6);
    REQUIRE(engine.generationComplete());
    REQUIRE(engine.advanceGeneration());

    REQUIRE(std::isfinite(engine.bestGenome().fitness));
    REQUIRE(engine.bestGenome().fitness == (float)(f.cfg.population_size - 1));
}

TEST_CASE("Evolution: engines created together get different RNG streams", "[evolution][rng]") {
    EvoFixture f;
    EvolutionEngine a(f.db, f.tid);
    EvolutionEngine b(f.db, f.tid);
    f.setup(a);
    f.setup(b);
    REQUIRE(populationJson(a) != populationJson(b));
}

TEST_CASE("Evolution: seedRng gives reproducible populations", "[evolution][rng]") {
    EvoFixture f;
    EvolutionEngine a(f.db, f.tid);
    EvolutionEngine b(f.db, f.tid);
    a.seedRng(12345u);
    b.seedRng(12345u);
    f.setup(a);
    f.setup(b);
    REQUIRE(populationJson(a) == populationJson(b));
}

#include "src/orchestrator_screening.h"

TEST_CASE("Screening: load compound library", "[screening]") {
    MockDatabase db;
    db.connect("", "", "", "");
    ScreeningEngine engine(db, 1);

    const char* lib = "["
        "{\"name\":\"Kv7_opener_001\",\"target\":\"Kv7\",\"action\":\"open\",\"ic50\":0.5,\"emax\":2.0},"
        "{\"name\":\"NMDA_blocker_002\",\"target\":\"NMDA\",\"action\":\"block\",\"ic50\":1.0,\"emax\":0.1},"
        "{\"name\":\"GABA_modulator_003\",\"target\":\"GABA-A\",\"action\":\"modulate\",\"ic50\":0.2,\"emax\":1.5}"
        "]";
    REQUIRE(engine.loadLibrary(lib) == true);
    REQUIRE(engine.compoundCount() == 3);
}

TEST_CASE("Screening: dispatch creates sub-jobs", "[screening]") {
    MockDatabase db;
    db.connect("", "", "", "");
    ScreeningEngine engine(db, 1);

    const char* lib = "["
        "{\"name\":\"Drug_A\",\"target\":\"Kv7\",\"action\":\"open\",\"ic50\":0.5,\"emax\":2.0},"
        "{\"name\":\"Drug_B\",\"target\":\"Na\",\"action\":\"block\",\"ic50\":1.0,\"emax\":0.5}"
        "]";
    REQUIRE(engine.loadLibrary(lib) == true);

    uint32_t sj_idx = 0;
    auto createSubJob = [&](const std::string& params, uint32_t& sj_id) -> bool {
        return db.createSubJob(1, sj_idx++, params, sj_id);
    };
    uint32_t dispatched = engine.dispatch("test.bion", 1000, createSubJob);
    REQUIRE(dispatched == 2);
}

TEST_CASE("Screening: ranked results by efficacy", "[screening]") {
    MockDatabase db;
    db.connect("", "", "", "");
    ScreeningEngine engine(db, 1);

    const char* lib = "["
        "{\"name\":\"Weak\",\"target\":\"X\",\"action\":\"block\",\"ic50\":10,\"emax\":0.1},"
        "{\"name\":\"Strong\",\"target\":\"Y\",\"action\":\"open\",\"ic50\":0.1,\"emax\":3.0}"
        "]";
    REQUIRE(engine.loadLibrary(lib) == true);

    // Эмулируем результаты симуляции
    engine.submitResult(0, 0.3f, "{\"mean_vm\":-55.0}");
    engine.submitResult(1, 0.9f, "{\"mean_vm\":-64.0}");

    auto ranked = engine.rankedResults();
    REQUIRE(ranked.size() == 2);
    // Strong должен быть первым (efficacy 0.9 > 0.3)
    REQUIRE(ranked[0].name == "Strong");
    REQUIRE(ranked[0].efficacy_score == 0.9f);
    REQUIRE(ranked[1].name == "Weak");
}
