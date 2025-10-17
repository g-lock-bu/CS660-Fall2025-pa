#include <db/Database.hpp>
#include <db/HeapFile.hpp>
#include <db/HeapPage.hpp>
#include <stdexcept>

using namespace db;

HeapFile::HeapFile(const std::string &name, const TupleDesc &td) : DbFile(name, td) {
}

void HeapFile::insertTuple(const Tuple &t) {
    if (getNumPages() > 0) {
        size_t pageIndex = getNumPages() - 1;
        Page currentPage;

        readPage(currentPage, pageIndex);
        HeapPage hp(currentPage, td);
        if (hp.insertTuple(t)) {
            writePage(currentPage, pageIndex);
            return;
        }
    }

    Page freshPage{};
    HeapPage freshHeap(freshPage, td);
    if (!freshHeap.insertTuple(t)) {
        throw std::runtime_error("insert tuple failed");
    }
    writePage(freshPage, getNumPages());
}

void HeapFile::deleteTuple(const Iterator &it) {
    if (it.page >= getNumPages()) {
        throw std::out_of_range("delete tuple failed: page index out of range");
    }
    Page page;
    readPage(page, it.page);
    HeapPage hp(page, td);
    hp.deleteTuple(it.slot);
    writePage(page, it.page);
}

Tuple HeapFile::getTuple(const Iterator &it) const {
    if (it.page >= getNumPages()) {
        throw std::out_of_range("get tuple failed: page index out of range");
    }
    Page page;
    readPage(page, it.page);
    HeapPage hp(page, td);
    if (it.slot >= hp.end() || hp.empty(it.slot)) {
        throw std::runtime_error("get tuple failed: empty or invalid slot");
    }
    return hp.getTuple(it.slot);
}

void HeapFile::next(Iterator &it) const {
    if (it.page >= getNumPages()) {
        return;
    }

    size_t pIndex = it.page;
    size_t sIndex = it.slot;

    while (pIndex < getNumPages()) {
        Page pageObj;
        readPage(pageObj, pIndex);
        HeapPage heapPg(pageObj, td);

        // Trying within the same page first
        heapPg.next(sIndex);

        if (sIndex < heapPg.end()) {
            it.page = pIndex;
            it.slot = sIndex;
            return;
        }

        // Move to next page and reset slot
        ++pIndex;
        sIndex = 0;

        if (pIndex >= getNumPages()) break;

        // Directly check the first available slot on the new page
        Page nextPg;
        readPage(nextPg, pIndex);
        HeapPage nextHeap(nextPg, td);

        size_t firstOccupied = nextHeap.begin();
        if (firstOccupied < nextHeap.end()) {
            it.page = pIndex;
            it.slot = firstOccupied;
            return;
        }
    }

    it.page = getNumPages();
    it.slot = 0;
}

Iterator HeapFile::begin() const {
    for (size_t pgIndex = 0; pgIndex < getNumPages(); ++pgIndex) {
        Page buffer;
        readPage(buffer, pgIndex);
        HeapPage hp(buffer, td);
        size_t startSlot = hp.begin();
        if (startSlot < hp.end()) {
            return Iterator(*this, pgIndex, startSlot);
        }
    }
    return end();
}

Iterator HeapFile::end() const {
    return Iterator{*this, getNumPages(), 0};
}
