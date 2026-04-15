#ifndef TRIE_HPP
#define TRIE_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// A 26-child pointer trie for lowercase-ASCII string keys mapping to int values.
//
// Each node holds a fixed std::array<Node*, 26> of children, one per letter
// a..z. A key is stored as a path from the root: the character at position i
// of the key chooses the child edge taken at depth i. Terminal nodes carry a
// value and a "has_value" flag. Intermediate nodes may be terminal too, which
// is how the trie represents keys that are prefixes of other keys (e.g.
// both "app" and "apple" are findable).
//
// Operations are all O(L), where L is the length of the key — independent of
// the number of stored keys. The prefix-enumeration operation walks only the
// matching subtree, giving O(|prefix| + |output|). See the chapter README for
// the derivation and measurements.
//
// The alphabet is hard-coded to lowercase 'a'..'z'. Keys containing any other
// byte are rejected by the public API (insert/erase return without effect;
// contains/get/starts_with return false). This keeps the node representation
// simple and cache-friendly. A more general trie would parameterize the
// alphabet size or switch to a hash-map child table.
class trie {
public:
    static constexpr std::size_t ALPHABET = 26;

    trie() : root_(new Node()), size_(0) {}

    ~trie() { destroy(root_); }

    trie(const trie&)            = delete;
    trie& operator=(const trie&) = delete;

    trie(trie&& other) noexcept : root_(other.root_), size_(other.size_) {
        other.root_ = new Node();
        other.size_ = 0;
    }

    trie& operator=(trie&& other) noexcept {
        if (this != &other) {
            destroy(root_);
            root_       = other.root_;
            size_       = other.size_;
            other.root_ = new Node();
            other.size_ = 0;
        }
        return *this;
    }

    // Insert (key, value). Overwrites any existing value for key.
    // No-op if the key contains a non-lowercase-ASCII byte.
    void insert(const std::string& key, int value) {
        if (!valid_key(key)) return;
        Node* n = root_;
        for (char c : key) {
            const std::size_t idx = static_cast<std::size_t>(c - 'a');
            if (n->children[idx] == nullptr) {
                n->children[idx] = new Node();
            }
            n = n->children[idx];
        }
        if (!n->has_value) {
            ++size_;
            n->has_value = true;
        }
        n->value = value;
    }

    // Does the trie contain this exact key?
    bool contains(const std::string& key) const {
        const Node* n = find_node(key);
        return n != nullptr && n->has_value;
    }

    // If key is present, write its value to *out and return true; else false.
    bool get(const std::string& key, int* out) const {
        const Node* n = find_node(key);
        if (n == nullptr || !n->has_value) return false;
        if (out != nullptr) *out = n->value;
        return true;
    }

    // Remove the key if present. Returns whether the key was present.
    // Prunes any empty branches left behind so the structure stays minimal.
    bool erase(const std::string& key) {
        if (!valid_key(key)) return false;
        const bool removed = erase_rec(root_, key, 0);
        if (removed) --size_;
        return removed;
    }

    // Does any stored key begin with `prefix`? (An empty prefix matches iff
    // the trie is nonempty.)
    bool starts_with(const std::string& prefix) const {
        if (!valid_key(prefix)) return false;
        const Node* n = find_node(prefix);
        if (n == nullptr) return false;
        if (n->has_value) return true;
        return has_any_descendant_value(n);
    }

    // All stored keys beginning with `prefix`, in lexicographic order.
    // Walking a trie in left-to-right child order naturally yields sorted
    // output — no separate sort pass is needed.
    std::vector<std::string> keys_with_prefix(const std::string& prefix) const {
        std::vector<std::string> out;
        if (!valid_key(prefix)) return out;
        const Node* n = find_node(prefix);
        if (n == nullptr) return out;
        std::string buf = prefix;
        collect(n, buf, out);
        return out;
    }

    std::size_t size()  const noexcept { return size_; }
    bool        empty() const noexcept { return size_ == 0; }

    // Count the number of allocated nodes (including the empty root). Linear
    // in the node count. Used by the bench harness to report memory footprint
    // and by tests to verify that erase() prunes empty branches.
    std::size_t node_count() const {
        return count_nodes(root_);
    }

private:
    struct Node {
        std::array<Node*, ALPHABET> children{};   // zero-initialized to null
        int                         value     = 0;
        bool                        has_value = false;
    };

    static bool valid_key(const std::string& s) noexcept {
        for (char c : s) {
            if (c < 'a' || c > 'z') return false;
        }
        return true;
    }

    const Node* find_node(const std::string& key) const {
        if (!valid_key(key)) return nullptr;
        const Node* n = root_;
        for (char c : key) {
            const std::size_t idx = static_cast<std::size_t>(c - 'a');
            n = n->children[idx];
            if (n == nullptr) return nullptr;
        }
        return n;
    }

    static bool has_any_child(const Node* n) noexcept {
        for (const Node* c : n->children) {
            if (c != nullptr) return true;
        }
        return false;
    }

    static bool has_any_descendant_value(const Node* n) {
        if (n->has_value) return true;
        for (const Node* c : n->children) {
            if (c != nullptr && has_any_descendant_value(c)) return true;
        }
        return false;
    }

    // Recursive erase that also prunes nodes which become empty (no value,
    // no children) on the way back up. Returns whether the key was present.
    static bool erase_rec(Node*& n, const std::string& key, std::size_t depth) {
        if (n == nullptr) return false;
        if (depth == key.size()) {
            if (!n->has_value) return false;
            n->has_value = false;
            n->value     = 0;
            if (n != nullptr && !has_any_child(n)) {
                // Caller will unlink us from the parent.
            }
            return true;
        }
        const std::size_t idx = static_cast<std::size_t>(key[depth] - 'a');
        Node*&            child = n->children[idx];
        const bool        removed = erase_rec(child, key, depth + 1);
        if (!removed) return false;
        // Prune: if the child no longer carries a value and has no
        // grandchildren, free it.
        if (child != nullptr && !child->has_value && !has_any_child(child)) {
            delete child;
            child = nullptr;
        }
        return true;
    }

    // Left-to-right DFS collecting every key in the subtree rooted at n.
    // `buf` carries the path from the root. It is mutated in place and
    // restored on return, so the caller's buffer is unchanged.
    static void collect(const Node* n, std::string& buf,
                        std::vector<std::string>& out) {
        if (n->has_value) out.push_back(buf);
        for (std::size_t i = 0; i < ALPHABET; ++i) {
            const Node* c = n->children[i];
            if (c == nullptr) continue;
            buf.push_back(static_cast<char>('a' + i));
            collect(c, buf, out);
            buf.pop_back();
        }
    }

    static std::size_t count_nodes(const Node* n) {
        if (n == nullptr) return 0;
        std::size_t total = 1;
        for (const Node* c : n->children) {
            total += count_nodes(c);
        }
        return total;
    }

    static void destroy(Node* n) {
        if (n == nullptr) return;
        for (Node* c : n->children) destroy(c);
        delete n;
    }

    Node*       root_;
    std::size_t size_;
};

#endif
