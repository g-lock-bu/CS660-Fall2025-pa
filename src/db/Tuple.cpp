#include <cstring>
#include <db/Tuple.hpp>
#include <stdexcept>
#include <unordered_set>

using namespace db;

Tuple::Tuple(const std::vector<field_t> &fields) : fields(fields) {
}

type_t Tuple::field_type(size_t i) const {
    const field_t &field = fields.at(i);
    if (std::holds_alternative<int>(field)) {
        return type_t::INT;
    }
    if (std::holds_alternative<double>(field)) {
        return type_t::DOUBLE;
    }
    if (std::holds_alternative<std::string>(field)) {
        return type_t::CHAR;
    }
    throw std::logic_error("Unknown field type");
}

size_t Tuple::size() const { return fields.size(); }

const field_t &Tuple::get_field(size_t i) const { return fields.at(i); }

TupleDesc::TupleDesc(const std::vector<type_t> &types, const std::vector<std::string> &names) {
    if (types.size() != names.size()) {
        throw std::logic_error("should be having same number of names and types");
    }

    std::unordered_set<std::string> duplicate_check;
    for (const auto &name: names) {
        if (!duplicate_check.insert(name).second) {
            throw std::logic_error("All names should be unique");
        }
    }

    names_ = names;
    types_ = types;
    name_to_index.clear();
    offsets_.clear();
    offsets_.reserve(types_.size());
    tuple_length_ = 0;

    for (size_t i = 0; i < types_.size(); ++i) {
        name_to_index[names_[i]] = i;
        offsets_.push_back(tuple_length_);
        switch (types_[i]) {
            case type_t::INT: tuple_length_ += INT_SIZE;
                break;
            case type_t::DOUBLE: tuple_length_ += DOUBLE_SIZE;
                break;
            case type_t::CHAR: tuple_length_ += CHAR_SIZE;
                break;
            default: throw std::logic_error("Unknown Type");
        }
    }
}

bool TupleDesc::compatible(const Tuple &tuple) const {
    if (tuple.size() != size()) return false;
    for (size_t i = 0; i < types_.size(); ++i)
        if (tuple.field_type(i) != types_[i]) return false;
    return true;
}

size_t TupleDesc::index_of(const std::string &name) const {
    const auto it = name_to_index.find(name);
    if (it == name_to_index.end())
        throw std::logic_error("Field name does not exist" + name);
    return it->second;
}

size_t TupleDesc::offset_of(const size_t &index) const {
    if (index >= offsets_.size())
        throw std::out_of_range("index out of range");
    return offsets_[index];
}

size_t TupleDesc::length() const {
    return tuple_length_;
}

size_t TupleDesc::size() const {
    return types_.size();
}

Tuple TupleDesc::deserialize(const uint8_t *data) const {
    std::vector<field_t> fields;
    fields.reserve(types_.size());
    const uint8_t *p = data;

    for (auto type: types_) {
        switch (type) {
            case type_t::INT: {
                int v;
                std::memcpy(&v, p, INT_SIZE);
                fields.emplace_back(v);
                p += INT_SIZE;
                break;
            }
            case type_t::DOUBLE: {
                double v;
                std::memcpy(&v, p, DOUBLE_SIZE);
                fields.emplace_back(v);
                p += DOUBLE_SIZE;
                break;
            }
            case type_t::CHAR: {
                char buf[CHAR_SIZE + 1];
                std::memcpy(buf, p, CHAR_SIZE);
                buf[CHAR_SIZE] = '\0';
                fields.emplace_back(std::string(buf));
                p += CHAR_SIZE;
                break;
            }
            default:
                throw std::logic_error("deserialization failed: unknown type");
        }
    }
    return Tuple(fields);
}

void TupleDesc::serialize(uint8_t *data, const Tuple &t) const {
    if (!compatible(t))
        throw std::invalid_argument("serialization failed: tuple incompatible");

    uint8_t *p = data;
    for (size_t i = 0; i < types_.size(); ++i) {
        const field_t &f = t.get_field(i);

        switch (types_[i]) {
            case type_t::INT: {
                int v = std::get<int>(f);
                std::memcpy(p, &v, INT_SIZE);
                p += INT_SIZE;
                break;
            }
            case type_t::DOUBLE: {
                double v = std::get<double>(f);
                std::memcpy(p, &v, DOUBLE_SIZE);
                p += DOUBLE_SIZE;
                break;
            }
            case type_t::CHAR: {
                const auto &s = std::get<std::string>(f);
                char buf[CHAR_SIZE] = {};
                std::memcpy(buf, s.data(), std::min<size_t>(s.size(), 64));
                std::memcpy(p, buf, CHAR_SIZE);
                p += CHAR_SIZE;
                break;
            }
            default:
                throw std::logic_error("serialization failed: unknown type");
        }
    }
}

db::TupleDesc TupleDesc::merge(const TupleDesc &td1, const TupleDesc &td2) {
    std::vector<type_t> types;
    std::vector<std::string> names;
    types.reserve(td1.types_.size() + td2.types_.size());
    names.reserve(td1.names_.size() + td2.names_.size());

    for (size_t i = 0; i < td1.types_.size(); ++i) {
        types.push_back(td1.types_[i]);
        names.push_back(td1.names_[i]);
    }
    for (size_t i = 0; i < td2.types_.size(); ++i) {
        types.push_back(td2.types_[i]);
        names.push_back(td2.names_[i]);
    }
    return TupleDesc(types, names);
}
