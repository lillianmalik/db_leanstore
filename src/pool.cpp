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

bool BufferPool::flushAll() {
    for (size_t i = 0; i < frames.size(); i++) {
        if (!flushFrame(i)) {
            return false;
        }
    }
    return true;
}

// destructor
BufferPool::~BufferPool() {
    flushAll();
}

Page *BufferPool::fetchPage(PageId id) {
    // is the requested page already in memory?
    auto it = page_table.find(id);

    if (it != page_table.end()) {
        // page is already here
        size_t frameId = it->second;
        frames[frameId].timestamp = ++access_counter;

        return (&frames[it->second].page);
    }

    // else: not in memory
    size_t frameId = frames.size();

    for (size_t i = 0; i < frames.size(); i++) {
        if (!frames[i].occupied) {
            frameId = i;
            break;
        }
    }

    if (frameId == frames.size()) {
        frameId = selectVictim();

        // if it's been modified, write back
        if (!flushFrame(frameId)) {
            return nullptr;
        }

        Page *victim_page = &frames[frameId].page;

        for (BufferFrame &frame : frames) {
            auto it = frame.swizzled_kids.begin();

            while (it != frame.swizzled_kids.end()) {
                
                if (it->second == victim_page) {
                    it = frame.swizzled_kids.erase(it);
                } else {
                    ++it;
                }
            }
        }

        // remove old page
        page_table.erase(frames[frameId].pg_id);
    }

    Page loadedPage;
    if (!storage.readPage(id, loadedPage.data.data())) {
        return nullptr;
    }

    // fill the frame
    BufferFrame &frame = frames[frameId];

    // first clear any cached ptrs
    // could have previously belonged to another parent
    frame.swizzled_kids.clear();

    frame.page = loadedPage;
    frame.pg_id = id;
    frame.occupied = true;
    frame.dirty = false;
    frame.timestamp = ++access_counter;

    page_table[id] = frameId;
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

bool BufferPool::flushFrame(size_t frameId) {
    // sanity check
    if (frameId >= frames.size()) {
        return false;
    }

    BufferFrame &frame = frames[frameId];

    if (!frame.occupied || !frame.dirty) {
        return true;    // nothing to be written, all clear
    }

    // write to disk
    if (!storage.writePage(frame.pg_id, frame.page.data.data())) {
        return false;
    }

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

Page *BufferPool::fetchChildPage(PageId parent_id, size_t child_idx, PageId child_id) {
    auto parent_it = page_table.find(parent_id);    // is it in memory?

    if (parent_it != page_table.end()) {
        BufferFrame &parent = frames[parent_it->second];

        auto child_it = parent.swizzled_kids.find(child_idx);

        if (child_it != parent.swizzled_kids.end()) {
            Page *cached_page = child_it->second;

            // confirm ptr still belongs to frame
            for (BufferFrame &frame : frames) {
                if (frame.occupied && &frame.page == cached_page) {
                    parent.timestamp = ++access_counter;
                    frame.timestamp = ++access_counter;
                    return cached_page;
                }
            }

            // ptr was not valid, remove it
            parent.swizzled_kids.erase(child_it);
        }
    }

    // no cached ptr -> fetch child normally

    Page *child_page = fetchPage(child_id);

    if (child_page == nullptr) {
        return nullptr;
    }

    parent_it = page_table.find(parent_id);

    if (parent_it != page_table.end()) {
        BufferFrame &parent = frames[parent_it->second];
        parent.swizzled_kids[child_idx] = child_page;
    }

    return child_page;
}

// clear all cached child ptrs to parent page
void BufferPool::clearSwizzledKids(PageId parent_id) {
    auto it = page_table.find(parent_id);

    if (it == page_table.end()) {
        return;
    }

    frames[it->second].swizzled_kids.clear();
}

bool BufferPool::hasSwizzledChild(PageId parent_id, size_t child_idx) {
    auto it = page_table.find(parent_id);

    if (it == page_table.end()) {
        return false;
    }

    BufferFrame &parent = frames[it->second];

    return (parent.swizzled_kids.find(child_idx) != parent.swizzled_kids.end());
}