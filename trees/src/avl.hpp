#ifndef AVL_HPP
#define AVL_HPP

#include <cstddef>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// A self-balancing binary search tree of ints with the AVL invariant:
//
//     for every node n, |height(n.left) - height(n.right)| <= 1.
//
// This is the guarantee that makes the BST bound stop being an embarrassment:
// the height of an AVL tree on n keys is at most log_phi(n + 2) - 2, roughly
// 1.44 * log2(n + 2). Every operation is therefore O(log n) in the worst
// case, not just on average. See the chapter README for the proof and the
// empirical confirmation.
//
// Implementation notes:
//   * The tree stores the height (not the balance factor) at each node
//     because it is slightly easier to reason about and makes the rotation
//     code a straight line.
//   * Insert does at most one rotation. Erase can rebalance all the way up
//     the spine, so it does at most O(log n) rotations.
//   * Recursive implementation. For N on the order of millions this would
//     blow the default thread stack, but the AVL height bound of ~30 for
//     n = 1e6 makes the recursion depth safe up to 10^12 or so.
class avl_tree {
public:
    avl_tree() = default;

    avl_tree(const avl_tree&)            = delete;
    avl_tree& operator=(const avl_tree&) = delete;
    avl_tree(avl_tree&& other) noexcept : root_(other.root_), size_(other.size_) {
        other.root_ = nullptr;
        other.size_ = 0;
    }
    avl_tree& operator=(avl_tree&& other) noexcept {
        if (this != &other) {
            destroy(root_);
            root_       = other.root_;
            size_       = other.size_;
            other.root_ = nullptr;
            other.size_ = 0;
        }
        return *this;
    }

    ~avl_tree() { destroy(root_); }

