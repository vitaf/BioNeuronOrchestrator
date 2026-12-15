// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "orchestrator_evolution.h"
#include "common/orch_log.h"
#include <algorithm>
#include <sstream>
#include <cmath>

EvolutionEngine::EvolutionEngine(IDatabase& db, uint32_t task_id)
    : db_(db), task_id_(task_id), rng_(std::random_device{}()) {
    // No best genome yet: any finite fitness (including negative) must win.
    best_genome_.fitness = -std::numeric_limits<float>::infinity();
}

void EvolutionEngine::configure(const orch::EvolutionConfig& cfg,
                                 const std::vector<std::string>& gene_names,
                                 const std::vector<float>& gene_mins,
                                 const std::vector<float>& gene_maxs,
                                 const std::string& bion_url,
                                 uint32_t duration_ticks) {
    cfg_ = cfg;
    gene_names_ = gene_names;
    gene_mins_ = gene_mins;
    gene_maxs_ = gene_maxs;
    bion_url_ = bion_url;
    duration_ticks_ = duration_ticks;
    if (cfg_.genome_length == 0) cfg_.genome_length = (uint32_t)gene_names.size();
    if (cfg_.tournament_size == 0) cfg_.tournament_size = 3;
}

void EvolutionEngine::initPopulation() {
    // Создаём запись в evolution_runs
    db_.createEvolutionRun(task_id_, cfg_.population_size, cfg_.generations, run_id_);

    population_.resize(cfg_.population_size);
    for (uint32_t i = 0; i < cfg_.population_size; i++) {
        Genome& g = population_[i];
        g.genes.resize(cfg_.genome_length);
        for (uint32_t j = 0; j < cfg_.genome_length; j++) {
            float lo = j < gene_mins_.size() ? gene_mins_[j] : 0.0f;
            float hi = j < gene_maxs_.size() ? gene_maxs_[j] : 1.0f;
            g.genes[j] = randomFloat(lo, hi);
        }
        g.fitness = 0.0f;
        g.evaluated = false;
    }
    current_gen_ = 0;
    stalled_generations_ = 0;
    OLOG_INFO("[Evolution] Population initialized: %u genomes, %u genes each, run_id=%u",
              cfg_.population_size, cfg_.genome_length, run_id_);
}

void EvolutionEngine::submitFitness(uint32_t genome_index, float fitness, uint32_t sub_job_id) {
    if (genome_index >= population_.size()) return;
    // NaN breaks the strict weak ordering required by std::sort (UB) and every
    // fitness comparison below: treat it as the worst possible result.
    if (std::isnan(fitness)) fitness = -std::numeric_limits<float>::infinity();
    population_[genome_index].fitness = fitness;
    population_[genome_index].sub_job_id = sub_job_id;
    population_[genome_index].evaluated = true;
}

bool EvolutionEngine::generationComplete() const {
    uint32_t evaluated = 0;
    for (auto& g : population_) {
        if (g.evaluated) evaluated++;
    }
    return evaluated >= population_.size();
}

bool EvolutionEngine::advanceGeneration() {
    // Сортируем по fitness (убывание)
    std::sort(population_.begin(), population_.end(),
              [](const Genome& a, const Genome& b) { return a.fitness > b.fitness; });

    float current_best = population_[0].fitness;
    if (current_best > best_genome_.fitness) {
        best_genome_ = population_[0];
        OLOG_INFO("[Evolution] Gen %u: new best fitness=%.4f", current_gen_, current_best);
    }

    // Проверка сходимости
    // Relative 1e-4 improvement threshold, valid for any sign of fitness
    // (prev * 1.0001 lowered the threshold when prev < 0).
    if (std::isfinite(prev_best_fitness_) &&
        current_best <= prev_best_fitness_ + std::fabs(prev_best_fitness_) * 1e-4f) {
        stalled_generations_++;
    } else {
        stalled_generations_ = 0;
        prev_best_fitness_ = current_best;
    }

    if (stalled_generations_ >= 10) {
        OLOG_INFO("[Evolution] Converged after %u generations (best fitness=%.4f)",
                  current_gen_, best_genome_.fitness);
        return false;
    }

    if (current_gen_ + 1 >= cfg_.generations) {
        OLOG_INFO("[Evolution] Max generations reached (%u). Best fitness=%.4f",
                  cfg_.generations, best_genome_.fitness);
        return false;
    }

    // Создаём новое поколение
    std::vector<Genome> new_pop;
    uint32_t elite_count = (uint32_t)(cfg_.population_size * cfg_.elite_fraction);
    if (elite_count < 1) elite_count = 1;

    // Элита: сохраняем лучших
    for (uint32_t i = 0; i < elite_count; i++) {
        new_pop.push_back(population_[i]);
    }

    // Заполняем остальное через турнир + кроссовер + мутация
    while (new_pop.size() < cfg_.population_size) {
        Genome parent1 = tournamentSelect();
        Genome child;
        if (randomFloat(0.0f, 1.0f) < cfg_.crossover_rate && new_pop.size() + 1 < cfg_.population_size) {
            Genome parent2 = tournamentSelect();
            child = crossover(parent1, parent2);
        } else {
            child = parent1;
        }
        mutate(child);
        child.fitness = 0.0f;
        child.evaluated = false;
        new_pop.push_back(child);
    }

    // Сохраняем геномы текущего поколения в БД
    if (run_id_ > 0) {
        for (uint32_t i = 0; i < population_.size(); i++) {
            db_.saveGenome(run_id_, current_gen_, i,
                          genomeToJson(population_[i]), population_[i].fitness);
        }
        db_.updateEvolutionRun(run_id_, current_gen_ + 1, best_genome_.fitness, 0);
    }

    population_ = std::move(new_pop);
    current_gen_++;
    OLOG_INFO("[Evolution] Generation %u: %u elite, %zu population",
              current_gen_, elite_count, population_.size());
    return true;
}

