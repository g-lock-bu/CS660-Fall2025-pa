#include <db/LeafPage.hpp>
#include <stdexcept>
#include <cstring>

using namespace db;

LeafPage::LeafPage(Page &page, const TupleDesc &td, size_t key_index) : td(td), key_index(key_index) {
    header = reinterpret_cast<LeafPageHeader *>(page.data());
    data = page.data() + sizeof(LeafPageHeader);
    capacity = (DEFAULT_PAGE_SIZE - sizeof(LeafPageHeader)) / td.length();
}

bool LeafPage::insertTuple(const Tuple &t) {
    const int key = std::get<int>(t.get_field(key_index));

    size_t insert_pos = 0;
    while (insert_pos < header->size) {
        int current_key = std::get<int>(getTuple(insert_pos).get_field(key_index));
        if (current_key == key) {
            td.serialize(data + insert_pos * td.length(), t);
            return header->size >= capacity;
        }
        if (current_key > key) {
            break;
        }
        insert_pos++;
    }

    if (header->size >= capacity) { return true; }

    if (insert_pos < header->size) {
        memmove(
            data + (insert_pos + 1) * td.length(),
            data + insert_pos * td.length(),
            (header->size - insert_pos) * td.length()
        );
    }
    td.serialize(data + insert_pos * td.length(), t);
    header->size++;

    return header->size >= capacity;
}

int LeafPage::split(LeafPage &new_page) {
    if (const size_t total = header->size; total == 0)
        throw std::runtime_error("Split called on empty LeafPage");

    const size_t half = header->size / 2;
    const size_t updated_size = header->size - half;
    const uint8_t *src = data + half * td.length();
    uint8_t *dst = new_page.data;

    memcpy(dst, src, updated_size * td.length());
    new_page.header->next_leaf = header->next_leaf;
    new_page.header->size = updated_size;
    header->size = half;

    const auto first_tuple = new_page.getTuple(0);
    return std::get<int>(first_tuple.get_field(key_index));
}

Tuple LeafPage::getTuple(size_t slot) const {
    if (slot >= header->size) {
        throw std::out_of_range("LeafPage getTuple slot is out of range");
    }
    const uint8_t *tuple_ptr = data + slot * td.length();
    return td.deserialize(tuple_ptr);
}
