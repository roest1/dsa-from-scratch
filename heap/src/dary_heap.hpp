#ifndef DARY_HEAP_HPP
#define DARY_HEAP_HPP

#include <cstddef>
#include <functional>
#include <stdexcept>
#include <utility>
#include <vector>

// A d-ary min-heap.
//
// D == 2 is the classical binary heap. Larger D trades more comparisons per
// sift-down for shallower trees (log_D n instead of log_2 n) and better cache
// locality (sibling groups are contiguous). See the chapter README for the
// analysis and measurements.
//
// Semantics match std::priority_queue, *except* this defaults to a min-heap.
// For a max-heap, pass std::greater<T>{} as the comparator.
template <typename T, std::size_t D = 2, typename Compare = std::less<T>>
class dary_heap {
    static_assert(D >= 2, "d-ary heap requires D >= 2");

public:
    dary_heap() = default;
    explicit dary_heap(Compare cmp) : cmp_(std::move(cmp)) {}

    // O(n) bulk construction via Floyd's heapify.
    explicit dary_heap(std::vector<T> init, Compare cmp = Compare{})
        : data_(std::move(init)), cmp_(std::move(cmp)) {
        heapify_internal();
    }

    void push(const T& value) {
        data_.push_back(value);
        sift_up(data_.size() - 1);
    }

    void push(T&& value) {
        data_.push_back(std::move(value));
        sift_up(data_.size() - 1);
    }

    // Removes and returns the top element. Precondition: !empty().
    T pop() {
        if (data_.empty()) throw std::out_of_range("pop() on empty heap");
        T result = std::move(data_.front());
        data_.front() = std::move(data_.back());
        data_.pop_back();
        if (!data_.empty()) sift_down(0);
        return result;
    }

    const T& top() const {
        if (data_.empty()) throw std::out_of_range("top() on empty heap");
        return data_.front();
    }

    std::size_t size()  const noexcept { return data_.size(); }
    bool        empty() const noexcept { return data_.empty(); }

    // Read-only access to the underlying array. Useful for tests that want to
    // verify the heap property by scanning.
    const std::vector<T>& data() const noexcept { return data_; }

    // Verifies the heap property: every parent precedes (i.e. is not worse
    // than) every child under the comparator. Runs in O(n).
    bool check_invariant() const {
        const std::size_t n = data_.size();
        for (std::size_t i = 0; i < n; ++i) {
            const std::size_t first = D * i + 1;
            if (first >= n) break;
            const std::size_t last = std::min(first + D, n);
            for (std::size_t c = first; c < last; ++c) {
                // If the child comes *before* the parent, invariant is broken.
                if (cmp_(data_[c], data_[i])) return false;
            }
        }
        return true;
    }

private:
    static constexpr std::size_t parent_of(std::size_t i) noexcept {
        return (i - 1) / D;
    }
    static constexpr std::size_t first_child_of(std::size_t i) noexcept {
        return D * i + 1;
    }

    void sift_up(std::size_t i) {
        while (i > 0) {
            const std::size_t p = parent_of(i);
            if (!cmp_(data_[i], data_[p])) return;
            using std::swap;
            swap(data_[i], data_[p]);
            i = p;
        }
    }

    void sift_down(std::size_t i) {
        const std::size_t n = data_.size();
        while (true) {
            const std::size_t first = first_child_of(i);
            if (first >= n) return;
            const std::size_t last = std::min(first + D, n);
            std::size_t best = first;
            for (std::size_t c = first + 1; c < last; ++c) {
                if (cmp_(data_[c], data_[best])) best = c;
            }
            if (!cmp_(data_[best], data_[i])) return;
            using std::swap;
            swap(data_[i], data_[best]);
            i = best;
        }
    }

    // Floyd's algorithm: run sift_down on every internal node, bottom-up.
    // This is O(n) total, not O(n log n) — see the chapter README for why.
    void heapify_internal() {
        if (data_.size() < 2) return;
        // Index of the last internal node. Parent of the last element
        // (index size-1) is (size-2)/D, and that is the deepest parent.
        std::size_t start = (data_.size() - 2) / D + 1;
        while (start > 0) {
            --start;
            sift_down(start);
        }
    }

    std::vector<T> data_;
    Compare        cmp_{};
};

#endif
