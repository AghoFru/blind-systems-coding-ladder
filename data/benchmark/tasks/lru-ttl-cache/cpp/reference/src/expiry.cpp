#include "expiry.hpp"

#include "cache.hpp"

void reap(Cache& cache)
{
    Heap& heap = cache.heap();
    const Clock& clock = cache.clock();
    while (!heap.empty() && clock.is_expired(heap.peek().deadline)) {
        HeapItem item = heap.pop();
        Entry* e = cache.map().get(item.key);
        if (e == nullptr) {
            continue;
        }
        if (e->deadline != item.deadline) {
            continue;
        }
        cache.remove_entry(e);
        cache.stats().record_expiration();
    }
}
