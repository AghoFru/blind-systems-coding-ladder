#include "store.hpp"

#include <utility>

void Store::begin() {
    view_ = committed_;
}

void Store::commit() {
    if (view_) {
        committed_ = std::move(*view_);
        view_.reset();
    }
}

void Store::abort() {
    view_.reset();
}

void Store::put(std::string_view key, std::string_view value) {
    writable().insert_or_assign(std::string(key), std::string(value));
}

void Store::del(std::string_view key) {
    Map& m = writable();
    auto it = m.find(key);
    if (it != m.end()) {
        m.erase(it);
    }
}

std::optional<std::string> Store::get(std::string_view key) const {
    const Map& m = visible();
    auto it = m.find(key);
    if (it == m.end()) {
        return std::nullopt;
    }
    return it->second;
}

void Store::clear() {
    committed_.clear();
    view_.reset();
}
