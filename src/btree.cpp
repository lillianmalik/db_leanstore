/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// btree.cpp

// deals with insertion, lookup, and node splitting

#include "leanstore.hpp"
#include <cstring>

// metadata helpers
constexpr uint64_t TREE_MAGIC = 0x4250545245453031; // page 0

struct treeMetaData {
    uint64_t magic = 0;     // magic number
    PageId root_page_id = 0;
};

bool saveTreeMetaData(BufferPool &pool, PageId root_page_id) {
    Page *page = pool.fetchPage(0);

    if (page == nullptr) {
        return false;
    }

    treeMetaData metaData{};
    metaData.magic = TREE_MAGIC;
    metaData.root_page_id = root_page_id;

    memcpy(page->data.data(), &metaData, sizeof(treeMetaData));

    pool.markDirty(0);

    return true;
}

BPlusTree::BPlusTree(BufferPool &pool, size_t max_keys) : pool(pool), root_page_id(0), max_keys(max_keys) {

}

bool BPlusTree::insert(uint64_t key, uint64_t value) {
    /*  VISUAL:
        Keys:   [ 10, 30, 50 ]
        Values: [ A,  B,  C ]

        (insert 20)
        Keys:   [ 10, 20, 30, 50 ]
        Values: [ A,   ,  B,  C ]
    */

    PageId current_page_id = root_page_id;
    Page *current_page = pool.fetchPage(current_page_id);
    if (current_page == nullptr) {
        return false;
    }

    auto *current_node = reinterpret_cast<BTreeNode*>(current_page->data.data());
    vector<PathEntry> path;

    // traverse through resident Page* values
    // PageIds are kept only for split propagation and buffer-pool metadata
    while (!current_node->is_leaf) {
        if (current_node->key_count > MAX_KEYS) {
            return false;
        }

        size_t child_idx = 0;
        while (child_idx < current_node->key_count && key >= current_node->keys[child_idx]) {
            child_idx++;
        }

        // keep a safe, unswizzled snapshot for split propogation
        BTreeNode parent_copy = *current_node;
        for (size_t i = 0; i <= parent_copy.key_count; i++) {
            TaggedPageRef &child_ref = parent_copy.kids[i];
            if (child_ref.isNull()) {
                return false;
            }
            if (child_ref.isSwizzled()) {
                PageId child_page_id = 0;
                if (!pool.getPageId(child_ref.toPage(), child_page_id)) {
                    return false;
                }
                child_ref = TaggedPageRef::fromPageId(child_page_id);
            }
        }

        // remember the parent for splits
        path.push_back({current_page_id, parent_copy, child_idx});

        PageId child_page_id = 0;
        Page *child_page = pool.fetchChildPage(current_page, child_idx, child_page_id);
        if (child_page == nullptr || child_page_id == 0) {
            return false;
        }

        // the parent ptr may have been invalidated by child fetch/eviction
        // here onward use returned child page
        current_page = child_page;
        current_page_id = child_page_id;
        current_node = reinterpret_cast<BTreeNode*>(current_page->data.data());
    }

    if (current_node->key_count > max_keys || current_node->key_count > MAX_KEYS) {
        return false;
    }

    // reached a leaf, and our parent is now properly mapped
    // structural ops may allocate/fetch pages and evict the current
    // frame, so use leaf copy from this point onward
    BTreeNode leaf = *current_node;
    const PageId leaf_page_id = current_page_id;

    size_t spot = 0;
    while (spot < leaf.key_count && leaf.keys[spot] < key) {
        spot++;
    }

    // update existing key if it already exists
    if (spot < leaf.key_count && leaf.keys[spot] == key) {
        leaf.values[spot] = value;
        return saveNode(leaf_page_id, leaf);
    }

    // split leaf if it's full
    if (leaf.key_count >= max_keys) {
        // root leaf has it's own method
        if (leaf_page_id == root_page_id) {
            return splitRootLeaf(leaf, key, value);
        }

        // non-root split:
        uint64_t separator = 0;
        PageId right_page_id = 0;
        if (!splitNonRootLeaf(leaf_page_id, leaf, key, value, separator, right_page_id)) {
            return false;
        }

        while (!path.empty()) {
            // propogate the split upward through the path
            PathEntry parent_entry = path.back();
            path.pop_back();

            BTreeNode &parent = parent_entry.node;

            if (parent.key_count < max_keys) {
                // if it has space
                for (size_t i = parent.key_count; i > parent_entry.child_idx; i--) {
                    parent.keys[i] = parent.keys[i - 1];
                }
                for (size_t i = parent.key_count + 1; i > parent_entry.child_idx + 1; i--) {
                    parent.kids[i] = parent.kids[i - 1];
                }

                // insert separator and new child
                parent.keys[parent_entry.child_idx] = separator;
                parent.kids[parent_entry.child_idx + 1] = TaggedPageRef::fromPageId(right_page_id);
                parent.key_count++;
                return saveNode(parent_entry.page_id, parent);
            }

            uint64_t promoted_key = 0;
            PageId new_right_page_id = 0;
            if (!splitInternalNode(parent_entry.page_id, parent, separator, right_page_id,
                                   parent_entry.child_idx, promoted_key, new_right_page_id)) {
                return false;
            }

            // pass promoted key and right node up
            separator = promoted_key;
            right_page_id = new_right_page_id;
        }

        // every prior inode is full
        // so create a new root above
        BTreeNode new_root{};
        new_root.is_leaf = false;
        new_root.key_count = 1;
        new_root.keys[0] = separator;
        new_root.kids[0] = TaggedPageRef::fromPageId(root_page_id);
        new_root.kids[1] = TaggedPageRef::fromPageId(right_page_id);

        PageId new_root_page_id;
        if (!pool.allocatePage(new_root_page_id)) {
            return false;
        }

        if (!saveNode(new_root_page_id, new_root)) {
            return false;
        }

        root_page_id = new_root_page_id;
        return saveTreeMetaData(pool, root_page_id);
    }

    // leaf has room! insert normally
    for (size_t i = leaf.key_count; i > spot; i--) {
        leaf.keys[i] = leaf.keys[i - 1];
        leaf.values[i] = leaf.values[i - 1];
    }

    leaf.keys[spot] = key;
    leaf.values[spot] = value;
    leaf.key_count++;

    return saveNode(leaf_page_id, leaf);
}

