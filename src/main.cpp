/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/

#include "leanstore.hpp"
#include <iostream>
#include <cassert>
#include <cstring>      // memcmp
using namespace std;

// temp testing function(s)
int test_pageStore();
int test_bufferPool();
int test_LRU();
int test_btree();
int test_dynamic_tree_size();
int test_root_splits();
int test_non_root_splits();
int test_inode_splits();
int test_btree_persistence();
int test_swizzling();
void testTaggedPageRef();

int main() {    // ==============================

    int code = 0;

    // tests for pages:
    code = test_pageStore();
    code = test_bufferPool();
    code = test_LRU();

    // tests for btree:
    code = test_btree();
    code = test_dynamic_tree_size();
    code = test_root_splits();
    code = test_non_root_splits();
    code = test_inode_splits();
    code = test_btree_persistence();

    // tests for ptr swizzling:
    code = test_swizzling();

    testTaggedPageRef();

    return code;
}  // ===========================================

int test_LRU() {
    PageStore storage("database.dat");

    // Create three pages on disk.
    Page pg0, pg1, pg2;

    pg0.data.fill('A');
    pg1.data.fill('B');
    pg2.data.fill('C');

    if (!storage.writePage(0, pg0.data.data()) ||
        !storage.writePage(1, pg1.data.data()) ||
        !storage.writePage(2, pg2.data.data())) {

        cerr << "Failed to initialize test pages!" << endl;
        return 1;
    }

    // Create a buffer pool with only TWO frames.
    BufferPool pool(storage, 2);

    // Load pages 0 and 1.
    Page* page0 = pool.fetchPage(0);
    Page* page1 = pool.fetchPage(1);

    if (page0 == nullptr || page1 == nullptr) {
        cerr << "Failed to fetch initial pages!" << endl;
        return 1;
    }

    cout << "Loaded Page 0: " << page0->data[0] << endl;
    cout << "Loaded Page 1: " << page1->data[0] << endl;

    // Modify Page 0.
    page0->data[0] = 'Z';

    // Tell the buffer pool that Page 0 is dirty.
    pool.markDirty(0);

    cout << "Modified Page 0." << endl;

    // Access Page 1 again, making it the most recently used.
    pool.fetchPage(1);

    // Fetch Page 2.
    // Both frames are occupied, so Page 0 should be evicted.
    Page* page2 = pool.fetchPage(2);

    if (page2 == nullptr) {
        cerr << "Failed to fetch Page 2!" << endl;
        return 1;
    }

    cout << "Loaded Page 2: " << page2->data[0] << endl;
    cout << "LRU eviction completed!" << endl;

    // Verify that modified Page 0 was written back to disk.
    Page verifyPage;

    if (!storage.readPage(0, verifyPage.data.data())) {
        cerr << "Failed to read Page 0 from disk!" << endl;
        return 1;
    }

    if (verifyPage.data[0] == 'Z') {
        cout << "Dirty page successfully written back!" << endl;
    } else {
        cerr << "Dirty page writeback failed!" << endl;
        return 1;
    }

    // Flush any remaining dirty pages.
    if (!pool.flushAll()) {
        cerr << "Failed to flush buffer pool!" << endl;
        return 1;
    }

    cout << "Buffer pool tests successful!! :D" << endl;

    return 0;
}

int test_bufferPool() {
    // create page & open db file
    Page pgA;
    Page pgB;
    pgA.data.fill('A');
    pgB.data.fill('B');

    PageStore storage("database.dat");

    // write both pages to disk.

    // write to pg 0
    if(!storage.writePage(0, pgA.data.data())) {
        cout << "Failed to write to pgA!" << endl;
        return 1;
    }

    // write to pg 1
    if(!storage.writePage(1, pgB.data.data())) {
        cout << "Failed to write to pgB!" << endl;
        return 1;
    }

    // Create a buffer pool with two frames.
    BufferPool pool(storage, 2);

    // Fetch both pages.
    Page* pageA = pool.fetchPage(0);
    Page* pageB = pool.fetchPage(1);

    if (pageA == nullptr || pageB == nullptr) {
        cerr << "failed to fetch pages! :(" << endl;
        return 1;
    }

    cout << "Page A: " << pageA->data[0] << endl;
    cout << "Page B: " << pageB->data[0] << endl;

    // Fetch Page 0 again.
    Page* pageA_again = pool.fetchPage(0);

    // Verify that we got the same memory address.
    if (pageA == pageA_again) {
        cout << "buffer pool hit !!! :D" << endl;
    } else {
        cerr << "buffer pool lookup FAILED!" << endl;
        return 1;
    }

    cout << "buffer pool test successful!! :D" << endl;
    return 0;
}

