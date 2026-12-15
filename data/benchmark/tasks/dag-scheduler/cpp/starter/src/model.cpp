#include "model.hpp"

// totalRequested sums the units a job asks for across all resources.
int JobDecl::totalRequested() const {
    int sum = 0;
    for (const ResourceReq& r : res) {
        sum += r.count;
    }
    return sum;
}

// hasDependency reports whether the job lists dep in after=.
bool JobDecl::hasDependency(const std::string& dep) const {
    for (const std::string& a : after) {
        if (a == dep) {
            return true;
        }
    }
    return false;
}