bool BPlusTree::search(uint64_t key, uint64_t &value) {
    // Note: linear search
    // only 128 keys per node (MAX_KEYS)

    // start at the root and work our way down
    PageId current_page_id = root_page_id;
    Page *current_page = pool.fetchPage(current_page_id);

    if (current_page == nullptr) {
        return false;
    }

    BTreeNode *current_node = reinterpret_cast<BTreeNode*>(current_page->data.data());

    // traverse until we reach a leaf
    while (!current_node->is_leaf) {
        if (current_node->key_count > MAX_KEYS) {
            return false;
        }

        // find the current node's child
        size_t child_idx = 0;
        while (child_idx < current_node->key_count && key >= current_node->keys[child_idx]) {
            // note: a key equal to the separator -> right child
            child_idx++;
        }

        PageId child_page_id = 0;
        Page *child_page = pool.fetchChildPage(current_page, child_idx, child_page_id);
        if (child_page == nullptr || child_page_id == 0) {
            return false;
        }

        // no loadNode()/fetchPage(PageId) here -> traversal follows ptr
        current_page = child_page;
        current_page_id = child_page_id;
        current_node = reinterpret_cast<BTreeNode*>(current_page->data.data());
    }

    if (current_node->key_count > MAX_KEYS) {
        return false;
    }

    // search leaf for key
    for (size_t i = 0; i < current_node->key_count; i++) {
        if (current_node->keys[i] == key) {
            value = current_node->values[i];
            return true;
        }
    }

    return false;
}

bool BPlusTree::loadNode(PageId id, BTreeNode &node) {
    
    Page *page = pool.fetchPage(id);
    if (page == nullptr) {
        return false;
    }

    memcpy(&node, page->data.data(), sizeof(BTreeNode));

    if (!node.is_leaf) {
        // local copies must never retain resident ptrs
        for (size_t i = 0; i <= node.key_count; i++) {
            TaggedPageRef &ref = node.kids[i];

            if (ref.isNull()) {
                return false;
            }
            if (ref.isSwizzled()) {
                PageId child_id = 0;

                if (!pool.getPageId(ref.toPage(), child_id)) {
                    return false;
                }

                ref = TaggedPageRef::fromPageId(child_id);
            }
        }
    }

    return true;
}

