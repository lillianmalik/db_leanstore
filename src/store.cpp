/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/
// store.cpp

// handles reads and writes to the database

#include "leanstore.hpp"
using namespace std;

// constructor
PageStore::PageStore(const string &filename) {

    // attempt to open existing db file
    // allow reading and writing + treat contents as raw bytes
    file.open(filename, ios::in | ios::out | ios::binary);

    // if file doesn't exist, create it
    if (!file.is_open()) {
        ofstream createFile(filename, ios::binary);
        createFile.close();

        file.open(filename, ios::in | ios::out | ios::binary);
    }

    // initialize page 0 if it's a brand new database
    file.clear();
    file.seekg(0, ios::end);

    if (file.tellg() == 0) {
        Page metadata_page{};

        if (!writePage(0, metadata_page.data.data())) {
            cout << "Failed to initialize metadata page :(" << endl;
        }
    }
}

// destructor
PageStore::~PageStore() {
    close();
}

// =============================== HELPERS

bool PageStore::calculateOffset(PageId id, streamoff &offset) const {
    // offset = id * PAGE_SIZE

    PageId num = static_cast<PageId>(numeric_limits<streamoff>::max() / PAGE_SIZE);

    if (id > num) {
        return false;   // check for overflow
    }

    offset = static_cast<streamoff>(id * PAGE_SIZE);
    return true;
}

bool PageStore::readPage(PageId id, void *buff) {
    streamoff offset;

    // calc where page begins in file (offset)
    if (!calculateOffset(id, offset)) {
        return false;   // doesn't exist
    }

    file.clear();       // clear stream errors
    file.seekg(offset); // get back to position

    if (!file) {
        return false;
    }

    // read contents into buffer variable
    file.read(static_cast<char*>(buff), PAGE_SIZE);

    if (file.gcount() == static_cast<streamsize>(PAGE_SIZE)) {
        return true;    // read full page
    } else {
        return false;
    }
}

bool PageStore::writePage(PageId id, const void *buff) {
    streamoff offset;

    // calc where page begins in file (offset)
    if (!calculateOffset(id, offset)) {
        return false;   // doesn't exist
    }

    file.clear();       // clear stream errors
    file.seekp(offset); // put back to position

    if (!file) {
        return false;
    }

    file.write(static_cast<const char*>(buff), PAGE_SIZE);
    file.flush();   // flush to os for sanity purposes

    if (file) {     // success?
        return true;
    } else {
        return false;
    }
}

bool PageStore::initialize_next_page() {
    file.clear();
    file.seekg(0, ios::end);

    if (!file) {
        return false;
    }

    streamoff file_size = file.tellg();

    if (file_size < 0) {
        return false;
    }

    PageId used_pages = file_size / PAGE_SIZE;

    if (file_size % PAGE_SIZE != 0) {
        used_pages++;   // round up if part way through
    }

    // page 0 reserved for metadata about the tree
    next_page_id = (used_pages < 1) ? 1 : used_pages;

    return true;
}

bool PageStore::allocatePage(PageId &id) {
    if (!initialize_next_page()) {
        return false;
    }

    if (next_page_id == numeric_limits<PageId>::max()) {
        return false;   // avoid overflowing the page id
    }

    Page newPage{}; // init with 0's

    if (!writePage(next_page_id, newPage.data.data())) {
        return false;   // write immediately to reserve page
    }

    id = next_page_id;
    next_page_id++;

    return true;
}

void PageStore::close() {
    if (file.is_open()) {
        file.close();
    }
}