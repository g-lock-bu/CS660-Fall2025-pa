#include <db/DbFile.hpp>
#include <stdexcept>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace db;

const TupleDesc &DbFile::getTupleDesc() const { return td; }

DbFile::DbFile(const std::string &name, const TupleDesc &td) : name(name), td(td) {
    fd = open(name.c_str(), O_RDWR | O_CREAT, S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH);

    if (fd < 0) { throw std::runtime_error("error opening file: " + name); }

    struct stat stat{};

    if (fstat(fd, &stat) < 0) {
        close(fd);
        throw std::runtime_error("error stat file: " + name);
    }
    auto statSize = stat.st_size;

    if (statSize == 0) {
        std::vector<char> buf(DEFAULT_PAGE_SIZE, 0);
        if (pwrite(fd, buf.data(), DEFAULT_PAGE_SIZE, 0) != DEFAULT_PAGE_SIZE) {
            close(fd);
            throw std::runtime_error("Failed to write first page: " + name);
        }
        numPages = 1;
    } else {
        numPages = statSize / DEFAULT_PAGE_SIZE;
    }
}

DbFile::~DbFile() {
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}

const std::string &DbFile::getName() const { return name; }

void DbFile::readPage(Page &page, const size_t id) const {
    reads.push_back(id);
    if (id >= numPages) {
        throw std::out_of_range("pid out of range");
    }

    auto readSize = pread(fd, &page, DEFAULT_PAGE_SIZE, id * DEFAULT_PAGE_SIZE);

    if (readSize != DEFAULT_PAGE_SIZE) {
        throw std::runtime_error("error reading page: " + name);
    }
}

void DbFile::writePage(const Page &page, const size_t id) const {
    writes.push_back(id);
    if (id > numPages) {
        throw std::out_of_range("pid out of range");
    }
    auto writeSize = pwrite(fd, &page, DEFAULT_PAGE_SIZE, id * DEFAULT_PAGE_SIZE);

    if (writeSize != DEFAULT_PAGE_SIZE) {
        throw std::runtime_error("error writing page" + name);
    }
    if (id == numPages) {
        auto *self = const_cast<DbFile *>(this);
        self->numPages++;
    }
}

const std::vector<size_t> &DbFile::getReads() const { return reads; }

const std::vector<size_t> &DbFile::getWrites() const { return writes; }

void DbFile::insertTuple(const Tuple &t) { throw std::runtime_error("Not implemented"); }

void DbFile::deleteTuple(const Iterator &it) { throw std::runtime_error("Not implemented"); }

Tuple DbFile::getTuple(const Iterator &it) const { throw std::runtime_error("Not implemented"); }

void DbFile::next(Iterator &it) const { throw std::runtime_error("Not implemented"); }

Iterator DbFile::begin() const { throw std::runtime_error("Not implemented"); }

Iterator DbFile::end() const { throw std::runtime_error("Not implemented"); }

size_t DbFile::getNumPages() const { return numPages; }