int test_pageStore() {

    // create page & open db file
    Page pg;
    pg.data.fill('A');
    PageStore storage("database.dat");

    // write to pg 0
    if(!storage.writePage(0, pg.data.data())) {
        cout << "Failed to write to pg!" << endl;
        return 1;
    }

    cout << "Page written!! :D" << endl;
    storage.close();

    // reopen db file
    PageStore storage2("database.dat");
    Page loadedPage;

    // read in page 0 into loadedPage
    if (!storage2.readPage(0, loadedPage.data.data())) {
        cout << "Failed to read pg!" << endl;
        return 1;
    }

    // compare via memcmp
    if ((memcmp(pg.data.data(), loadedPage.data.data(), PAGE_SIZE)) == 0) {
        cout << "PAGE CONTENTS MATCH!! :D" << endl;
    } else {
        cout << "pages dont match :(" << endl;
    }

    Page emptyPage;
    if (!storage2.readPage(1, emptyPage.data.data())) {
        cout << "Correctly detected missing page!" << endl;
        return 0;
    }

    return 0;
}

int test_btree() {

    PageStore storage("btree_test.dat");
    // Create a buffer pool with only TWO frames.
    BufferPool pool(storage, 2);
    BPlusTree tree(pool);

    if(!tree.initialize()) {
        cout << "B+ tree intialization failed :(" << endl;
        return 1;
    }

    cout << "\nB+ tree intialization success!! :D" << endl;

    cout << "\nTesting B+ tree insertion and lookup..." << endl;
    // Insert some key/value pairs.
    if (!tree.insert(30, 300) ||
        !tree.insert(10, 100) ||
        !tree.insert(50, 500) ||
        !tree.insert(20, 200) ||
        !tree.insert(40, 400)) {
        cerr << "B+ tree insertion failed :(" << endl;
        return 1;
    }

    cout << "Inserted 5 key/value pairs" << endl;
    // Search for an existing key.
    uint64_t value;

    if (!tree.search(30, value)) {
        cerr << "Could not find key 30 :(" << endl;
        return 1;
    }

    if (value != 300) {
        cerr << "Incorrect value returned :(" << endl;
        return 1;
    }

    cout << "\nSearch successful: 30 -> " << value << endl;

    // Search for a nonexistent key.
    if (tree.search(99, value)) {
        cerr << "Unexpectedly found key 99 :(" << endl;
        return 1;
    }

    cout << "Nonexistent key test successful!" << endl;

    // Test duplicate-key handling.
    if (!tree.insert(30, 999)) {
        cerr << "Duplicate-key update failed :(" << endl;
        return 1;
    }

    if (!tree.search(30, value) || value != 999) {
        cerr << "Duplicate-key update produced incorrect value :(" << endl;
        return 1;
    }

    cout << "Duplicate-key update successful!! :D" << endl;

    PageId allocate_id;

    if (!storage.allocatePage(allocate_id)) {
        cout << "Page allocation failed :(" << endl;
        return 1;
    }

    cout << "Allocated page ID: " << allocate_id << endl;

    Page allocatedPage;

    if (!storage.readPage(allocate_id, allocatedPage.data.data())) {
        cout << "Could not read allocated page :(" << endl;
        return 1;
    }

    if (allocatedPage.data[0] != '\0') {
        cout << "New page was not initialized properly :(" << endl;
        return 1;
    }

    cout << "Page allocation test successful!! :D" << endl;
    return 0;
}


int test_dynamic_tree_size() {
    PageStore storage("tree_resize_test.dat");
    BufferPool pool(storage, 2);

    // Create a separate tree with a capacity of 4.
    BPlusTree small_tree(pool, 4);

    if (!small_tree.initialize()) {
        cout << "Small tree initialization failed :(" << endl;
        return 1;
    }

    // Fill the leaf node.
    if (!small_tree.insert(10, 100) ||
        !small_tree.insert(20, 200) ||
        !small_tree.insert(30, 300) ||
        !small_tree.insert(40, 400)) {
        cout << "Small tree insertion failed :(" << endl;
        return 1;
    }

    cout << "\nInserted 4 keys into a capacity-4 node." << endl;

    // A fifth key should fail for now because splitting isn't implemented.
    if (!small_tree.insert(50, 500)) {
        cout << "Leaf splitting failed D:" << endl;
        return 1;
    }

    cout << "Full-node capacity check successful!" << endl;
    return 0;
}

