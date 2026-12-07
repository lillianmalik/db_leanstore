# Solo Implementation Project -- LeanStore

**COP5725 – Databases | Fall 2026**  
Lillian Malik

A simplified C++ implementation inspired by [LeanStore](https://db.in.tum.de/~leis/papers/leanstore.pdf), exploring page-based storage management and memory-efficient database architecture.


## Full Project Structure

```text
LeanStore/
├── bin/
├── data/
├── include/
│   ├── benchmark/
│   │   ├── metrics.hpp
│   │   └── workload.hpp
│   └── leanstore.hpp
├── obj/
├── src/
│   ├── benchmark/
│   │   ├── benchmark.cpp
│   │   ├── metrics.cpp
│   │   └── workload.cpp
│   ├── btree.cpp
│   ├── main.cpp
│   ├── pool.cpp
│   └── store.cpp
├── .gitignore
├── Makefile
└── README.md
```

## Building and Running

Requires `g++` with C++17 support and GNU Make.

Build the project:

```bash
make
```

Run the performance tests:

```bash
make benchmark
```

Remove compiled files:

```bash
make clean
```

## Planned Features

- Buffer pool and frame management
- LRU page replacement
- Dirty page tracking and writeback
- B+ tree implementation
- Pointer swizzling and unswizzling
- Performance comparisons between traditional page-ID lookup and direct pointer traversal

## Notes

This is an academic project implementing selected concepts from LeanStore. It is not intended to be a complete reproduction of the original database system.