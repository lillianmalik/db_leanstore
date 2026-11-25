
#include "leanstore.hpp"
#include "benchmark/workload.hpp"
#include "benchmark/metrics.hpp"

#include <iostream>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
#include <chrono>

using namespace std;

// run one benchmark using either swizzled or traditional page lookups
bool runBenchmark(BPlusTree &tree, BufferPool &pool, const vector<int> &workload, const string &workload_name, bool swizzling_enabled, vector<BenchmarkMetrics> &results);
bool runScenario(const string& database_file, size_t num_keys, WorkloadType workload_type, const string& workload_name);
// populate a newly initialized btree with sequential keys
// each key maps to key * 10
bool populateTree(BPlusTree &tree, size_t num_keys);

int main() {
    remove("benchmark_results.csv");

    // Experiment 1: Fully resident dataset
    if (!runScenario(
        "benchmark_resident.db",
        10000,
        WorkloadType::UNIFORM,
        "Resident Uniform"
    )) {
        return 1;
    }

    // Experiment 2: Dataset larger than buffer pool
    if (!runScenario(
        "benchmark_pressure.db",
        100000,
        WorkloadType::UNIFORM,
        "Memory Pressure Uniform"
    )) {
        return 1;
    }

    cout << "\nAll benchmark scenarios completed!" << endl;
    return 0;
}


bool populateTree(BPlusTree &tree, size_t num_keys) {
    for (size_t key = 0; key < num_keys; key++) {
        uint64_t value = key * 10;

        if (!tree.insert(key, value)) {
            cerr << "Failed to insert key " << key << endl;
            return false;
        }
    }

    return true;
}


bool runBenchmark(BPlusTree &tree, BufferPool &pool, const vector<int> &workload, const string &workload_name, bool swizzling_enabled, vector<BenchmarkMetrics> &results) {
    string mode = swizzling_enabled ? "Swizzling" : "Page ID";

    cout << "Running " << workload_name
         << " with " << mode << "..." << endl;

    // select the lookup mechanism
    pool.setSwizzlingEnabled(swizzling_enabled);

    // warm up the buffer pool using the same workload.
    // note: excluded from the measurements
    for (int key : workload) {
        uint64_t value;
        if (!tree.search(static_cast<uint64_t>(key), value)) {
            cerr << "Warmup lookup failed for key " << key << endl;
            return false;
        }
    }

    // reset counters so they only reflect the measured lookups
    pool.resetStats();

    // start measurements
    auto start = chrono::steady_clock::now();
    uint64_t successful_lookups = 0;

    for (int key : workload) {

        uint64_t value;
        if (!tree.search(static_cast<uint64_t>(key), value)) {
            cerr << "Benchmark lookup failed for key " << key << endl;
            return false;
        }
        successful_lookups++;
    }

    auto end = chrono::steady_clock::now();

    // store results
    BenchmarkMetrics metrics;
    metrics.workload_name = workload_name;
    metrics.lookup_mode = mode;
    metrics.total_lookups = successful_lookups;
    metrics.elapsed_seconds = chrono::duration<double>(end - start).count();
    metrics.buffer_stats = pool.getStats();

    // calculate and display
    calculateMetrics(metrics);
    printMetrics(metrics);

    results.push_back(metrics);     // save for final summary

    // append the results to our csv file
    if (!writeMetricsCSV(metrics, "benchmark_results.csv")) {
        cout << "Failed to write benchmark results :(" << endl;
        return false;
    }

    return true;
}


bool runScenario(const string& database_file, size_t num_keys, WorkloadType workload_type, const string& workload_name) {
    remove(database_file.c_str());

    cout << "\n\n========================================" << endl;
    cout << "SCENARIO: " << workload_name << endl;
    cout << "Keys: " << num_keys << endl;
    cout << "Buffer pool capacity: 512 frames" << endl;
    cout << "========================================" << endl;

    PageStore storage(database_file);
    BufferPool pool(storage, 512);
    BPlusTree tree(pool);

    if (!tree.initialize()) {
        cerr << "Failed to initialize B+ tree!" << endl;
        return false;
    }

    cout << "Populating B+ tree with " << num_keys << " keys..." << endl;

    if (!populateTree(tree, num_keys)) {
        cerr << "Failed to populate B+ tree!" << endl;
        return false;
    }

    if (!pool.flushAll()) {
        cerr << "Failed to flush buffer pool!" << endl;
        return false;
    }

    WorkloadConfig config;
    config.type = workload_type;
    config.num_keys = num_keys;
    config.num_lookups = 100000;
    config.seed = 42;

    vector<int> workload = generateWorkload(config);

    vector<BenchmarkMetrics> swizzling_results;
    vector<BenchmarkMetrics> page_id_results;

    const size_t repetitions = 5;

    for (size_t i = 0; i < repetitions; i++) {
        cout << "\n========== Repetition "
             << (i + 1) << " / " << repetitions
             << " ==========" << endl;

        bool swizzling_first = (i % 2 == 0);

        if (swizzling_first) {
            if (!runBenchmark(
                tree, pool, workload, workload_name,
                true, swizzling_results
            )) {
                return false;
            }

            if (!runBenchmark(
                tree, pool, workload, workload_name,
                false, page_id_results
            )) {
                return false;
            }
        } else {
            if (!runBenchmark(
                tree, pool, workload, workload_name,
                false, page_id_results
            )) {
                return false;
            }

            if (!runBenchmark(
                tree, pool, workload, workload_name,
                true, swizzling_results
            )) {
                return false;
            }
        }
    }

    cout << "\n========== SCENARIO SUMMARY ==========" << endl;

    printSummary(calculateSummary(swizzling_results));
    printSummary(calculateSummary(page_id_results));

    return true;
}