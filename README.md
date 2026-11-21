# LeanStore Implementation

**COP5725 – Databases | Fall 2026**  
Lillian Malik

A simplified C++ implementation inspired by [LeanStore](https://db.in.tum.de/~leis/papers/leanstore.pdf), exploring page-based storage management and memory-efficient database architecture.


## Full Project Structure

```text
LeanStore/
├── bin/
├── data/
├── docs/
│   ├── architecture.md
│   └── experiments.md
├── include/
│   ├── benchmark/
│   │   ├── metrics.hpp
│   │   └── workload.hpp
│   └── leanstore.hpp
├── obj/
├── src/
│   ├── benchmark/
│   │   ├── metrics.cpp
│   │   └── workload.cpp
│   ├── buffer/
│   │   ├── evict_policy.cpp
│   │   ├── page_ref.cpp
│   │   └── pool.cpp
│   ├── btree.cpp
│   ├── main.cpp
│   └── store.cpp
├── tests/
│   ├── test_btree.cpp
│   ├── test_buffer.cpp
│   ├── test_evict.cpp
│   ├── test_pages.cpp
│   └── test_swizzle.cpp
├── .gitignore
├── database.dat
├── Makefile
└── README.md
```

## Building and Running

Requires `g++` with C++17 support and GNU Make.

Build the project:

```bash
make
```

Run the program:

```bash
make run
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