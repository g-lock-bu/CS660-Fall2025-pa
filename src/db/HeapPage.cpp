#include <db/Database.hpp>
#include <db/HeapPage.hpp>
#include <stdexcept>

using namespace db;

HeapPage::HeapPage(Page &page, const TupleDesc &td) : td(td) {
    capacity = (DEFAULT_PAGE_SIZE * 8) / (td.length() * 8 + 1);
    header = page.data();
    data = page.data() + (DEFAULT_PAGE_SIZE - td.length() * capacity);
}

size_t HeapPage::begin() const {
    for (size_t i = 0; i < capacity; i++) {
        if (!empty(i)) { return i; }
    }
    return capacity;
}

size_t HeapPage::end() const {
    return capacity;
}

bool HeapPage::insertTuple(const Tuple &t) {
    if (!td.compatible(t))
        throw std::invalid_argument("insertion error : tuple incompatible");

    size_t slot = capacity;
    for (size_t i = 0; i < capacity; ++i) {
        if (empty(i)) {
            slot = i;
            break;
        }
    }

    if (slot == capacity) return false;

    header[slot / 8] |= 1 << (7 - slot % 8);
    auto *slotPtr = data + slot * td.length();
    td.serialize(slotPtr, t);
    return true;
}

void HeapPage::deleteTuple(size_t slot) {
    if (slot >= capacity) {
        throw std::runtime_error("Out of index");
    }
    if (empty(slot)) {
        throw std::runtime_error("Slot empty");
    }
    header[slot / 8] &= ~(1 << (7 - slot % 8));
}

Tuple HeapPage::getTuple(size_t slot) const {
    if (empty(slot)) {
        throw std::runtime_error("Slot empty");
    }
    return td.deserialize(data + slot * td.length());
}

void HeapPage::next(size_t &slot) const {
    while (++slot < capacity && empty(slot));
}

bool HeapPage::empty(size_t slot) const {
    return !(header[slot / 8] & (1 << (7 - slot % 8)));
}
