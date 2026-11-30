/*
    Selecppion
    SPDX-License-Identifier: MIT
    Written by Willi Kappler, MIT License
    https://github.com/willi-kappler/selecppion

    This file defines the class for the server
*/

#ifndef FILE_SE_SERVER_HPP_INCLUDED
#define FILE_SE_SERVER_HPP_INCLUDED

// STD includes:
#include <cstdint>
#include <string_view>
#include <stdfloat>
#include <memory>
#include <fstream>
#include <unordered_map>
#include <ranges>
#include <algorithm>

// External includes:
#include <spdlog/spdlog.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>
// #include <spdlog/fmt/bundled/ranges.h>
#include <spdlog/stopwatch.h>
#include <nodcru2/nc_util.hpp>
#include <nodcru2/nc_server.hpp>

// Local includes:
#include "se_config.hpp"
#include "se_individual.hpp"
#include "se_random.hpp"
#include "se_exceptions.hpp"

using namespace nodcru2;

namespace secpion {
template<typename T>
class SEServerDP: public NCServerDataProcessor {
    private:
        SEConfiguration se_config;
        std::shared_ptr<spdlog::logger> se_logger;
        std::vector<std::unique_ptr<SEIndividual>> population;
        T rng;
        spdlog::stopwatch sw;
        uint32_t new_fitness_counter;
        std::unordered_map<NCNodeID, uint32_t> node_stats;
        bool best_fitness_found;

    public:
        SEServerDP(SEConfiguration config, SEIndividual &individual):
            se_config(config),
            se_logger(),
            population(),
            rng(),
            sw(),
            new_fitness_counter(0),
            node_stats(),
            best_fitness_found(false)
        {
            rng.seed();
            spdlog::drop("se_logger");

            if (se_config.se_server_log_file.size() > 0) {
                std::string file_name = nc_gen_log_file_name(se_config.se_server_log_file);
                se_logger = spdlog::basic_logger_mt("se_logger", file_name);
            } else {
                se_logger = spdlog::stdout_logger_mt("se_logger");
            }

            if (se_config.se_server_log_level == "debug") {
                se_logger->set_level(spdlog::level::level_enum::debug);
            } else if ((se_config.se_server_log_level == "info") || (se_config.se_server_log_level.size() == 0)) {
                se_logger->set_level(spdlog::level::level_enum::info);
            } else if (se_config.se_server_log_level == "warn") {
                se_logger->set_level(spdlog::level::level_enum::warn);
            } else if (se_config.se_server_log_level == "error") {
                se_logger->set_level(spdlog::level::level_enum::err);
            } else {
                throw SEConfigurationException(fmt::format("Unknown log level: {}", se_config.se_server_log_level).c_str());
            }

            if (se_config.initial_file.size() > 0) {
                // TODO: load file and use individual->se_from_span_u8(file_content);
                std::ifstream file(se_config.initial_file, std::ios::binary);

                if (!file) {
                    throw std::runtime_error("Failed to open file: " + se_config.initial_file);
                }

                const auto size = std::filesystem::file_size(se_config.initial_file);
                std::vector<std::uint8_t> buffer(size);

                if (size > 0) {
                    file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(size));
                    if (!file) {
                        throw std::runtime_error("Failed to read complete file: " + se_config.initial_file);
                    }
                }

                individual.se_from_span_u8(buffer);
                individual.se_calculate_fitness1();
                individual.se_calculate_fitness2();
                se_logger->info("Loaded individual from initial file, fitness1: {}, fitness2: {}", individual.fitness1, individual.fitness2);
            }

            se_fill_population(individual);
            se_sort_population1();
        }

        void se_set_logger(std::shared_ptr<spdlog::logger> logger) {
            se_logger = logger;

            se_logger->info("Population size: {}, target fitness 1: {}, target fitness 2: {}",
                se_config.server_population_size, se_config.target_fitness1, se_config.target_fitness2);
            se_logger->info("Result filename: {}, save new fitness: {}",
                se_config.result_filename, se_config.save_new_fitness);
            se_logger->info("Allow same fitness: {}, share only best: {}",
                se_config.allow_same_fitness, se_config.share_only_best);
        }

        void se_set_loglevel(spdlog::level::level_enum level) {
            se_logger->set_level(level);
        }

        void se_set_file_logger(std::string_view prefix) {
            std::string file_name = nc_gen_log_file_name(prefix);
            spdlog::drop("se_logger");
            std::shared_ptr<spdlog::logger> file_logger = spdlog::basic_logger_mt("se_logger", file_name);
            se_set_logger(file_logger);
        }

        void se_fill_population(const SEIndividual &individual) {
            size_t size = se_config.server_population_size;
            population.reserve(size);
            std::unique_ptr<SEIndividual> new_indi = individual.se_clone_internal();

            for (size_t i = 0; i < size; i++) {
                population.push_back(new_indi->se_clone_internal());
                new_indi->se_randomize();
                new_indi->se_calculate_fitness1();
            }
        }

        void se_sort_population1() {
            std::sort(population.begin(), population.end(),
                [] (const std::unique_ptr<SEIndividual>&ind1, const std::unique_ptr<SEIndividual>&ind2) {
                    return ind1->fitness1 < ind2->fitness1; });
        }

        void se_sort_population2() {
            std::sort(population.begin(), population.end(),
                [] (const std::unique_ptr<SEIndividual>&ind1, const std::unique_ptr<SEIndividual>&ind2) {
                    return ind1->fitness2 < ind2->fitness2; });
        }

        void se_save_data(std::string_view filename) {
            std::vector<uint8_t> data = population[0]->se_to_vec_u8();
            std::ofstream out(std::filesystem::path(filename), std::ios::binary);

            if (!out) {
                throw SEServerIOException(fmt::format("Could not open file for writing: {}", filename).c_str());
            } else {
                out.write(reinterpret_cast<const char*>(data.data()), data.size());
            }

            se_logger->flush();
        }