bool BPlusTree::saveNode(PageId id, const BTreeNode &node) {
    
    Page *page = pool.fetchPage(id);
    if (page == nullptr) {
        return false;
    }

    BTreeNode disk_node = node;
    if (disk_node.key_count > MAX_KEYS) {
        return false;
    }

    // normalize child refs before copying
    if (!disk_node.is_leaf) {
        for (size_t i = 0; i <= disk_node.key_count; i++) {
            TaggedPageRef &ref = disk_node.kids[i];
            if (ref.isNull()) {
                return false;
            }

            if (ref.isSwizzled()) {
                PageId child_id = 0;
                if (!pool.getPageId(ref.toPage(), child_id)) {
                    return false;
                }

                ref = TaggedPageRef::fromPageId(child_id);
            }
        }
    }

    memcpy(page->data.data(), &disk_node, sizeof(BTreeNode));
    pool.markDirty(id);

    return true;
}

bool BPlusTree::initialize() {
    // first check if database alr has tree metadata
    Page *metadata_page = pool.fetchPage(0);

    if (metadata_page == nullptr) {
        return false;
    }

    treeMetaData metadata{};

    memcpy(&metadata, metadata_page->data.data(), sizeof(treeMetaData));

    if (metadata.magic == TREE_MAGIC) {
        root_page_id = metadata.root_page_id;
        if (root_page_id == 0) {
            return false;
        }

        // verify saved root can be loaded
        BTreeNode root{};
        return loadNode(root_page_id, root);
    }

    if (metadata.magic != 0) {
        return false;   // unexpected metadata shouldn't be overwritten
        // should realistically only be 0 or TREE_MAGIC though
    }

    // new database
    PageId new_root;

    if (!pool.allocatePage(new_root)) {
        return false;
    }

    root_page_id = new_root;

    BTreeNode root{};
    root.is_leaf = true;
    root.key_count = 0;

    if(!saveNode(root_page_id, root)) {
        return false;   // save node failed
    }

    return saveTreeMetaData(pool, root_page_id);
}

bool BPlusTree::splitRootLeaf(BTreeNode &node, uint64_t key, uint64_t value) {
    // temp arrays to hold existing entries
    
    uint64_t temp_keys[MAX_KEYS + 1]{};
    uint64_t temp_values[MAX_KEYS + 1]{};

    size_t spot = 0;

    while (spot < node.key_count && node.keys[spot] < key) {
        spot++;
    }

    // insert existing entries into temp arrays
    // leaving one open for new entry
    for (size_t i = 0; i < spot; i++) {
        temp_keys[i] = node.keys[i];
        temp_values[i] = node.values[i];
    }

    temp_keys[spot] = key;
    temp_values[spot] = value;

    for (size_t i = spot; i < node.key_count; i++) {
        temp_keys[i + 1] = node.keys[i];
        temp_values[i + 1] = node.values[i];
    }

    size_t total = node.key_count + 1;
    size_t left_count = total / 2;
    size_t right_count = total - left_count; // note: integer division

    BTreeNode right{};
    right.is_leaf = true;
    right.key_count = right_count;
    right.next_leaf = node.next_leaf;

    for (size_t i = 0; i < right_count; i++) {
        right.keys[i] = temp_keys[left_count + i];
        right.values[i] = temp_values[left_count + i];
    }

    PageId right_page_id;
    if (!pool.allocatePage(right_page_id)) {
        return false;
    }

    // update existing root node to become left leaf
    node.key_count = left_count;
    node.next_leaf = right_page_id;

    for (size_t i = 0; i < left_count; i++) {
        node.keys[i] = temp_keys[i];
        node.values[i] = temp_values[i];
    }

    // new internal root
    BTreeNode new_root{};
    new_root.is_leaf = false;
    new_root.key_count = 1;

    // first key in the right leaf is the separator key
    new_root.keys[0] = right.keys[0];

    // point to new root of its kids
    new_root.kids[0] = TaggedPageRef::fromPageId(root_page_id);
    new_root.kids[1] = TaggedPageRef::fromPageId(right_page_id);

    PageId new_root_page_id;

    if (!pool.allocatePage(new_root_page_id)) {
        return false;   // allocate a proper page for the new root
    }

    if (!saveNode(right_page_id, right)) {
        return false;   // save split
    }

    if (!saveNode(new_root_page_id, new_root)) {
        return false;   // save new root
    }

    if (!saveNode(root_page_id, node)) {
        return false;   // replace old root with left node (split)
    }

    root_page_id = new_root_page_id;    // finalize changes
    return saveTreeMetaData(pool, root_page_id);
}