int test_root_splits() {
    cout << "\nTesting B+ tree leaf splitting..." << endl;

    PageStore storage("root_split_test.dat");
    // Create a buffer pool with only TWO frames.
    BufferPool pool(storage, 2);

    BPlusTree split_tree(pool, 4);

    if (!split_tree.initialize()) {
        cout << "Split tree initialization failed :(" << endl;
        return 1;
    }

    // Insert five keys into a tree with capacity four.
    if (!split_tree.insert(10, 100) ||
        !split_tree.insert(20, 200) ||
        !split_tree.insert(30, 300) ||
        !split_tree.insert(40, 400) ||
        !split_tree.insert(50, 500)) {
        cout << "Leaf splitting or insertion failed :(" << endl;
        return 1;
    }

    cout << "Leaf split completed successfully!" << endl;

    // Verify every key is still searchable.
    uint64_t value;

    for (uint64_t key = 10; key <= 50; key += 10) {
        if (!split_tree.search(key, value) || value != key * 10) {
            cout << "Search failed after splitting for key "
                << key << endl;
            return 1;
        }
    }

    cout << "All five keys found after splitting! :D" << endl;

    // Verify a nonexistent key.
    if (split_tree.search(99, value)) {
        cerr << "Unexpectedly found key 99???" << endl;
        return 1;
    }

    cout << "Leaf splitting tests successful!! :D" << endl;
    return 0;
}

int test_non_root_splits() {

    PageStore storage("nonroot_split_test.dat");
    // Create a buffer pool with only TWO frames.
    BufferPool pool(storage, 2);

    BPlusTree split_tree(pool, 4);

    split_tree.initialize();

    split_tree.insert(10, 100);
    split_tree.insert(20, 200);
    split_tree.insert(30, 300);
    split_tree.insert(40, 400);
    split_tree.insert(50, 500);

    cout << "\nTesting non-root leaf splitting...\n";

    split_tree.insert(60, 600);

    if (!split_tree.insert(70, 700)) {
        cout << "Non-root leaf split failed!\n";
        return 1;
    }

    uint64_t value;

    bool all_found = true;

    for (uint64_t key : {10, 20, 30, 40, 50, 60, 70}) {
        if (!split_tree.search(key, value) || value != key * 10) {
            all_found = false;
            break;
        }
    }

    if (all_found) {
        cout << "All seven keys found after non-root splitting!\n";
    } else {
        cout << "Non-root split verification failed!\n";
    }

    return 0;
}


int test_inode_splits() {
    cout << "\nTesting internal node splitting...\n";

    PageStore storage("internal_split_test.dat");
    BufferPool pool(storage, 10);

    BPlusTree tree(pool, 4);

    if (!tree.initialize()) {
        cout << "Tree initialization failed!\n";
        return 1;
    }

    // Insert enough keys to force multiple leaf splits
    // and eventually an internal-node split.
    const size_t total_keys = 40;

    for (uint64_t key = 1; key <= total_keys; key++) {
        if (!tree.insert(key, key * 100)) {
            cout << "Insertion failed for key: " << key << "\n";
            return 1;
        }
    }

    cout << "Inserted " << total_keys << " keys successfully!\n";

    // Verify that every inserted key can be found.
    for (uint64_t key = 1; key <= total_keys; key++) {
        uint64_t value = 0;

        if (!tree.search(key, value)) {
            cout << "Search failed for key: " << key << "\n";
            return 1;
        }

        if (value != key * 100) {
            cout << "Incorrect value for key: " << key << "\n";
            return 1;
        }
    }

    cout << "All 40 keys found with correct values!\n";

    // Verify that nonexistent keys are not found.
    uint64_t value = 0;

    if (tree.search(100, value)) {
        cout << "Nonexistent key test failed!\n";
        return 1;
    }

    cout << "Nonexistent key test successful!\n";

    // Flush dirty pages before finishing.
    if (!pool.flushAll()) {
        cout << "Buffer pool flush failed!\n";
        return 1;
    }

    cout << "Internal node splitting tests successful!! :D\n";
    return 0;
}

