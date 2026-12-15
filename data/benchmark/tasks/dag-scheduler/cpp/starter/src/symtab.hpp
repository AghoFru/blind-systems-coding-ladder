#pragma once

#include <string>
#include <unordered_map>
#include <vector>

// SymTab interns names into dense integer ids in first-seen order.
class SymTab {
public:
    // Intern returns the id for name and sets fresh when it was newly added.
    int intern(const std::string& name, bool& fresh);
    // Lookup returns the id for name without adding it.
    bool lookup(const std::string& name, int& id) const;
    const std::string& name(int id) const;
    int size() const;
    // sortedIds returns all ids ordered by name ascending.
    std::vector<int> sortedIds() const;

private:
    std::vector<std::string> names_;
    std::unordered_map<std::string, int> index_;
};