bool BPlusTree::splitNonRootLeaf(PageId leaf_page_id, BTreeNode &leaf,
                              uint64_t key, uint64_t value,
                              uint64_t &separator, PageId &right_page_id) {
    // temp arrays
    uint64_t temp_keys[MAX_KEYS + 1]{};
    uint64_t temp_values[MAX_KEYS + 1]{};

    size_t spot = 0;

    while (spot < leaf.key_count && leaf.keys[spot] < key) {
        spot++;
    }

    // insert existing entries into temp arrays
    // leaving one open for new entry
    for (size_t i = 0; i < spot; i++) {
        temp_keys[i] = leaf.keys[i];
        temp_values[i] = leaf.values[i];
    }

    temp_keys[spot] = key;
    temp_values[spot] = value;

    for (size_t i = spot; i < leaf.key_count; i++) {
        temp_keys[i + 1] = leaf.keys[i];
        temp_values[i + 1] = leaf.values[i];
    }

    size_t total = leaf.key_count + 1;
    size_t left_count = total / 2;
    size_t right_count = total - left_count; // note: integer division

    BTreeNode right_leaf{};
    right_leaf.is_leaf = true;
    right_leaf.key_count = right_count;
    right_leaf.next_leaf = leaf.next_leaf;

    // copy right half of entries
    for (size_t i = 0; i < right_count; i++) {
        right_leaf.keys[i] = temp_keys[left_count + i];
        right_leaf.values[i] = temp_values[left_count + i];
    }

    if (!pool.allocatePage(right_page_id)) {
        return false;
    }

    leaf.next_leaf = right_page_id;
    leaf.key_count = left_count;

    // copy left half
    for (size_t i = 0; i < left_count; i++) {
        leaf.keys[i] = temp_keys[i];
        leaf.values[i] = temp_values[i];
    }

    separator = right_leaf.keys[0];

    if (!saveNode(leaf_page_id, leaf)) {
        return false;
    }

    if (!saveNode(right_page_id, right_leaf)) {
        return false;
    }

    return true;
}

bool BPlusTree::splitInternalNode(PageId node_page_id, BTreeNode &node,
                               uint64_t separator, PageId new_child_id,
                               size_t child_idx, uint64_t &promoted_key, 
                               PageId &right_page_id) {
    if (node.is_leaf || node.key_count != max_keys) {
        return false;   // should be a FULL inode
    }

    if (child_idx > node.key_count) {
        return false;   // invalid position for separator
    }

    // temp arrays (again)
    uint64_t temp_keys[MAX_KEYS + 1]{};
    PageId temp_kids[MAX_KEYS + 2]{};

    // insert separator
    for (size_t i = 0; i < child_idx; i++) {
        temp_keys[i] = node.keys[i];
    }
    temp_keys[child_idx] = separator;

    for (size_t i = child_idx; i < node.key_count; i++) {
        temp_keys[i + 1] = node.keys[i];
    }

    // new right child into temp array
    for (size_t i = 0; i <= child_idx; i++) {
        temp_kids[i] = node.kids[i].toPageId();
    }
    temp_kids[child_idx + 1] = new_child_id;

    for (size_t i = child_idx + 1; i <= node.key_count; i++) {
        temp_kids[i + 1] = node.kids[i].toPageId();
    }

    // find separator key to send up to parent
    size_t total_keys = node.key_count + 1;
    size_t middle = total_keys / 2;
    promoted_key = temp_keys[middle];

    size_t left_count = middle;
    size_t right_count = total_keys - middle - 1;

    // new inode
    BTreeNode right_node{};
    right_node.is_leaf = false;
    right_node.key_count = right_count;

    for (size_t i = 0; i < right_count; i++) {
        right_node.keys[i] = temp_keys[middle + 1 + i];
    }

    for (size_t i = 0; i <= right_count; i++) {
        right_node.kids[i] = TaggedPageRef::fromPageId(temp_kids[middle + 1 + i]);
    }

    if (!pool.allocatePage(right_page_id)) {
        return false;
    }

    BTreeNode left_node{};    // original node -> left node
    left_node.is_leaf = false;
    left_node.key_count = left_count;

    for (size_t i = 0; i < left_count; i++) {
        left_node.keys[i] = temp_keys[i];
    }

    for (size_t i = 0; i <= left_count; i++) {
        left_node.kids[i] = TaggedPageRef::fromPageId(temp_kids[i]);
    }

    node = left_node;

    if (!saveNode(node_page_id, node)) {
        return false;
    }

    if (!saveNode(right_page_id, right_node)) {
        return false;
    }

    return true;
}