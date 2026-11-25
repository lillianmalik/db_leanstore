/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// pool.cpp

// deals with availability of memory frames & loading in pages

#include "leanstore.hpp"
using namespace std;

// constructor
BufferPool::BufferPool(PageStore &storage, size_t capacity) : storage(storage), frames(capacity) {
    // init with requested number of frames
    // (empty)
}

// destructor
BufferPool::~BufferPool() {
    flushAll();
}

bool BufferPool::flushAll() {
    for (size_t i = 0; i < frames.size(); i++) {
        if (!flushFrame(i)) {
            return false;
        }
    }
    return true;
}

Page *BufferPool::fetchPage(PageId id) {
    // is the requested page already in memory?
    auto it = page_table.find(id);

    if (it != page_table.end()) {
        // page is already here
        stats.page_table_hits++;

        size_t frameId = it->second;
        frames[frameId].timestamp = ++access_counter;

        return (&frames[it->second].page);
    }

    // else: not in memory
    stats.page_table_misses++;
    size_t frameId = frames.size();

    // find unused frame
    for (size_t i = 0; i < frames.size(); i++) {
        if (!frames[i].occupied) {
            frameId = i;
            break;
        }
    }

    // else: evict via LRU
    if (frameId == frames.size()) {
        frameId = selectVictim();

        BufferFrame &victim = frames[frameId];
        Page *victim_page = &victim.page;
        PageId victim_id = victim.pg_id;

        // first remove every incoming ptr to the victim
        unswizzleRefsTo(victim_page, victim_id);

        if (!flushFrame(frameId)) {
            return nullptr;
        }

        resident_frames.erase(victim_page);
        page_table.erase(victim_id);
        stats.evictions++;
        victim.occupied = false;
    }

    Page loadedPage{};
    if (!storage.readPage(id, loadedPage.data.data())) {
        return nullptr;
    }

    stats.disk_reads++;

    // fill the frame
    BufferFrame &frame = frames[frameId];
    frame.page = loadedPage;
    frame.pg_id = id;
    frame.occupied = true;
    frame.dirty = false;
    frame.timestamp = ++access_counter;

    page_table[id] = frameId;
    resident_frames[&frame.page] = frameId;
    return (&frame.page);
}

size_t BufferPool::selectVictim() {

    size_t victim = 0;
    for (size_t i = 0; i < frames.size(); i++) {
        if (frames[i].timestamp < frames[victim].timestamp) {
            victim = i;
        }
    }   // cycles through and compares all frames

    return victim;
}

bool BufferPool::getPageId(const Page *page, PageId &id) const {
    if (page == nullptr) {
        return false;
    }

    auto it = resident_frames.find(const_cast<Page*>(page));
    if (it == resident_frames.end()) {
        return false;
    }

    size_t frame_idx = it->second;
    if (frame_idx >= frames.size()) {
        return false;
    }

    const BufferFrame& frame = frames[frame_idx];
    // Verify that the mapping still points to the correct resident frame.
    if (!frame.occupied || &frame.page != page) {
        return false;
    }

    id = frame.pg_id;
    return true;
}

bool BufferPool::unswizzleFrameRefs(BufferFrame &frame) {
    if (!frame.occupied || frame.pg_id == 0) {
        return true;
    }

    auto* node = reinterpret_cast<BTreeNode*>(frame.page.data.data());
    if (node->is_leaf) {
        return true;
    }

    if (node->key_count > MAX_KEYS) {
        return false;
    }

    for (size_t i = 0; i <= node->key_count; i++) {
        TaggedPageRef& ref = node->kids[i];
        if (ref.isNull() || !ref.isSwizzled()) {
            continue;
        }

        PageId child_id = 0;
        if (!getPageId(ref.toPage(), child_id)) {
            return false;
        }
        ref = TaggedPageRef::fromPageId(child_id);
    }

    return true;
}

void BufferPool::unswizzleRefsTo(Page *victim_page, PageId victim_id) {
    for (BufferFrame &frame : frames) {
        if (!frame.occupied || &frame.page == victim_page || frame.pg_id == 0) {
            continue;
        }

        auto* node = reinterpret_cast<BTreeNode*>(frame.page.data.data());
        if (node->is_leaf || node->key_count > MAX_KEYS) {
            continue;
        }

        bool changed = false;
        for (size_t i = 0; i <= node->key_count; i++) {
            TaggedPageRef& ref = node->kids[i];

            if (ref.isSwizzled() && ref.toPage() == victim_page) {
                ref = TaggedPageRef::fromPageId(victim_id);
                changed = true;
            }
        }

        if (changed) {
            // parent page now contains modified references
            frame.dirty = true;
            frame.timestamp = ++access_counter;
        }
    }
}

