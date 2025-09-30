#include <db/Database.hpp>

using namespace db;

BufferPool &Database::getBufferPool() { return bufferPool; }

Database &db::getDatabase() {
    static Database instance;
    return instance;
}

void Database::add(std::unique_ptr<DbFile> file) {
    if (!file) {
        throw std::invalid_argument("file cannot be null.");
    }
    if (files.contains(file->getName())) {
        throw std::logic_error("file already exists.");
    }
    files.emplace(file->getName(), std::move(file));
}

std::unique_ptr<DbFile> Database::remove(const std::string &name) {
    if (!files.contains(name)) {
        throw std::logic_error("file doesn't exist.");
    }
    bufferPool.flushFile(name);
    std::unique_ptr<DbFile> removalFile = std::move(files.at(name));
    files.erase(name);
    return removalFile;
}

DbFile &Database::get(const std::string &name) const {
    if (!files.contains(name)) {
        throw std::logic_error("no file with name '" + name + "' exists");
    }
    return *files.at(name);
}