Genome EvolutionEngine::tournamentSelect() {
    // Выбираем случайные genome_indices
    std::vector<uint32_t> candidates;
    std::uniform_int_distribution<uint32_t> dist(0, (uint32_t)population_.size() - 1);
    for (uint32_t i = 0; i < cfg_.tournament_size; i++) {
        candidates.push_back(dist(rng_));
    }
    // Лучший по fitness побеждает
    uint32_t best_idx = candidates[0];
    for (uint32_t i = 1; i < candidates.size(); i++) {
        if (population_[candidates[i]].fitness > population_[best_idx].fitness) {
            best_idx = candidates[i];
        }
    }
    return population_[best_idx];
}

Genome EvolutionEngine::crossover(const Genome& a, const Genome& b) {
    Genome child;
    child.genes.resize(cfg_.genome_length);
    // Одноточечный кроссовер
    std::uniform_int_distribution<uint32_t> pt(0, cfg_.genome_length - 1);
    uint32_t split = pt(rng_);
    for (uint32_t i = 0; i < cfg_.genome_length; i++) {
        child.genes[i] = (i < split) ? a.genes[i] : b.genes[i];
    }
    return child;
}

void EvolutionEngine::mutate(Genome& g) {
    for (uint32_t i = 0; i < cfg_.genome_length; i++) {
        if (randomFloat(0.0f, 1.0f) < cfg_.mutation_rate) {
            float lo = i < gene_mins_.size() ? gene_mins_[i] : 0.0f;
            float hi = i < gene_maxs_.size() ? gene_maxs_[i] : 1.0f;
            float range = hi - lo;
            // Гауссова мутация: sigma = range * 0.1
            std::normal_distribution<float> nd(0.0f, range * 0.1f);
            g.genes[i] += nd(rng_);
            // Кламп в границы
            if (g.genes[i] < lo) g.genes[i] = lo;
            if (g.genes[i] > hi) g.genes[i] = hi;
        }
    }
}

float EvolutionEngine::randomFloat(float min, float max) {
    std::uniform_real_distribution<float> dist(min, max);
    return dist(rng_);
}

std::string EvolutionEngine::genomeToJson(const Genome& g) const {
    std::stringstream js;
    js << "{";
    for (uint32_t i = 0; i < cfg_.genome_length; i++) {
        if (i > 0) js << ",";
        js << "\"" << (i < gene_names_.size() ? gene_names_[i] : "g" + std::to_string(i))
           << "\":" << g.genes[i];
    }
    js << "}";
    return js.str();
}

uint32_t EvolutionEngine::dispatchGeneration(
    std::function<bool(const std::string&, uint32_t&)> createSubJob) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < population_.size(); i++) {
        std::string params = genomeToJson(population_[i]);
        uint32_t sub_job_id = 0;
        if (createSubJob(params, sub_job_id)) {
            population_[i].sub_job_id = sub_job_id;
            count++;
        }
    }
    OLOG_INFO("[Evolution] Dispatched %u sub-jobs for generation %u", count, current_gen_);
    return count;
}
