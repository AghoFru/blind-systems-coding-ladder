#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>

// Committed state plus an optional transaction view. std::string compares as unsigned bytes.
class Store {
public:
    using Map = std::map<std::string, std::string, std::less<>>;

    bool in_txn() const { return view_.has_value(); }
    void begin();
    void commit();
    void abort();
    void put(std::string_view key, std::string_view value);
    void del(std::string_view key);
    std::optional<std::string> get(std::string_view key) const;
    // The map that reads see: the view inside a transaction, else the committed map.
    const Map& visible() const { return view_ ? *view_ : committed_; }
    const Map& committed() const { return committed_; }
    void clear();

private:
    Map& writable() { return view_ ? *view_ : committed_; }

    Map committed_;
    std::optional<Map> view_;
};
