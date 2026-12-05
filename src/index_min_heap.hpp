// Indexed binary min-heap, translated from the book's IndexMinPQ (Ex. 2.4.33-2.4.34, Appendix A.5).
//   pq[] -> heap_     (1-based, as in the book)
//   qp[] -> position_ (inverse: position_[heap_[i]] == i; NOT_IN_HEAP marks removed vertices)
//   keys -> key_      (Prim's key[] array, referenced, not copied)
// Order is (key, vertex ID). Adaptations from the book: bottom-up construction over ALL vertices,
// and decrease_key() repairs by swimming only, because Prim only ever lowers a key.
#pragma once
#include <utility>
#include <vector>

#include "counters.hpp"
#include "graph.hpp"

class IndexMinHeap {
public:
    static constexpr int NOT_IN_HEAP = -1;

    // BUILD_MIN_HEAP: heap array in vertex-ID order, then sink from n/2 down to 1. O(n).
    explicit IndexMinHeap(std::vector<Weight>& key)
        : key_(key), n_(static_cast<int>(key.size())), heap_(n_ + 1), position_(n_) {
        for (int v = 0; v < n_; ++v) { heap_[v + 1] = v; position_[v] = v + 1; }
        COUNT(phase = OpCounts::BUILD);
        for (int k = n_ / 2; k >= 1; --k) sink(k);
    }

    bool empty() const { return n_ == 0; }
    int size() const { return n_; }
    bool contains(int v) const { return position_[v] != NOT_IN_HEAP; }

    int extract_min() {  // book: delMin()
        COUNT(phase = OpCounts::EXTRACT);
        int min = heap_[1];
        exch(1, n_--);
        sink(1);
        position_[min] = NOT_IN_HEAP;
        return min;
    }

    void decrease_key(int v, Weight k) {  // book: change(), restricted to decreases
        COUNT(phase = OpCounts::DECREASE);
        key_[v] = k;
        swim(position_[v]);
    }

    std::size_t bytes() const { return ::bytes(heap_) + ::bytes(position_); }

    // Test hook (Section 8.2): heap order, unique live vertices, inverse positions.
    bool check_invariants() const {
        std::vector<char> seen(key_.size(), 0);
        for (int i = 1; i <= n_; ++i) {
            int v = heap_[i];
            if (v < 0 || v >= static_cast<int>(key_.size()) || seen[v] || position_[v] != i) return false;
            seen[v] = 1;
            if (i > 1 && less_vertex(v, heap_[i / 2])) return false;
        }
        for (int v = 0; v < static_cast<int>(key_.size()); ++v)
            if (!seen[v] && position_[v] != NOT_IN_HEAP) return false;
        return true;
    }

private:
    bool less_vertex(int a, int b) const { return key_[a] < key_[b] || (key_[a] == key_[b] && a < b); }

    bool greater(int i, int j) const {
        COUNT(heap_cmp[ops.phase]++);
        return less_vertex(heap_[j], heap_[i]);
    }

    void exch(int i, int j) {  // every swap updates both positions
        COUNT(heap_swap[ops.phase]++);
        std::swap(heap_[i], heap_[j]);
        position_[heap_[i]] = i;
        position_[heap_[j]] = j;
    }

    void swim(int k) {
        while (k > 1 && greater(k / 2, k)) { exch(k / 2, k); k /= 2; }
    }

    void sink(int k) {
        while (2 * k <= n_) {
            int j = 2 * k;
            if (j < n_ && greater(j, j + 1)) ++j;
            if (!greater(k, j)) break;
            exch(k, j);
            k = j;
        }
    }

    std::vector<Weight>& key_;
    int n_;
    std::vector<int> heap_, position_;
};
