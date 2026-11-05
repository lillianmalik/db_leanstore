/*
    Lillian Malik -- lam22g
    COP5725 Databases Semester Project
    Leanstore Implementation -- Fall 2026
*/

#include "leanstore.hpp"
#include <iostream>
#include <cstring>      // memcmp
using namespace std;

// temp testing function(s)
int test_pageStore();


int main() {    // ==============================

    int code = 0;
    // code = test_pageStore();

    return code;
}  // ===========================================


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