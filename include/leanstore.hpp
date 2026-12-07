/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// leanstore.h
#pragma once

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
#include <stdexcept>
using namespace std;

// ===================================================== BASIC DATA TYPES

// paging
using PageId = uint64_t;
constexpr size_t PAGE_SIZE = 4096;  // compile time const

struct alignas(8) Page {    // alignas(8) to make using lowest ptr bits as a tag safe
    array<char, PAGE_SIZE> data{};
};

// represents either a persistent page id or a resident page ptr
// lowest bit: 0 = page id, 1 = resident pointer
class TaggedPageRef {
    private:
        uint64_t raw_ = 0;
        explicit TaggedPageRef(uint64_t raw) : raw_(raw) {}
        static constexpr uint64_t TAG_BIT = 1ULL;
        static constexpr uint64_t TAG_MASK = 1ULL;

    public:
        TaggedPageRef() = default;
        static TaggedPageRef fromPageId(PageId id) {
            // page 0 is reserved for metadata, so it cannot be a child reference
            if (id == 0) {
                throw invalid_argument("Page ID 0 cannot be a child reference");
            }

            if (id > (numeric_limits<uint64_t>::max() >> 1)) {
                throw overflow_error("PageId exceeds tagged reference capacity");
            }

            return TaggedPageRef(id << 1);
        }

        static TaggedPageRef fromPage(Page* page) {
            if (page == nullptr) {
                throw invalid_argument("Cannot swizzle a null page pointer");
            }

            uintptr_t address = reinterpret_cast<uintptr_t>(page);
            if ((address & TAG_MASK) != 0) {
                throw invalid_argument("Page pointer is not sufficiently aligned");
            }

            return TaggedPageRef(static_cast<uint64_t>(address) | TAG_BIT);
        }

        bool isSwizzled() const {
            return (raw_ & TAG_MASK) != 0;
        }

        bool isNull() const {
            return raw_ == 0;
        }

        PageId toPageId() const {
            if (isNull()) {
                throw logic_error("Cannot read PageId from a null reference");
            }

            if (isSwizzled()) {
                throw logic_error("Cannot read PageId from a swizzled reference");
            }

            return raw_ >> 1;
        }

        Page* toPage() const {
            if (!isSwizzled()) {
                throw logic_error("Cannot read Page* from an unswizzled reference");
            }

            uintptr_t address = static_cast<uintptr_t>(raw_ & ~TAG_MASK);
            return reinterpret_cast<Page*>(address);
        }

        uint64_t raw() const {
            return raw_;
        }
};

static_assert(sizeof(Page) == PAGE_SIZE, "Page must be exactly PAGE_SIZE bytes");
static_assert(alignof(Page) >= 2, "Page must be aligned for pointer tagging");
static_assert(sizeof(TaggedPageRef) == sizeof(uint64_t), "TaggedPageRef must occupy exactly 8 bytes");
static_assert(is_trivially_copyable<TaggedPageRef>::value, "TaggedPageRef must be trivially copyable");


struct BufferFrame {
    Page page;              // contents
    PageId pg_id = 0;       // id of page stored in frame
    bool occupied = false;  // frame in use?
    bool dirty = false;     // page modified?
    uint64_t timestamp = 0; // last accessed (for LRU)
};

// ===================================================== STORAGE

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

// tracks buffer pool activity during benchmarks
struct BufferPoolStats {
    uint64_t page_table_hits = 0;
    uint64_t page_table_misses = 0;
    uint64_t disk_reads = 0;
    uint64_t disk_writes = 0;
    uint64_t evictions = 0;
    uint64_t swizzle_hits = 0;    uint64_t swizzle_misses = 0;
};

class BufferPool {
    public:
        // constructor
        BufferPool(PageStore &storage, size_t capacity);
        // destructor
        ~BufferPool();
        
        Page *fetchPage(PageId id);
        void markDirty(PageId id);

        // resolve a child using the resident parent page directly
        // output PageId is the child's persistent identity, even on a swizzle hit
        Page *fetchChildPage(Page *parent_page, size_t child_idx, PageId &child_id);
        // for callers that only have a parent PageId
        Page *fetchChildPage(PageId parent_id, size_t child_idx);
        bool getPageId(const Page *page, PageId &id) const;

        void clearSwizzledKids(PageId parent_id);
        bool hasSwizzledChild(PageId parent_id, size_t child_idx);

        bool flushAll();    // for destructor
        bool allocatePage(PageId &id);

        // benchmark config and stats
        void setSwizzlingEnabled(bool enabled);
        void resetStats();
        BufferPoolStats getStats() const;

    private:
        PageStore &storage; // disk
        vector<BufferFrame> frames;
        unordered_map<PageId, size_t> page_table;
        unordered_map<Page*, size_t> resident_frames;   // for quicker lookups

        uint64_t access_counter = 0;
        size_t selectVictim();
        bool flushFrame(size_t frameId);    // write dirty frame back to disk

        void unswizzleRefsTo(Page *victim_page, PageId victim_id);
        bool unswizzleFrameRefs(BufferFrame &frame);
        
        // for benchmarking
        bool swizzling_enabled = true;
        BufferPoolStats stats{};    
};

// ===================================================== INDEX

// nodes
constexpr size_t MAX_KEYS = 128;    // capped for performance

struct BTreeNode {
    bool is_leaf = true;
    uint16_t key_count = 0;

    PageId next_leaf = 0;   // links leaf to leaf

    uint64_t keys[MAX_KEYS]{};
    uint64_t values[MAX_KEYS]{};

    TaggedPageRef kids[MAX_KEYS + 1]{};
};

static_assert(sizeof(BTreeNode) <= PAGE_SIZE, "BTreeNode must fit inside a database page");
static_assert(is_trivially_copyable<BTreeNode>::value, "BTreeNode must be safe to copy into a page");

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