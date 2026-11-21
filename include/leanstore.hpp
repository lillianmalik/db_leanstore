/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// leanstore.h

#include <cstdint>  // Fixed-width integer types (uint64_t, etc.)
#include <cstddef>  // size_t
#include <array>
#include <string>
#include <fstream>
#include <limits>   // numeric_limits
#include <vector>
#include <unordered_map>
#include <type_traits>
#include <iostream>
using namespace std;

// ===================================================== BASIC DATA TYPES

// paging
using PageId = uint64_t;
constexpr size_t PAGE_SIZE = 4096;  // compile time const

struct Page {
    array<char, PAGE_SIZE> data{};
};

struct BufferFrame {
    Page page;              // contents
    PageId pg_id = 0;       // id of page stored in frame
    bool occupied = false;  // frame in use?
    bool dirty = false;     // page modified?
    uint64_t timestamp = 0; // last accessed (for LRU)

    // cached ptrs to child pages (swizzled)
    unordered_map<size_t, Page*> swizzled_kids;
};

// ===================================================== STORAGE
// page.cpp

// store.cpp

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

        // reads/writes page from disk to buffer
        bool readPage(PageId id, void* buffer);
        bool writePage(PageId id, const void* buffer);
        bool allocatePage(PageId &id);

        void close();   // explicitly closes the database file

    private:
        fstream file;
        PageId next_page_id = 1;

        bool calculateOffset(PageId id, streamoff& offset) const;
        bool initialize_next_page();
};

// ===================================================== BUFFER POOL

class BufferPool {
    public:
        // constructor
        BufferPool(PageStore &storage, size_t capacity);
        // destructor
        ~BufferPool();
        
        Page *fetchPage(PageId id);
        void markDirty(PageId id);
        bool hasSwizzledChild(PageId parent_id, size_t child_idx);
        bool flushAll();    // for destructor
        bool allocatePage(PageId &id);

        // fetch a child page using a cached ptr
        Page *fetchChildPage(PageId parent_id, size_t child_idx, PageId child_id);

        // after a page's contents change, clear cached ptrs
        void clearSwizzledKids(PageId parent_id);
    private:
        PageStore &storage; // disk
        vector<BufferFrame> frames;
        unordered_map<PageId, size_t> page_table;

        uint64_t access_counter = 0;
        size_t selectVictim();
        bool flushFrame(size_t frameId);    // write dirty frame back to disk
};

// ===================================================== BENCHMARK
// metrics.cpp

// workload.cpp

// ===================================================== INDEX

// nodes
constexpr size_t MAX_KEYS = 128;    // capped for performance

struct BTreeNode {
    bool is_leaf = true;
    uint16_t key_count = 0;

    PageId next_leaf = 0;   // links leaf to leaf

    uint64_t keys[MAX_KEYS]{};
    uint64_t values[MAX_KEYS]{};

    PageId kids[MAX_KEYS + 1]{};
};

static_assert(sizeof(BTreeNode) <= PAGE_SIZE, "BTreeNode must fit inside a database page");
static_assert(is_trivially_copyable<BTreeNode>::value, "BTreeNode must be safe to copy into a page");

// btree.cpp

// helps for splitting (tall trees with many inodes)
struct PathEntry {
    PageId page_id;
    BTreeNode node;
    size_t child_idx;
};

class BPlusTree {   // coordinates tree ops
    public:
        explicit BPlusTree(BufferPool &pool, size_t max_keys = MAX_KEYS);
        bool insert(uint64_t key, uint64_t value);
        bool search(uint64_t key, uint64_t &value);
        bool initialize();
    
    private:
        BufferPool &pool;
        PageId root_page_id;
        size_t max_keys;    // for testing merging and splitting

        bool loadNode(PageId id, BTreeNode &node);
        bool saveNode(PageId id, const BTreeNode &node);

        bool splitRootLeaf(BTreeNode &node, uint64_t key, uint64_t value);

        bool splitNonRootLeaf(PageId leaf_page_id, BTreeNode &leaf,
                              uint64_t key, uint64_t value,
                              uint64_t &separator, PageId &right_page_id);

        bool splitInternalNode(PageId node_page_id, BTreeNode &node,
                               uint64_t separator, PageId new_child_id,
                               size_t child_idx, uint64_t &promoted_key, 
                               PageId &right_page_id);
};

// ===================================================== ...
// ...