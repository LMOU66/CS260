// Operation counters (report Section 7.6).
// Timing builds contain NO active counters: COUNT(...) expands to nothing unless
// the file is compiled with -DMST_COUNT (the separate instrumented build).
#pragma once
#include <cstdint>

struct OpCounts {
    enum Phase { BUILD = 0, EXTRACT = 1, DECREASE = 2 };  // heap work is split by phase
    int phase = BUILD;

    // Prim
    std::uint64_t extractions = 0, adj_inspections = 0, key_decreases = 0;
    std::uint64_t heap_cmp[3] = {}, heap_swap[3] = {};

    // Kruskal
    std::uint64_t sort_cmp = 0, edge_checks = 0, rejected = 0, links = 0, uf_traversals = 0;
};

inline OpCounts ops;  // reset with `ops = {};` before an instrumented run

#ifdef MST_COUNT
#define COUNT(expr) (ops.expr)
#else
#define COUNT(expr) ((void)0)
#endif
