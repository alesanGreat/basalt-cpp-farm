#include "solver.h"
#include <algorithm>
#include <array>
#include <climits>
#include <functional>
#include <unordered_map>
#include <vector>

namespace {

struct KeyHashArr {
    size_t operator()(const std::array<uint64_t, 4>& k) const {
        uint64_t h = 1469598103934665603ULL;
        for (uint64_t x : k) { h ^= x; h *= 1099511628211ULL; }
        return (size_t)h;
    }
};

// BFS por niveles. Estado = (pos, keyMask, doorMask, crackMask) empaquetado en KeyT.
// Todas las aristas valen 1 movimiento, así que la primera vez que se genera un estado ganador
// es con la mínima cantidad de movimientos.
template <typename KeyT, typename HashT, typename PackFn>
bool bfs(const Level& L, const GameState& s0, int cap, int& outMin, std::string& outMoves, PackFn pack) {
    std::unordered_map<KeyT, uint32_t, HashT> id;   // estado -> índice en states
    std::vector<GameState> states;
    std::vector<uint32_t> parent;
    std::vector<char> pmove;
    id.reserve(1u << 14);
    states.reserve(1u << 14);
    auto push = [&](const GameState& s, uint32_t par, char mv) -> uint32_t {
        uint32_t i = (uint32_t)states.size();
        states.push_back(s);
        parent.push_back(par);
        pmove.push_back(mv);
        id.emplace(pack(s), i);
        return i;
    };
    push(s0, 0xFFFFFFFFu, 0);
    std::vector<uint32_t> frontier(1, 0), next;
    int depth = 0;
    while (!frontier.empty() && depth < cap) {
        next.clear();
        for (uint32_t fi : frontier) {
            GameState cur = states[fi];           // copia: states puede reasignarse con push_back
            for (char mv : {'U', 'D', 'L', 'R'}) {
                GameState ns = cur;
                MoveResult r = applyMove(L, ns, mv);
                if (r.died || !r.moved) continue; // fatal nunca es solución; no-movimiento no cuenta
                if (r.won) {
                    std::string path;
                    for (uint32_t x = fi; x != 0; x = parent[x]) path += pmove[x]; // el estado 0 es la raíz
                    std::reverse(path.begin(), path.end());
                    path += mv;
                    outMin = depth + 1;
                    outMoves = path;
                    return true;
                }
                if (id.find(pack(ns)) == id.end()) next.push_back(push(ns, fi, mv));
            }
        }
        frontier.swap(next);
        ++depth;
    }
    return false;
}

} // namespace

SolveResult solveLevel(const Level& L, const GameState& s0, int depthCap) {
    SolveResult r;
    int cap = depthCap <= 0 ? INT_MAX : depthCap;
    if (10 + L.nKeys + L.nDoors + L.nCracks <= 64) {
        // camino rápido: cabe todo en un uint64_t (pos usa 10 bits porque W*H <= 1024)
        auto pack = [&](const GameState& s) -> uint64_t {
            return (uint64_t)s.pos | (s.keyMask << 10) |
                   (s.doorMask << (10 + L.nKeys)) |
                   (s.crackMask << (10 + L.nKeys + L.nDoors));
        };
        r.solvable = bfs<uint64_t, std::hash<uint64_t>>(L, s0, cap, r.minMoves, r.moves, pack);
    } else {
        // camino genérico para niveles con muchas celdas dinámicas
        auto pack = [](const GameState& s) -> std::array<uint64_t, 4> {
            return {(uint64_t)s.pos, s.keyMask, s.doorMask, s.crackMask};
        };
        r.solvable = bfs<std::array<uint64_t, 4>, KeyHashArr>(L, s0, cap, r.minMoves, r.moves, pack);
    }
    return r;
}

bool replayMoves(const Level& L, const std::string& moves, int& usedMoves) {
    GameState s = initialState(L);
    int counted = 0;
    for (char mv : moves) {
        MoveResult r = applyMove(L, s, mv);
        if (r.died) return false;
        if (r.moved) ++counted;
        if (r.won) { usedMoves = counted; return true; }
    }
    return false;
}