    bool insert(int value) {
        bool inserted = false;
        root_ = insert_rec(root_, value, inserted);
        if (inserted) ++size_;
        return inserted;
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

    bool erase(int value) {
        bool removed = false;
        root_ = erase_rec(root_, value, removed);
        if (removed) --size_;
        return removed;
    }

    std::size_t size()   const noexcept { return size_; }
    std::size_t height() const noexcept { return node_height(root_); }

    std::vector<int> inorder() const {
        std::vector<int> out;
        out.reserve(size_);
        inorder_into(root_, out);
        return out;
    }

    // Checks both the BST ordering invariant AND the AVL balance invariant.
    bool check_invariant() const {
        std::vector<int> xs = inorder();
        for (std::size_t i = 1; i < xs.size(); ++i) {
            if (xs[i - 1] >= xs[i]) return false;
        }
        if (xs.size() != size_) return false;
        return balanced(root_);
    }

    std::string to_ascii() const {
        if (root_ == nullptr) return std::string("(empty)\n");
        std::ostringstream os;
        render(os, root_, std::string(), true, true);
        return os.str();
    }

private:
    struct Node {
        int         value;
        Node*       left;
        Node*       right;
        std::size_t height;  // height of subtree rooted here; leaves have 1
    };

    // -- tiny helpers ---------------------------------------------------------

    static std::size_t node_height(const Node* n) {
        return n == nullptr ? 0 : n->height;
    }

    static int balance_factor(const Node* n) {
        // left height - right height. Positive means left-heavy.
        return static_cast<int>(node_height(n->left))
             - static_cast<int>(node_height(n->right));
    }

    static void update_height(Node* n) {
        std::size_t lh = node_height(n->left);
        std::size_t rh = node_height(n->right);
        n->height = 1 + (lh > rh ? lh : rh);
    }

    // -- rotations ------------------------------------------------------------
    //
    // rotate_right(y):           rotate_left(x):
    //
    //       y                         x
    //      / .                       . .
    //     x   C      -->            A   y     -->   y
    //    / .                           / .         / .
    //   A   B                         B   C       x   C
    //                                            / .
    //                                           A   B
    //
    // These are the single rotations. Double rotations (LR, RL) are just
    // rotate_left on the child followed by rotate_right on the node, or
    // vice-versa. See rebalance() below.

    static Node* rotate_right(Node* y) {
        Node* x  = y->left;
        Node* B  = x->right;
        x->right = y;
        y->left  = B;
        update_height(y);
        update_height(x);
        return x;
    }

    static Node* rotate_left(Node* x) {
        Node* y  = x->right;
        Node* B  = y->left;
        y->left  = x;
        x->right = B;
        update_height(x);
        update_height(y);
        return y;
    }

    // Restores the AVL invariant at a single node whose height was just
    // recomputed. At most one rotation (possibly a double rotation, which
    // still counts as O(1) work).
    static Node* rebalance(Node* n) {
        update_height(n);
        int bf = balance_factor(n);

        if (bf > 1) {
            // Left-heavy.
            if (balance_factor(n->left) < 0) {
                // Left-Right case: rotate left child left, then the node right.
                n->left = rotate_left(n->left);
            }
            return rotate_right(n);
        }
        if (bf < -1) {
            // Right-heavy.
            if (balance_factor(n->right) > 0) {
                // Right-Left case.
                n->right = rotate_right(n->right);
            }
            return rotate_left(n);
        }
        return n;
    }

    // -- recursive core -------------------------------------------------------

    static Node* insert_rec(Node* n, int value, bool& inserted) {
        if (n == nullptr) {
            inserted = true;
            return new Node{value, nullptr, nullptr, 1};
        }
        if (value < n->value) {
            n->left = insert_rec(n->left, value, inserted);
        } else if (value > n->value) {
            n->right = insert_rec(n->right, value, inserted);
        } else {
            inserted = false;
            return n;  // duplicate, no rebalance needed
        }
        return rebalance(n);
    }

    // Extract the node with minimum value from a non-null subtree, returning
    // the new subtree root and writing the min node pointer to *out_min.
    // The returned min node's left/right are NOT set to null -- the caller is
    // responsible for installing it as a new parent or deleting it.
    static Node* extract_min(Node* n, Node*& out_min) {
        if (n->left == nullptr) {
            out_min = n;
            return n->right;
        }
        n->left = extract_min(n->left, out_min);
        return rebalance(n);
    }

    static Node* erase_rec(Node* n, int value, bool& removed) {
        if (n == nullptr) return nullptr;

        if (value < n->value) {
            n->left = erase_rec(n->left, value, removed);
        } else if (value > n->value) {
            n->right = erase_rec(n->right, value, removed);
        } else {
            removed = true;
            if (n->left == nullptr || n->right == nullptr) {
                // Zero or one child: splice.
                Node* child = (n->left != nullptr) ? n->left : n->right;
                delete n;
                return child;  // may be null
            }
            // Two children: replace n with its in-order successor (min of
            // the right subtree). We extract the successor NODE (not just
            // its value) and reuse it as the new root of the subtree so the
            // code has one consistent "erase then rebalance" shape.
            Node* succ       = nullptr;
            Node* new_right  = extract_min(n->right, succ);
            succ->left       = n->left;
            succ->right      = new_right;
            delete n;
            n = succ;
        }
        return rebalance(n);
    }

    static void destroy(Node* n) {
        if (n == nullptr) return;
        destroy(n->left);
        destroy(n->right);
        delete n;
    }

    static void inorder_into(const Node* n, std::vector<int>& out) {
        if (n == nullptr) return;
        inorder_into(n->left, out);
        out.push_back(n->value);
        inorder_into(n->right, out);
    }

    // Verifies BOTH the stored-height correctness and the |bf| <= 1 bound.
    static bool balanced(const Node* n) {
        if (n == nullptr) return true;
        if (!balanced(n->left))  return false;
        if (!balanced(n->right)) return false;
        std::size_t lh = node_height(n->left);
        std::size_t rh = node_height(n->right);
        std::size_t expected = 1 + (lh > rh ? lh : rh);
        if (n->height != expected) return false;
        std::size_t diff = (lh > rh) ? (lh - rh) : (rh - lh);
        return diff <= 1;
    }

    // -- rendering ------------------------------------------------------------

    static void render(std::ostringstream& os, const Node* n,
                       const std::string& prefix, bool is_tail, bool is_root) {
        os << prefix;
        if (!is_root) os << (is_tail ? "`-- " : "|-- ");
        os << n->value << "\n";

        const Node* kids[2] = {n->right, n->left};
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
