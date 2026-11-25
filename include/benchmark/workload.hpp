/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// workload.hpp

#include <vector>
#include <cstddef>
#include <cstdint>

enum class WorkloadType {
    UNIFORM,
    SKEWED
};

struct WorkloadConfig {
    WorkloadType type = WorkloadType::UNIFORM;

    size_t num_lookups = 100000;
    size_t num_keys = 10000;

    size_t hot_set_size = 1000;         // keys frequently accessed (subset)
    double hot_set_probability = 0.80;  // skewed lookup uses the hot set x% of the time
    uint32_t seed = 42;                 // for reproducibility
};

std::vector<int> generateWorkload(const WorkloadConfig &config);