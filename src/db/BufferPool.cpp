#include <db/BufferPool.hpp>
#include <db/Database.hpp>

using namespace db;

BufferPool::BufferPool() {
    for (size_t i = 0; i < pages.size(); i++) {
        available_slots.push_back(i);
    }
}

BufferPool::~BufferPool() {
    // Iterating over a copy as flushing updates the dirty_pages.
    for (const auto dirty_copy = dirty_pages; const auto &pid: dirty_copy) {
        flushPage(pid);
    }
}

Page &BufferPool::getPage(const PageId &pid) {
    // already in buffer
    if (contains(pid)) {
        lru_list.remove(pid);
        lru_list.push_front(pid);
        return pages[page_map[pid]];
    }

    size_t slot;

    if (!available_slots.empty()) {
        // take an empty slot
        slot = available_slots.back();
        available_slots.pop_back();
    } else {
        // evict lru page
        const PageId evicted_pid = lru_list.back();
        lru_list.pop_back();
        if (isDirty(evicted_pid)) {
            flushPage(evicted_pid);
        }
        slot = page_map[evicted_pid];
        std::erase(dirty_pages, pid);
        page_map.erase(evicted_pid);
    }

    // Read new page from disk
    Page &newPage = pages[slot];
    getDatabase().get(pid.file).readPage(newPage, pid.page);

    page_map.emplace(pid, slot);
    lru_list.push_front(pid);
    return pages[slot];
}

void BufferPool::markDirty(const PageId &pid) {
    if (!contains(pid)) {
        throw std::logic_error("page not in buffer pool");
    }
    dirty_pages.push_back(pid);
}

bool BufferPool::isDirty(const PageId &pid) const {
    if (!contains(pid)) {
        throw std::logic_error("page not in buffer pool");
    }
    return std::find(dirty_pages.begin(), dirty_pages.end(), pid) != dirty_pages.end();
}

bool BufferPool::contains(const PageId &pid) const {
    return page_map.contains(pid);
}

void BufferPool::discardPage(const PageId &pid) {
    if (contains(pid)) {
        lru_list.remove(pid);
        available_slots.push_back(page_map[pid]);
        std::erase(dirty_pages, pid);
        page_map.erase(pid);
    }
}

void BufferPool::flushPage(const PageId &pid) {
    if (contains(pid) && isDirty(pid)) {
        const Page &page_to_flush = pages[page_map[pid]];
        getDatabase().get(pid.file).writePage(page_to_flush, pid.page);
        std::erase(dirty_pages, pid);
    }
}

void BufferPool::flushFile(const std::string &file) {
    std::vector<PageId> pids_of_file;
    for (const auto &pid: dirty_pages) {
        if (pid.file == file) {
            pids_of_file.push_back(pid);
        }
    }
    for (const auto &pid: pids_of_file) {
        flushPage(pid);
    }
}
