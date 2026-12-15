#pragma once

class Cache;

// Removes every entry whose scheduled deadline has been reached.
void reap(Cache& cache);
