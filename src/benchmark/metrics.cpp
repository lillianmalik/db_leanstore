/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// metrics.cpp

// measures execution time, I/O, cache hits/misses, etc.

#include "benchmark/metrics.hpp"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <vector>
using namespace std;

void calculateMetrics(BenchmarkMetrics &metrics) {
    uint64_t operations = metrics.total_operations;

    if (operations == 0) {
        operations = metrics.total_lookups;
    }

    if (operations > 0) {
        metrics.avg_latency_us = (metrics.elapsed_seconds * 1000000.0) / operations;
    }

    if (metrics.elapsed_seconds > 0.0) {
        metrics.throughput = static_cast<double>(operations) / metrics.elapsed_seconds;
    }


    // buff pool hit rate
    // note: swizzle hits also count as buff pool hits
    uint64_t buff_hits = metrics.buffer_stats.page_table_hits + metrics.buffer_stats.swizzle_hits;
    uint64_t buff_accesses = buff_hits + metrics.buffer_stats.page_table_misses;

    if (buff_accesses > 0) {
        metrics.buffer_hit_rate = (static_cast<double>(buff_hits) / buff_accesses) * 100.0;
    }

    // swizzle hit rate
    uint64_t swizzle_accesses = metrics.buffer_stats.swizzle_hits + metrics.buffer_stats.swizzle_misses;

    if (swizzle_accesses > 0) {
        metrics.swizzle_hit_rate = (static_cast<double>(metrics.buffer_stats.swizzle_hits) / swizzle_accesses) * 100.0;
    }
}

void printMetrics(const BenchmarkMetrics &metrics) {
    cout << "\n========================================\n";
    cout << "          BENCHMARK RESULTS\n";
    cout << "========================================\n";

    cout << "Workload:          " << metrics.workload_name << '\n';
    cout << "Lookup mode:       " << metrics.lookup_mode << '\n';

    cout << "\n--- Performance ---\n";
    cout << fixed << setprecision(2);
    cout << "Total operations:  " << metrics.total_operations << '\n';
    cout << "Reads:             " << metrics.total_lookups << '\n';
    cout << "Writes:            " << metrics.total_writes << '\n';
    cout << "Elapsed time:      " << metrics.elapsed_seconds << " seconds\n";
    cout << "Average latency:   " << metrics.avg_latency_us << " us/operation\n";
    cout << "Throughput:        " << metrics.throughput << " operations/sec\n";

    cout << "\n--- Buffer Pool ---\n";
    cout << "Page table hits:   " << metrics.buffer_stats.page_table_hits << '\n';
    cout << "Page table misses: " << metrics.buffer_stats.page_table_misses << '\n';
    cout << "Buffer hit rate:   " << metrics.buffer_hit_rate << "%\n";

    cout << "\n--- Disk I/O ---\n";
    cout << "Disk reads:        " << metrics.buffer_stats.disk_reads << '\n';
    cout << "Disk writes:       " << metrics.buffer_stats.disk_writes << '\n';
    cout << "Evictions:         " << metrics.buffer_stats.evictions << '\n';

    cout << "\n--- Pointer Swizzling ---\n";
    cout << "Swizzle hits:      " << metrics.buffer_stats.swizzle_hits << '\n';
    cout << "Swizzle misses:    " << metrics.buffer_stats.swizzle_misses << '\n';
    cout << "Swizzle hit rate:  " << metrics.swizzle_hit_rate << "%\n";

    cout << "========================================\n";
}

