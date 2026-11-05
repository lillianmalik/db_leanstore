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

void PageStore::close() {
    if (file.is_open()) {
        file.close();
    }
}