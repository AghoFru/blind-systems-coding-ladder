#include "sim.hpp"

#include <algorithm>
#include <utility>

Sim::Sim(const Prog &prog) : prog_(prog), seen_(prog.size(), 0), stack_(2 * prog.size() + 2) {
    cur_.reserve(prog.size());
    next_.reserve(prog.size());
}

// Starts a new generation of visited marks.
void Sim::new_stamp() {
    if (stamp_ == UINT32_MAX) {
        std::fill(seen_.begin(), seen_.end(), 0u);
        stamp_ = 0;
    }
    stamp_++;
}

// Follows empty transitions from pc at text position pos. Threads that reach a state
// earlier in the list win, which keeps the smallest start for every state.
void Sim::add_thread(std::vector<Thread> &list, int pc, std::size_t start, std::size_t pos,
                     std::size_t len) {
    std::size_t top = 0;
    stack_[top++] = pc;
    while (top > 0) {
        int cur = stack_[--top];
        auto idx = static_cast<std::size_t>(cur);
        if (seen_[idx] == stamp_) continue;
        seen_[idx] = stamp_;
        const Inst &in = prog_[idx];
        switch (in.op) {
            case OpCode::Jmp:
                stack_[top++] = in.x;
                break;
            case OpCode::Split:
                stack_[top++] = in.y;
                stack_[top++] = in.x;
                break;
            case OpCode::Bol:
                if (pos == 0) stack_[top++] = cur + 1;
                break;
            case OpCode::Eol:
                if (pos == len) stack_[top++] = cur + 1;
                break;
            case OpCode::Set:
            case OpCode::Match:
                list.push_back(Thread{cur, start});
                break;
        }
    }
}

bool Sim::full_match(std::string_view text) {
    std::size_t len = text.size();
    cur_.clear();
    next_.clear();
    new_stamp();
    add_thread(cur_, 0, 0, 0, len);
    for (std::size_t i = 0; i < len; i++) {
        auto c = static_cast<unsigned char>(text[i]);
        new_stamp();
        for (const Thread &th : cur_) {
            const Inst &in = prog_[static_cast<std::size_t>(th.pc)];
            if (in.op == OpCode::Set && in.set->test(c)) {
                add_thread(next_, th.pc + 1, 0, i + 1, len);
            }
        }
        std::swap(cur_, next_);
        next_.clear();
        if (cur_.empty()) return false;
    }
    for (const Thread &th : cur_) {
        if (prog_[static_cast<std::size_t>(th.pc)].op == OpCode::Match) return true;
    }
    return false;
}

bool Sim::search(std::string_view text, std::size_t from, std::size_t &s, std::size_t &e) {
    std::size_t len = text.size();
    bool found = false;
    std::size_t best_start = 0;
    std::size_t best_end = 0;
    cur_.clear();
    next_.clear();
    new_stamp();
    for (std::size_t i = from; i <= len; i++) {
        // A new start only matters while no match exists: later starts cannot be leftmost.
        if (!found) add_thread(cur_, 0, i, i, len);
        new_stamp();
        for (const Thread &th : cur_) {
            if (found && th.start > best_start) break;  // list is ordered by start
            const Inst &in = prog_[static_cast<std::size_t>(th.pc)];
            if (in.op == OpCode::Match) {
                if (!found || th.start < best_start) {
                    found = true;
                    best_start = th.start;
                    best_end = i;
                } else if (th.start == best_start) {
                    best_end = i;
                }
            } else if (i < len && in.set->test(static_cast<unsigned char>(text[i]))) {
                add_thread(next_, th.pc + 1, th.start, i + 1, len);
            }
        }
        std::swap(cur_, next_);
        next_.clear();
        if (found && cur_.empty()) break;
    }
    s = best_start;
    e = best_end;
    return found;
}

std::size_t Sim::count(std::string_view text) {
    std::size_t n = 0;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t s = 0;
        std::size_t e = 0;
        if (!search(text, pos, s, e)) break;
        n++;
        pos = e > s ? e : s + 1;
    }
    return n;
}