int test_btree_persistence() {
    cout << "\nTesting B+ tree persistence...\n";

    const string filename = "persistence_test.dat";
    const size_t total_keys = 40;

    // First: create a tree and populate it
    {
        PageStore storage(filename);
        BufferPool pool(storage, 10);

        BPlusTree tree(pool, 4);

        if (!tree.initialize()) {
            cout << "Initial tree creation failed!\n";
            return 1;
        }

        for (uint64_t key = 1; key <= total_keys; key++) {
            if (!tree.insert(key, key * 100)) {
                cout << "Insertion failed for key: " << key << "\n";
                return 1;
            }
        }

        cout << "Inserted " << total_keys << " keys successfully!\n";

        if (!pool.flushAll()) {
            cout << "Initial buffer pool flush failed!\n";
            return 1;
        }

        cout << "Tree flushed to disk successfully!\n";
    }

    // Second: reopen the same database file
    {
        PageStore storage(filename);
        BufferPool pool(storage, 10);

        BPlusTree tree(pool, 4);

        if (!tree.initialize()) {
            cout << "Tree reopening failed!\n";
            return 1;
        }

        cout << "Tree reopened successfully!\n";

        // Verify every key and value
        for (uint64_t key = 1; key <= total_keys; key++) {
            uint64_t value = 0;

            if (!tree.search(key, value)) {
                cout << "Search failed for key: " << key << "\n";
                return 1;
            }

            if (value != key * 100) {
                cout << "Incorrect value for key: " << key << "\n";
                return 1;
            }
        }

        cout << "All 40 keys recovered with correct values!\n";

        uint64_t value = 0;

        if (tree.search(100, value)) {
            cout << "Nonexistent key test failed!\n";
            return 1;
        }

        cout << "Nonexistent key test successful!\n";

        if (!pool.flushAll()) {
            cout << "Final buffer pool flush failed!\n";
            return 1;
        }
    }

    cout << "B+ tree persistence tests successful!! :D\n";
    return 0;
}

int test_swizzling() {
    cout << "\nTesting pointer swizzling...\n";

    PageStore storage("swizzling_test.dat");

    // Create three pages for the test.
    Page parent_page, child_page, extra_page;

    BTreeNode parent_node{};
    parent_node.is_leaf = false;
    parent_node.key_count = 0;
    parent_node.kids[0] = TaggedPageRef::fromPageId(2);

    std::memcpy(
        parent_page.data.data(),
        &parent_node,
        sizeof(BTreeNode)
    );

    child_page.data.fill('C');
    extra_page.data.fill('E');

    if (!storage.writePage(1, parent_page.data.data()) ||
        !storage.writePage(2, child_page.data.data()) ||
        !storage.writePage(3, extra_page.data.data())) {

        cerr << "Failed to initialize test pages!\n";
        return 1;
    }

    // Use two frames so we can test eviction.
    BufferPool pool(storage, 2);

    // Load the parent page.
    Page* parent = pool.fetchPage(1);

    if (parent == nullptr) {
        cerr << "Failed to fetch parent page!\n";
        return 1;
    }

    cout << "Parent page loaded successfully!\n";

    // Fetch the child through the pointer-swizzling method.
    Page* child = pool.fetchChildPage(1, 0);

    if (child == nullptr) {
        cerr << "Failed to fetch child page!\n";
        return 1;
    }

    if (!pool.hasSwizzledChild(1, 0)) {
        cerr << "Child pointer was not cached!\n";
        return 1;
    }

    cout << "Child pointer cached successfully!\n";

    // Fetch the same child again.
    Page* child_again = pool.fetchChildPage(1, 0);

    if (child_again != child) {
        cerr << "Cached child pointer was not reused!\n";
        return 1;
    }

    cout << "Cached child pointer reused successfully!\n";

    // Make the parent more recently used than the child.
    pool.fetchPage(1);

    // Fetching another page should evict the child.
    Page* extra = pool.fetchPage(3);

    if (extra == nullptr) {
        cerr << "Failed to fetch extra page!\n";
        return 1;
    }

    // The cached pointer should have been invalidated.
    if (pool.hasSwizzledChild(1, 0)) {
        cerr << "Cached child pointer was not invalidated!\n";
        return 1;
    }

    cout << "Cached pointer invalidated after eviction!\n";

    cout << "Pointer swizzling tests successful!! :D\n";
    return 0;    
}

void testTaggedPageRef() {
    // test PageId encoding
    PageId id = 42;
    TaggedPageRef page_id_ref = TaggedPageRef::fromPageId(id);

    assert(!page_id_ref.isSwizzled());
    assert(page_id_ref.toPageId() == id);

    // test resident pointer encoding
    Page page;
    TaggedPageRef pointer_ref = TaggedPageRef::fromPage(&page);

    assert(pointer_ref.isSwizzled());
    assert(pointer_ref.toPage() == &page);

    // test null representation
    TaggedPageRef null_ref;

    assert(null_ref.isNull());
    assert(!null_ref.isSwizzled());

    cout << "TaggedPageRef tests passed!" << endl;
}