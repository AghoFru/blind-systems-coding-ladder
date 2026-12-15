#include "symtab.hpp"

#include "text.hpp"

int SymTab::intern(const std::string& name, bool& fresh) {
    auto it = index_.find(name);
    if (it != index_.end()) {
        fresh = false;
        return it->second;
    }
    int id = static_cast<int>(names_.size());
    names_.push_back(name);
    index_[name] = id;
    fresh = true;
    return id;
}

bool SymTab::lookup(const std::string& name, int& id) const {
    auto it = index_.find(name);
    if (it == index_.end()) {
        return false;
    }
    id = it->second;
    return true;
}

const std::string& SymTab::name(int id) const {
    return names_[static_cast<size_t>(id)];
}

int SymTab::size() const {
    return static_cast<int>(names_.size());
}

std::vector<int> SymTab::sortedIds() const {
    std::vector<int> ids(names_.size());
    for (size_t i = 0; i < ids.size(); i++) {
        ids[i] = static_cast<int>(i);
    }
    for (size_t i = 1; i < ids.size(); i++) {
        int v = ids[i];
        long j = static_cast<long>(i) - 1;
        while (j >= 0 && compareStrings(name(ids[static_cast<size_t>(j)]), name(v)) > 0) {
            ids[static_cast<size_t>(j) + 1] = ids[static_cast<size_t>(j)];
            j--;
        }
        ids[static_cast<size_t>(j + 1)] = v;
    }
    return ids;
}
