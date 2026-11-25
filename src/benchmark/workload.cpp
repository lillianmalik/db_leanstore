/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// workload.cpp

// simulates accesses

#include "benchmark/workload.hpp"
#include <limits>
#include <random>
#include <stdexcept>
using namespace std;

vector<int> generateWorkload(const WorkloadConfig &config) {
    if (config.num_keys == 0) {
        throw invalid_argument("Number of keys must be > 0");
    } else if (config.num_keys == static_cast<size_t>(numeric_limits<int>::max())) {
        throw invalid_argument("Number of keys exceeds supported int range");
    }

    if (config.type == WorkloadType::SKEWED && (config.hot_set_size == 0 || config.hot_set_size > config.num_keys)) {
        throw invalid_argument("Number of keys in the hot set must be between 1 and the total number of keys");
    }

    if (config.hot_set_probability < 0.0 || config.hot_set_probability > 1.0) {
        throw invalid_argument("Hot set probability must be between 0 and 1.");
    }

    // random number generator
    mt19937 generator(config.seed);

    // store generated keys
    vector<int> workload;
    workload.reserve(config.num_lookups);

    uniform_int_distribution<int> uniform_distr(0, static_cast<int>(config.num_keys - 1));
    uniform_int_distribution<int> hot_distr(0, static_cast<int>(config.hot_set_size - 1));
    bernoulli_distribution hot_choice(config.hot_set_probability);  // does the lookup use the hotset?

    // lookup sequence
    for (size_t i = 0; i < config.num_lookups; i++) {
        int key;

        if (config.type == WorkloadType::SKEWED && hot_choice(generator)) {
            key = hot_distr(generator);
        } else {
            key = uniform_distr(generator);
        }

        workload.push_back(key);
    }

    return workload;
}