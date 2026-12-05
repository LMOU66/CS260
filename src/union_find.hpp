// Union-find, translated from the book's WeightedQuickUnionUF (Algorithm 1.5, Appendix A.6).
//   id[] -> leader_, sz[] -> size_
// Adaptations (report Algorithm 3): recursive FIND with path compression, and LINK_ROOTS for two
// already-known distinct roots, so Kruskal does not repeat the searches of connected() + union().
#pragma once
#include <numeric>
#include <utility>
#include <vector>

#include "counters.hpp"
#include "graph.hpp"

class UnionFind {
public:
    explicit UnionFind(int n) : leader_(n), size_(n, 1), count_(n) {
        std::iota(leader_.begin(), leader_.end(), 0);
    }

    int find(int x) {
        if (leader_[x] != x) {
            COUNT(uf_traversals++);  // one parent-pointer traversal
            leader_[x] = find(leader_[x]);
        }
        return leader_[x];
    }

    void link_roots(int a, int b) {  // a, b distinct roots; union by size
        if (size_[a] < size_[b]) std::swap(a, b);
        leader_[b] = a;
        size_[a] += size_[b];
        --count_;
    }

    int count() const { return count_; }                    // number of components
    bool is_root(int x) const { return leader_[x] == x; }
    int root_size(int r) const { return size_[r]; }         // meaningful at roots only
    std::size_t bytes() const { return ::bytes(leader_) + ::bytes(size_); }

private:
    std::vector<int> leader_, size_;
    int count_;
};
