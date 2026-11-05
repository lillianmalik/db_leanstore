/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// leanstore.h

#include <cstdint>  // Fixed-width integer types (uint64_t, etc.)
#include <cstddef>  // size_t
#include <array>    // array
#include <string>   // string
#include <fstream>  // fstream
#include <limits>   // numeric_limits
using namespace std;

// ===================================================== BASIC DATA TYPES

// paging
using PageId = uint64_t;
constexpr size_t PAGE_SIZE = 4096;  // compile time const

// ===================================================== BENCHMARK
// metrics.cpp

// workload.cpp

// ===================================================== BUFFER POOL
// evict_policy.cpp

// page_ref.cpp

// pool.cpp

// ===================================================== INDEX
// btree.cpp

// node.cpp

// ===================================================== STORAGE
// page.cpp

// store.cpp
struct Page {
    array<char, PAGE_SIZE> data{};
};

static_assert(sizeof(Page) == PAGE_SIZE, "Page must be exactly PAGE_SIZE bytes");

class PageStore {
    public:
        // constructor: opens the db file
        explicit PageStore(const string& filename);

        // destructor: closes the db file when PageStore is destroyed
        ~PageStore();

        // prevent copying PageStore objects
        PageStore(const PageStore&) = delete;
        PageStore& operator=(const PageStore&) = delete;

        // reads page from disk to buffer
        bool readPage(PageId id, void* buffer);

        // writes page from buffer to disk
        bool writePage(PageId id, const void* buffer);

        void close();   // explicitly closes the database file

    private:
        fstream file;
        bool calculateOffset(PageId id, streamoff& offset) const;
};

// ===================================================== ...
// ...