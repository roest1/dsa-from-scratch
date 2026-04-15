#ifndef BST_HPP
#define BST_HPP

#include <cstddef>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// A plain, unbalanced binary search tree storing int keys.
//
// This is the textbook villain of the trees chapter. It enforces the BST
// ordering invariant (left < node < right) but does nothing to balance, so
// on sorted input it degenerates into a linked list with height n and every
// operation becomes O(n). The benchmark in bench/bench.cpp measures exactly
// that degeneration next to the AVL tree from avl.hpp.
//
// The value type is int rather than a template so the implementation stays
// as close to the pseudocode in the chapter README as possible.
class bst {
public:
    bst() = default;

    // Move-only; copying a tree is not supported (the chapter doesn't need it).
    bst(const bst&)            = delete;
    bst& operator=(const bst&) = delete;
    bst(bst&& other) noexcept : root_(other.root_), size_(other.size_) {
        other.root_ = nullptr;
        other.size_ = 0;
    }
    bst& operator=(bst&& other) noexcept {
        if (this != &other) {
            destroy(root_);
            root_       = other.root_;
            size_       = other.size_;
            other.root_ = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    ~bst() { destroy(root_); }

    // Returns true if the value was newly inserted, false if it was already
    // present (the BST stores a set of ints, no duplicates).
    bool insert(int value) {
        Node** link = &root_;
        while (*link != nullptr) {
            Node* n = *link;
            if (value < n->value)       link = &n->left;
            else if (value > n->value)  link = &n->right;
            else                        return false;  // duplicate
        }
        *link = new Node{value, nullptr, nullptr};
        ++size_;
        return true;
    }

    bool contains(int value) const {
        const Node* n = root_;
        while (n != nullptr) {
            if (value < n->value)       n = n->left;
            else if (value > n->value)  n = n->right;
            else                        return true;
        }
        return false;
    }

    // Returns true if the value was present and removed.
    bool erase(int value) {
        // Walk to the target, tracking the parent's link so we can rewrite it.
        Node** link = &root_;
        while (*link != nullptr && (*link)->value != value) {
            Node* n = *link;
            link = (value < n->value) ? &n->left : &n->right;
        }
        if (*link == nullptr) return false;

        Node* target = *link;
        if (target->left == nullptr) {
            *link = target->right;
        } else if (target->right == nullptr) {
            *link = target->left;
        } else {
            // Two children: splice out the in-order successor (leftmost of
            // the right subtree), copy its value into the target, and delete
            // the successor node instead of the target.
            Node** succ_link = &target->right;
            while ((*succ_link)->left != nullptr) succ_link = &(*succ_link)->left;
            Node* succ    = *succ_link;
            target->value = succ->value;
            *succ_link    = succ->right;  // successor has no left child
            target        = succ;
        }
        delete target;
        --size_;
        return true;
    }

    std::size_t size()   const noexcept { return size_; }
    std::size_t height() const noexcept { return height_of(root_); }

    std::vector<int> inorder() const {
        std::vector<int> out;
        out.reserve(size_);
        inorder_into(root_, out);
        return out;
    }

    // BST ordering: in-order traversal must be strictly increasing.
    bool check_invariant() const {
        std::vector<int> xs = inorder();
        for (std::size_t i = 1; i < xs.size(); ++i) {
            if (xs[i - 1] >= xs[i]) return false;
        }
        return xs.size() == size_;
    }

    // Vertical (root-on-left) ASCII rendering. See avl.hpp for the shared
    // rendering helper -- BST and AVL both use the same algorithm.
    std::string to_ascii() const {
        if (root_ == nullptr) return std::string("(empty)\n");
        std::ostringstream os;
        render(os, root_, std::string(), true, true);
        return os.str();
    }

private:
    struct Node {
        int   value;
        Node* left;
        Node* right;
    };

    static void destroy(Node* n) {
        if (n == nullptr) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static std::size_t height_of(const Node* n) {
        if (n == nullptr) return 0;
        std::size_t lh = height_of(n->left);
        std::size_t rh = height_of(n->right);
        return 1 + (lh > rh ? lh : rh);
    }

    static void inorder_into(const Node* n, std::vector<int>& out) {
        if (n == nullptr) return;
        inorder_into(n->left, out);
        out.push_back(n->value);
        inorder_into(n->right, out);
    }

    // Vertical layout. `prefix` is the string of spaces/vertical bars drawn
    // to the left of this line. `is_tail` means this node is the last child
    // of its parent (no continuation bar drawn through its level).
    static void render(std::ostringstream& os, const Node* n,
                       const std::string& prefix, bool is_tail, bool is_root) {
        os << prefix;
        if (!is_root) os << (is_tail ? "`-- " : "|-- ");
        os << n->value << "\n";

        // Collect non-null children so the last one gets the tail marker.
        const Node* kids[2] = {n->right, n->left};  // print right first, top-down
        bool        has[2]  = {n->right != nullptr, n->left != nullptr};
        int         count   = (has[0] ? 1 : 0) + (has[1] ? 1 : 0);
        int         seen    = 0;

        for (int i = 0; i < 2; ++i) {
            if (!has[i]) continue;
            ++seen;
            std::string child_prefix = prefix;
            if (!is_root) child_prefix += (is_tail ? "    " : "|   ");
            render(os, kids[i], child_prefix, seen == count, false);
        }
    }

    Node*       root_ = nullptr;
    std::size_t size_ = 0;
};

#endif
