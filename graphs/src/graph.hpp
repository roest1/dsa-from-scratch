// graphs/src/graph.hpp
//
// Adjacency-list graph representation. Vertices are 0-indexed ints, edges
// carry an optional double weight (default 1.0). The graph can be directed
// or undirected, chosen once at construction.
//
// This is the substrate every algorithm file in this directory operates on.
// It deliberately keeps almost no policy: no self-loop checks, no parallel-
// edge deduplication, no weight sign enforcement. Those are properties of
// particular algorithms (Dijkstra cares about sign; topo sort cares about
// directedness), and enforcing them here would force every user of the class
// through a gauntlet they may not need.
//
// Space: adjacency list is Theta(V + E). Matrix representation would be
// Theta(V^2), which wins only on extremely dense graphs or workloads that
// need O(1) edge-existence queries. See the chapter README.

#ifndef GRAPHS_GRAPH_HPP
#define GRAPHS_GRAPH_HPP

#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

class graph {
public:
    using edge = std::pair<int, double>;  // (neighbor, weight)

    explicit graph(std::size_t n_vertices, bool directed = false)
        : _adj(n_vertices), _directed(directed), _num_edges(0) {}

    void add_edge(int u, int v, double weight = 1.0) {
        _check_vertex(u);
        _check_vertex(v);
        _adj[static_cast<std::size_t>(u)].emplace_back(v, weight);
        if (!_directed && u != v) {
            _adj[static_cast<std::size_t>(v)].emplace_back(u, weight);
        }
        ++_num_edges;
    }

    std::size_t num_vertices() const noexcept { return _adj.size(); }
    std::size_t num_edges() const noexcept { return _num_edges; }
    bool        directed() const noexcept { return _directed; }

    const std::vector<edge>& neighbors(int u) const {
        _check_vertex(u);
        return _adj[static_cast<std::size_t>(u)];
    }

    // Adjacency-list pretty-print. Not fast, not meant for hot paths; it is
    // the visualization helper used by the bench's visual demo and by the
    // DFS / BFS / Dijkstra traces.
    std::string to_ascii() const {
        std::ostringstream os;
        os << "graph (" << num_vertices() << " vertices, " << _num_edges
           << " edges, " << (_directed ? "directed" : "undirected") << ")\n";
        for (std::size_t i = 0; i < _adj.size(); ++i) {
            os << "  " << i << " -> [";
            bool first = true;
            for (const auto& e : _adj[i]) {
                if (!first) os << ", ";
                os << e.first << "(";
                // Trim trailing zeros off the weight for readability, but
                // keep at least one decimal digit so 1 reads as "1.0".
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%.1f", e.second);
                os << buf << ")";
                first = false;
            }
            os << "]\n";
        }
        return os.str();
    }

private:
    void _check_vertex(int u) const {
        if (u < 0 || static_cast<std::size_t>(u) >= _adj.size()) {
            throw std::out_of_range("graph: vertex index out of range");
        }
    }

    std::vector<std::vector<edge>> _adj;
    bool                           _directed;
    std::size_t                    _num_edges;
};

#endif  // GRAPHS_GRAPH_HPP