bool BufferPool::flushFrame(size_t frameId) {
    // sanity check
    if (frameId >= frames.size()) {
        return false;
    }

    BufferFrame &frame = frames[frameId];
    if (!frame.occupied || !frame.dirty) {
        return true;    // nothing to be written, all clear
    }

    // never write process memory addr to disk
    if (!unswizzleFrameRefs(frame)) {
        return false;
    }

    // write to disk
    if (!storage.writePage(frame.pg_id, frame.page.data.data())) {
        return false;
    }

    stats.disk_writes++;
    frame.dirty = false;    // is now synch'd with disk
    return true;
}

void BufferPool::markDirty(PageId id) {
    // look up the page
    auto it = page_table.find(id);
    if (it == page_table.end()) {
        return; // not a resident
    }

    size_t frameId = it->second;
    frames[frameId].dirty = true;
    frames[frameId].timestamp = ++access_counter;
    // updates still count as an access
}

bool BufferPool::allocatePage(PageId &id) {
    return storage.allocatePage(id);
}

Page *BufferPool::fetchChildPage(PageId parent_id, size_t child_idx) {
    // make sure parent is a resident
    Page *parent_page = fetchPage(parent_id);
    if (parent_page == nullptr) {
        return nullptr;
    }

    auto *parent_node = reinterpret_cast<BTreeNode*>(parent_page->data.data());
    if (parent_node->is_leaf || parent_node->key_count > MAX_KEYS || child_idx > parent_node->key_count) {
        return nullptr;
    }

    TaggedPageRef &ref = parent_node->kids[child_idx];
    if (ref.isNull()) {
        return nullptr;
    }

    // swizzled reference: child is already resident
    if (ref.isSwizzled()) {
        Page *child_page = ref.toPage();

        auto resident_it = resident_frames.find(child_page);
        if (resident_it == resident_frames.end()) {
            return nullptr;
        }

        size_t child_frame_id = resident_it->second;
            
        if (child_frame_id >= frames.size()) {
            return nullptr;
        }

        BufferFrame &child_frame = frames[child_frame_id];

        if (!child_frame.occupied || &child_frame.page != child_page) {
            return nullptr;
        }

        stats.swizzle_hits++;
        child_frame.timestamp = ++access_counter;

        auto parent_it = page_table.find(parent_id);
        if (parent_it != page_table.end()) {
            frames[parent_it->second].timestamp = ++access_counter;
        }

        return child_page;
    }

    // unswizzled reference: retrieve the persistent page id
    PageId child_id = ref.toPageId();
    if (!swizzling_enabled) {
        return fetchPage(child_id);
    }

    stats.swizzle_misses++;

    Page* child_page = fetchPage(child_id);
    if (child_page == nullptr) {
        return nullptr;
    }

    // fetching the child may have evicted the parent
    // reacquire the parent instead of using the old pointer
    auto parent_it = page_table.find(parent_id);
    if (parent_it != page_table.end()) {
        BufferFrame &parent_frame = frames[parent_it->second];

        auto *updated_parent = reinterpret_cast<BTreeNode*>(parent_frame.page.data.data());
        if (!updated_parent->is_leaf && child_idx <= updated_parent->key_count) {

            TaggedPageRef &updated_ref = updated_parent->kids[child_idx];

            // only swizzle if the reference still identifies this child
            if (!updated_ref.isSwizzled() && !updated_ref.isNull() && updated_ref.toPageId() == child_id) {
                updated_ref = TaggedPageRef::fromPage(child_page);
                parent_frame.dirty = true;
            }
        }
    }

    return child_page;
}

// clear all cached child ptrs to parent page
void BufferPool::clearSwizzledKids(PageId parent_id) {
    auto it = page_table.find(parent_id);

    if (it == page_table.end()) {
        return;
    }

    BufferFrame &frame = frames[it->second];

    if (!unswizzleFrameRefs(frame)) {
        return;
    }

    frame.dirty = true;
}

bool BufferPool::hasSwizzledChild(PageId parent_id, size_t child_idx) {
    
    auto it = page_table.find(parent_id);
    if (it == page_table.end()) {
        return false;
    }

    auto *node = reinterpret_cast<BTreeNode*>(frames[it->second].page.data.data());
    if (node->is_leaf || node->key_count > MAX_KEYS || child_idx > node->key_count) {
        return false;
    }

    return node->kids[child_idx].isSwizzled();
}

void BufferPool::setSwizzlingEnabled(bool enabled) {
    if (!enabled) {
        for (BufferFrame &frame : frames) {
            if (!unswizzleFrameRefs(frame)) {
                return;
            }
        }
    }

    swizzling_enabled = enabled;
}

void BufferPool::resetStats() {
    stats = {};
}

BufferPoolStats BufferPool::getStats() const {
    return stats;
}