        [[nodiscard]] virtual bool nc_is_job_done() override {
            return best_fitness_found;
        }

        virtual void nc_save_data() override {
            se_save_data(se_config.result_filename);
        }

        [[nodiscard]] virtual std::vector<uint8_t> nc_get_new_data([[maybe_unused]] NCNodeID node_id) override {
            size_t i = 0;

            if (!se_config.share_only_best) {
                i = rng.get_size_t(se_config.server_population_size);
            }

            return population[i]->se_to_vec_u8();
        }

        virtual void nc_process_result(NCNodeID node_id, std::vector<uint8_t> result) override {
            if (best_fitness_found) {
                return;
            }

            const size_t last = se_config.server_population_size - 1;

            std::unique_ptr<SEIndividual> new_indi = population[0]->se_clone_internal();
            // Overwrite all values from result:
            new_indi->se_from_span_u8(result);
            const std::float64_t new_fitness1 = new_indi->fitness1;
            const std::float64_t new_fitness2 = new_indi->fitness2;
            std::float64_t new_fitness = new_fitness1;
            std::float64_t target_fitness = se_config.target_fitness1;
            std::float64_t current_best_fitness = population[0]->fitness1;
            std::float64_t current_worst_fitness = population[last]->fitness1;
            bool use_fitness2 = new_fitness2 < SE_FLOAT_MAX;
            std::float64_t improvement_factor = 0.0;

            if (use_fitness2) {
                new_fitness = new_fitness2;
                target_fitness = se_config.target_fitness2;
                current_best_fitness = population[0]->fitness2;
                current_worst_fitness = population[last]->fitness2;
            }

            if (new_fitness < current_worst_fitness) {
                if (!se_config.allow_same_fitness) {
                    for (auto &indi: population) {
                        if (use_fitness2) {
                            if (new_fitness == indi->fitness2) {
                                return;
                            }
                        } else {
                            if (new_fitness == indi->fitness1) {
                                return;
                            }
                        }
                    }
                }

                population[last]->se_copy_from_internal(*new_indi);

                if (use_fitness2) {
                    se_logger->debug("New individual in population: fitness1: {}, actual: {}, *fitness2*: {}",
                        new_fitness1, new_indi->se_actual_fitness(), new_fitness2);
                    se_sort_population2();
                } else {
                    se_logger->debug("New individual in population: *fitness1*: {}, actual: {}, fitness2: {}",
                        new_fitness1, new_indi->se_actual_fitness(), new_fitness2);
                    se_sort_population1();
                }

                if (new_fitness < current_best_fitness) {
                    new_fitness_counter++;

                    if (use_fitness2) {
                        se_logger->info("New best fitness2: {}, previous: {}",
                            new_fitness, current_best_fitness);
                        se_logger->debug("New worst fitness2: {}", population[last]->fitness2);
                    } else {
                        se_logger->info("New best fitness1: {}, previous: {}",
                            new_fitness, current_best_fitness);
                        se_logger->debug("New worst fitness1: {}", population[last]->fitness1);
                    }

                    improvement_factor = current_best_fitness / new_fitness;

                    if (improvement_factor >= 1.5) {
                        se_logger->debug("Big improvement factor: {}, counter: {} -> {} !", improvement_factor, new_fitness_counter - 1, new_fitness_counter);
                    } else {
                        se_logger->debug("Improvement factor: {}", improvement_factor);
                    }

                    se_logger->info("Best from node: {}", node_id.to_string());
                    population[0]->se_new_best_individual(se_logger);
                    se_logger->info("New fitness counter: {}", new_fitness_counter);

                    node_stats[node_id]++;
                    std::vector<std::pair<NCNodeID, uint32_t>> node_stats2(node_stats.begin(), node_stats.end());
                    std::ranges::sort(node_stats2, [](const auto& a, const auto& b) { return a.second > b.second; });

                    se_logger->debug("Node stats:");
                    for (const auto& [key, val]: node_stats2) {
                        se_logger->debug("{} -> {}", key.to_string(), val);
                    }

                    if (se_config.save_new_fitness) {
                        se_save_data(fmt::format("{}_{}", new_fitness_counter, se_config.result_filename));
                    }

                    if (new_fitness <= target_fitness) {
                        if (use_fitness2) {
                            se_logger->info("Job is done, target fitness2 is met.");
                        } else {
                            se_logger->info("Job is done, target fitness1 is met.");
                        }
                        se_logger->info("Node ID: {}", node_id.to_string());
                        se_logger->debug("Best fitness1: {}, target fitness1: {}", population[0]->fitness1, se_config.target_fitness1);
                        se_logger->debug("Best fitness2: {}, target fitness2: {}", population[0]->fitness2, se_config.target_fitness2);
                        se_logger->info("Time taken: {} sec.", sw);
                        best_fitness_found = true;
                    }
                }
            }

            se_logger->flush();
        }

        // These four methods are used for the test cases:
        [[nodiscard]] size_t se_get_population_size() {
            return population.size();
        }

        [[nodiscard]] SEIndividual* se_get_individual(size_t i) {
            return population[i].get();
        }

        [[nodiscard]] SEIndividual* se_get_worst() {
            return population[se_config.server_population_size - 1].get();
        }

        [[nodiscard]] uint32_t se_get_new_fitness_counter() {
            return new_fitness_counter;
        }
};

typedef SEServerDP<SE_RNG_L64> SEServerDP_L64;
typedef SEServerDP<SE_RNG_WY> SEServerDP_WY;
}

#endif // FILE_SE_SERVER_HPP_INCLUDED
