#include <db/IndexPage.hpp>
#include <stdexcept>
#include <cstring>

using namespace db;

IndexPage::IndexPage(Page &page) {
    header = reinterpret_cast<IndexPageHeader *>(page.data());
    constexpr size_t header_size = sizeof(IndexPageHeader);
    keys = reinterpret_cast<int *>(page.data() + header_size);
    capacity = (page.size() - header_size - sizeof(size_t)) / (sizeof(int) + sizeof(size_t));
    children = reinterpret_cast<size_t *>(page.data() + header_size + capacity * sizeof(int));
}

bool IndexPage::insert(int key, size_t child) {
    const uint16_t current_size = header->size;

    if (current_size == 0) {
        keys[0] = key;
        children[1] = child;
        header->size = 1;
        return false;
    }

    if (current_size >= capacity) {
        return true;
    }

    // Binary search for insertion position
    int low = 0;
    int high = current_size - 1;
    size_t insert_pos = current_size;

    while (low <= high) {
        int middle = (low + high) / 2;

        if (keys[middle] == key) {
            throw std::runtime_error("Duplicate keys are not allowed");
        }

        if (keys[middle] < key) {
            low = middle + 1;
        } else {
            insert_pos = middle;
            high = middle - 1;
        }
    }

    insert_pos = low;

    if (insert_pos < current_size) {
        memmove(keys + insert_pos + 1, keys + insert_pos, (current_size - insert_pos) * sizeof(int));
        memmove(children + insert_pos + 2, children + insert_pos + 1, (current_size - insert_pos) * sizeof(size_t));
    }

    keys[insert_pos] = key;
    children[insert_pos + 1] = child;
    header->size++;

    return header->size >= capacity;
}

int IndexPage::split(IndexPage &new_page) {
    const uint16_t n = header->size;
    if (n == 0) {
        throw std::runtime_error("Split called on empty index page");
    }
    const size_t mid = n / 2;
    const int median = keys[mid];
    const size_t r_count = n - mid - 1;

    memcpy(new_page.keys, keys + mid + 1, r_count * sizeof(int));
    memcpy(new_page.children, children + mid + 1, (r_count + 1) * sizeof(size_t));

    new_page.header->size = static_cast<uint16_t>(r_count);
    header->size = static_cast<uint16_t>(mid);
    return median;
}
