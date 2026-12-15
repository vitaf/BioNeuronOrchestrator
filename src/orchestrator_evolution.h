// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// orchestrator_evolution.h — генетический алгоритм для оптимизации параметров сети
#include "orchestrator_db_interface.h"
#include "common/orch_types.h"
#include <vector>
#include <string>
#include <random>
#include <functional>
#include <limits>

struct Genome {
    std::vector<float> genes;
    float fitness = 0.0f;
    uint32_t sub_job_id = 0;
    bool evaluated = false;
};

class EvolutionEngine {
public:
    EvolutionEngine(IDatabase& db, uint32_t task_id);

    void configure(const orch::EvolutionConfig& cfg,
                   const std::vector<std::string>& gene_names,
                   const std::vector<float>& gene_mins,
                   const std::vector<float>& gene_maxs,
                   const std::string& bion_url,
                   uint32_t duration_ticks);

    void initPopulation();
    void submitFitness(uint32_t genome_index, float fitness, uint32_t sub_job_id);
    bool generationComplete() const;
    bool advanceGeneration();

    const Genome& bestGenome() const { return best_genome_; }
    uint32_t currentGeneration() const { return current_gen_; }
    std::string genomeToJson(const Genome& g) const;
    uint32_t dispatchGeneration(std::function<bool(const std::string& params_json, uint32_t& sub_job_id)> createSubJob);
    bool converged() const { return stalled_generations_ >= 10; }
    // Re-seed the RNG for reproducible runs (default seed: std::random_device).
    void seedRng(uint32_t seed) { rng_.seed(seed); }

private:
    IDatabase& db_;
    uint32_t task_id_;
    uint32_t run_id_ = 0;  // evolution_runs.id
    orch::EvolutionConfig cfg_;
    std::vector<std::string> gene_names_;
    std::vector<float> gene_mins_;
    std::vector<float> gene_maxs_;
    std::string bion_url_;
    uint32_t duration_ticks_ = 10000;

    std::vector<Genome> population_;
    uint32_t current_gen_ = 0;
    Genome best_genome_;
    uint32_t stalled_generations_ = 0;
    float prev_best_fitness_ = -std::numeric_limits<float>::infinity();

    std::mt19937 rng_;

    Genome tournamentSelect();
    Genome crossover(const Genome& a, const Genome& b);
    void mutate(Genome& g);
    float randomFloat(float min, float max);
};
