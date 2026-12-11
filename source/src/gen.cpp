#include "gen.h"
#include "solver.h"
#include <cstdlib>
#include <string>
#include <vector>

Level makeStrippedLevel(const Level& L) {
    std::string t = std::to_string(L.W);
    t += ' ';
    t += std::to_string(L.H);
    t += '\n';
    for (int y = 0; y < L.H; ++y) {
        for (int x = 0; x < L.W; ++x) {
            char c = L.base[y * L.W + x];
            if (c == 'x') c = '#';                              // grietas -> pared
            else if (isDoorC(c) || isKeyC(c)) c = '.';          // puertas y llaves quitadas
            t += c;
        }
        t += '\n';
    }
    Level M;
    std::string err;
    parseLevel(t, M, err);                                      // siempre válido
    return M;
}

namespace {

std::string gridText(int W, int H, const std::vector<char>& g) {
    std::string t = std::to_string(W);
    t += ' ';
    t += std::to_string(H);
    t += '\n';
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) t += g[(size_t)y * W + x];
        t += '\n';
    }
    return t;
}

} // namespace

bool genLevel(uint64_t seed, Level& out, int& minMoves) {
    Rng rng(seed);
    for (int attempt = 0; attempt < 4000; ++attempt) {
        int W = 12 + rng.below(5);                              // 12..16
        int H = 10 + rng.below(3);                              // 10..12
        std::vector<char> g((size_t)W * H, '.');
        for (size_t i = 0; i < g.size(); ++i) {
            int r = rng.below(100);
            g[i] = (r < 12) ? '#' : (r < 22) ? '_' : '.';       // paredes y nieve
        }
        auto randCell = [&](char want) -> int {
            for (int t = 0; t < 80; ++t) {
                int idx = rng.below((int)g.size());
                if (g[idx] == want) return idx;
            }
            return -1;
        };
        int p = randCell('.');
        if (p < 0) continue;
        g[p] = 'P';
        int eDummy = randCell('.');
        if (eDummy < 0 || eDummy == p) continue;
        g[eDummy] = 'E';                                        // E provisoria para poder parsear

        // Caminata aleatoria de deslizamientos: garantiza una solución de largo L <= 20.
        Level Lw;
        std::string err;
        if (!parseLevel(gridText(W, H, g), Lw, err)) continue;
        GameState st = initialState(Lw);
        std::vector<int> visited;
        visited.push_back(st.pos);
        int walkLen = 16 + rng.below(5);                        // 16..20 movimientos
        bool stuck = false;
        for (int i = 0; i < walkLen && !stuck; ++i) {
            int d = rng.below(4);
            bool moved = false;
            for (int t = 0; t < 4 && !moved; ++t) {
                char mv = "UDLR"[d];
                d = (d + 1) & 3;
                GameState ns = st;
                std::vector<int> stepVisited;
                MoveResult r = applyMove(Lw, ns, mv, &stepVisited);
                if (r.moved && !r.died && !r.won) {
                    st = ns;
                    moved = true;
                    for (int v : stepVisited) visited.push_back(v);
                }
            }
            if (!moved) stuck = true;
        }
        if (stuck || st.pos == p || st.pos == eDummy) continue;
        g[eDummy] = '.';
        g[st.pos] = 'E';                                        // la salida queda al final del camino

        std::vector<char> onPath((size_t)W * H, 0);
        for (int idx : visited) onPath[idx] = 1;
        std::vector<int> pathCells;                             // celdas '.' pisadas por el camino
        for (int idx : visited) {
            if (g[idx] == '.') pathCells.push_back(idx);
        }

        // Grietas: 2..4, preferentemente sobre el camino (así la mecánica es imprescindible).
        int wantCracks = 2 + rng.below(3);
        int placed = 0;
        for (int t = 0; t < 300 && placed < wantCracks; ++t) {
            int idx;
            if (placed < 2 && !pathCells.empty()) idx = pathCells[rng.below((int)pathCells.size())];
            else idx = randCell('.');
            if (idx < 0) break;
            if (g[idx] == '.') { g[idx] = 'x'; ++placed; }
        }
        if (placed < 2) continue;

        // Agujeros (0..2) fuera del camino: la solución garantizada no muere.
        int holes = rng.below(3);
        for (int t = 0; t < holes; ++t) {
            for (int u = 0; u < 60; ++u) {
                int idx = rng.below((int)g.size());
                if (g[idx] == '.' && !onPath[idx]) { g[idx] = 'O'; break; }
            }
        }

        // 1 o 2 pares puerta+llave; la puerta jamás pisa el camino (no rompe la solución garantizada).
        int pairs = 1 + (rng.below(3) == 0 ? 1 : 0);
        bool okPlace = true;
        for (int q = 0; q < pairs && okPlace; ++q) {
            int col = rng.below(3);
            int kc = randCell('.');
            int dc = -1;
            for (int u = 0; u < 80 && dc < 0; ++u) {
                int idx = rng.below((int)g.size());
                if (g[idx] == '.' && !onPath[idx]) dc = idx;
            }
            if (kc < 0 || dc < 0 || kc == dc) okPlace = false;
            else { g[kc] = (char)('a' + col); g[dc] = (char)('A' + col); }
        }
        if (!okPlace) continue;

        Level L;
        if (!parseLevel(gridText(W, H, g), L, err)) continue;
        GameState s0 = initialState(L);
        SolveResult r7 = solveLevel(L, s0, 7);
        if (r7.solvable) continue;                              // mínimo <= 7: demasiado corto
        Level M = makeStrippedLevel(L);
        SolveResult r2 = solveLevel(M, initialState(M), 0);    // espacio chico (sólo posición)
        SolveResult r = solveLevel(L, s0, 20);                  // el camino garantiza min <= L <= 20
        if (!r.solvable || r.minMoves < 8) continue;            // no debería pasar; por claridad
        if (r2.solvable && r2.minMoves == r.minMoves) continue; // mecánica decorativa
        out = L;
        minMoves = r.minMoves;
        return true;
    }
    return false;
}
