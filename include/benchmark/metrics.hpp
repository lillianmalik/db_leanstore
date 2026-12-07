/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// metrics.hpp

#include "leanstore.hpp"
#include <string>
#include <cstdint>
#include <vector>

struct BenchmarkMetrics {
    string workload_name;
    string lookup_mode;
    double elapsed_seconds = 0.0;
    double avg_latency_us = 0.0;    // micro seconds
    double throughput = 0.0;

    BufferPoolStats buffer_stats;
    double buffer_hit_rate = 0.0;
    double swizzle_hit_rate = 0.0;

    uint64_t total_operations = 0;  // for 80/20 distr tests
    uint64_t total_writes = 0;
    uint64_t total_lookups = 0;     // aka reads
};

struct BenchmarkSummary {
    string workload_name;
    string lookup_mode;
    size_t repetitions = 0;

    // avg performance across repetitions
    double avg_latency_us = 0.0;
    double latency_stddev_us = 0.0;
    double avg_throughput = 0.0;
    double throughput_stddev = 0.0;

    // avg buffer pool statistics
    double avg_buffer_hit_rate = 0.0;
    double avg_swizzle_hit_rate = 0.0;
};

void calculateMetrics(BenchmarkMetrics &metrics);
void printMetrics(const BenchmarkMetrics &metrics);

bool writeMetricsCSV(const BenchmarkMetrics &metrics, const string &filename);


BenchmarkSummary calculateSummary(
    const vector<BenchmarkMetrics> &results
);

void printSummary(const BenchmarkSummary &summary);