bool writeMetricsCSV(const BenchmarkMetrics &metrics, const string &filename) {
    ifstream existing_file(filename);
    bool file_exists = existing_file.good();

    bool write_header = true;

    if (file_exists) {
        existing_file.seekg(0, ios::end);
        write_header = (existing_file.tellg() == 0);
    }

    existing_file.close();

    // open file in append mode
    ofstream csv_file(filename, ios::app);

    if (!csv_file.is_open()) {
        cout << "[!] Error: couldn't open csv file " << filename << endl;
        return false;
    }

    // if new or empty write column names
    if (write_header) {
        csv_file << "workload,lookup_mode,total_operations,total_lookups,total_writes,elapsed_seconds,avg_latency_us,throughput,page_table_hits,page_table_misses,buffer_hit_rate,disk_reads,disk_writes,evictions,swizzle_hits,swizzle_misses,swizzle_hit_rate\n";
    }
    
    // write results
    csv_file << fixed << setprecision(6);
    csv_file << metrics.workload_name << ','
         << metrics.lookup_mode << ','
         << metrics.total_operations << ','
         << metrics.total_lookups << ','
         << metrics.total_writes << ','
         << metrics.elapsed_seconds << ','
         << metrics.avg_latency_us << ','
         << metrics.throughput << ','
         << metrics.buffer_stats.page_table_hits << ','
         << metrics.buffer_stats.page_table_misses << ','
         << metrics.buffer_hit_rate << ','
         << metrics.buffer_stats.disk_reads << ','
         << metrics.buffer_stats.disk_writes << ','
         << metrics.buffer_stats.evictions << ','
         << metrics.buffer_stats.swizzle_hits << ','
         << metrics.buffer_stats.swizzle_misses << ','
         << metrics.swizzle_hit_rate << '\n';

    if (!csv_file.good()) {
        cout << "[!] Error: failed while writing to csv file " << filename << endl;
        return false;
    }

    csv_file.close();
    return true;
}


double calculateStdDev(const vector<double> &values, double mean) {
    if (values.size() < 2) {
        return 0.0;
    }

    double squared_difference_sum = 0.0;
    for (double value : values) {
        double difference = value - mean;
        squared_difference_sum += difference * difference;
    }

    // divide by n - 1 for sample standard deviation.
    double variance = squared_difference_sum / (values.size() - 1);
    return sqrt(variance);
}


BenchmarkSummary calculateSummary(const vector<BenchmarkMetrics> &results) {
    BenchmarkSummary summary;
    if (results.empty()) {
        return summary;
    }

    summary.workload_name = results[0].workload_name;
    summary.lookup_mode = results[0].lookup_mode;
    summary.repetitions = results.size();

    vector<double> latencies;
    vector<double> throughputs;
    vector<double> buffer_hit_rates;
    vector<double> swizzle_hit_rates;

    for (const BenchmarkMetrics &result : results) {
        latencies.push_back(result.avg_latency_us);
        throughputs.push_back(result.throughput);
        buffer_hit_rates.push_back(result.buffer_hit_rate);
        swizzle_hit_rates.push_back(result.swizzle_hit_rate);
    }

    for (size_t i = 0; i < results.size(); i++) {
        summary.avg_latency_us += latencies[i];
        summary.avg_throughput += throughputs[i];
        summary.avg_buffer_hit_rate += buffer_hit_rates[i];
        summary.avg_swizzle_hit_rate += swizzle_hit_rates[i];
    }

    double count = static_cast<double>(results.size());

    summary.avg_latency_us /= count;
    summary.avg_throughput /= count;
    summary.avg_buffer_hit_rate /= count;
    summary.avg_swizzle_hit_rate /= count;
    summary.latency_stddev_us = calculateStdDev(latencies, summary.avg_latency_us);
    summary.throughput_stddev = calculateStdDev(throughputs, summary.avg_throughput);

    return summary;
}


void printSummary(const BenchmarkSummary &summary) {
    cout << "\n========================================\n";
    cout << "         BENCHMARK SUMMARY\n";
    cout << "========================================\n";

    cout << "Workload:          " << summary.workload_name << '\n';
    cout << "Lookup mode:       " << summary.lookup_mode << '\n';
    cout << "Repetitions:       " << summary.repetitions << '\n';

    cout << fixed << setprecision(2);

    cout << "\n--- Average Performance ---\n";
    cout << "Avg latency:       " << summary.avg_latency_us << " us\n";
    cout << "Latency stddev:    " << summary.latency_stddev_us << " us\n";
    cout << "Avg throughput:    " << summary.avg_throughput << " operations/sec\n";
    cout << "Throughput stddev: " << summary.throughput_stddev << " operations/sec\n";

    cout << "\n--- Average Buffer Pool Statistics ---\n";
    cout << "Buffer hit rate:   " << summary.avg_buffer_hit_rate << "%\n";
    cout << "Swizzle hit rate:  " << summary.avg_swizzle_hit_rate << "%\n";

    cout << "========================================\n";
}