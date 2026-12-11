#include "selftest.h"
#include "level.h"
#include "solver.h"
#include "gen.h"
#include <chrono>
#include <climits>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_ok = 0, g_fail = 0;

void check(bool cond, const std::string& name) {
    if (cond) ++g_ok;
    else { ++g_fail; std::printf("FALLO: %s\n", name.c_str()); }
}

Level mk(const std::string& txt) {
    Level L;
    std::string err;
    bool ok = parseLevel(txt, L, err);
    check(ok, "parse de nivel de prueba");
    if (!ok) std::printf("  err: %s\n", err.c_str());
    return L;
}

struct Run {
    GameState s;
    std::vector<MoveResult> rs;
};

Run run(const Level& L, const std::string& moves) {
    Run r;
    if (L.W == 0) return r;               // parse fallido: no ejecutar nada
    r.s = initialState(L);
    for (char mv : moves) r.rs.push_back(applyMove(L, r.s, mv));
    return r;
}

// Resuelve un nivel a mano y verifica el mínimo esperado + replay exacto.
void checkSolve(const Level& L, int expectMin, const std::string& name) {
    if (L.W == 0) { check(false, name); return; }
    SolveResult r = solveLevel(L, initialState(L), 0);
    int used = -1;
    bool movesOk = r.moves.find_first_not_of("UDLR") == std::string::npos;
    check(r.solvable && r.minMoves == expectMin && movesOk &&
          replayMoves(L, r.moves, used) && used == expectMin, name);
}

double msSince(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

} // namespace

int runSelftest() {
    auto t0 = std::chrono::steady_clock::now();
    std::printf("== Selftest Ice Keys ==\n");

    // ---- 1) Casos de reglas escritos a mano (TASK.md sección 6) ----
    {   // Llave recogida en pleno deslizamiento: el jugador pasa por la llave y SIGUE.
        Level L = mk("6 3\n######\n#P.a.#\nE#####\n");   // E encerrada abajo a la izquierda
        Run r = run(L, "R");
        check(r.rs.size() == 1 && r.rs[0].moved && r.s.pos == 1 * 6 + 4 && r.s.keys[0] == 1 &&
              effCell(L, r.s, 1 * 6 + 3) == '.', "llave recogida en pleno deslizamiento");
    }
    {   // Puerta con llave: gasta UNA llave, la puerta queda hielo para siempre, entra y se detiene;
        //     el siguiente movimiento entra a E y gana.
        Level L = mk("6 3\n######\n#PaAE#\n######\n");
        Run r = run(L, "R");
        check(r.rs[0].moved && r.s.pos == 1 * 6 + 3 && r.s.keys[0] == 0 &&
              effCell(L, r.s, 1 * 6 + 3) == '.', "puerta con llave: gasta llave, queda hielo, se detiene");
        Run r2 = run(L, "RR");
        check(r2.rs[1].won, "puerta con llave: luego entra a E y gana");
    }
    {   // Puerta sin llave: el movimiento no desplaza ni cambia nada (no-movimiento) y el nivel es UNSOLVABLE.
        Level L = mk("5 3\n#####\n#PAE#\n#####\n");
        Run r = run(L, "R");
        check(!r.rs[0].moved && r.s.pos == 1 * 5 + 1 && r.s.doorMask == 0, "puerta sin llave: no-movimiento");
        if (L.W > 0) check(!solveLevel(L, initialState(L), 0).solvable, "puerta sin llave: nivel UNSOLVABLE");
    }
    {   // Dos llaves del mismo color: lleva 2, la puerta gasta 1 y queda con 1.
        Level L = mk("7 3\n#######\n#PaaAE#\n#######\n");
        Run r = run(L, "R");
        check(r.rs[0].moved && r.s.pos == 1 * 7 + 4 && r.s.keys[0] == 1, "dos llaves del mismo color");
    }
    {   // Grieta que se rompe al salir (pasando por encima en el mismo movimiento).
        Level L = mk("5 3\n#####\n#Px.#\nE####\n");
        Run r = run(L, "R");
        check(r.rs[0].moved && r.s.pos == 1 * 5 + 3 && effCell(L, r.s, 1 * 5 + 2) == 'O',
              "grieta se rompe al salir");
    }
    {   // Detenerse sobre una grieta NO la rompe; se rompe al salir después.
        Level L = mk("6 3\n######\n#Px#.#\nE#####\n");
        Run r = run(L, "R");
        check(r.rs[0].moved && r.s.pos == 1 * 6 + 2 && effCell(L, r.s, 1 * 6 + 2) == 'x',
              "detenerse sobre grieta no la rompe");
        Run r2 = run(L, "RL");
        check(effCell(L, r2.s, 1 * 6 + 2) == 'O' && r2.s.pos == 1 * 6 + 1,
              "la grieta se rompe al salir después");
    }
    {   // Caer en un agujero es un movimiento fatal.
        Level L = mk("5 3\n#####\n#PO.#\nE####\n");
        Run r = run(L, "R");
        check(r.rs[0].died, "caer en agujero es fatal");
    }
    {   // No-movimiento: no cuenta y no cambia nada.
        Level L = mk("5 3\n#####\n#P#.#\nE####\n");
        Run r = run(L, "R");
        GameState s0 = initialState(L);
        check(!r.rs[0].moved && r.s.pos == s0.pos && r.s.keyMask == 0 && r.s.doorMask == 0 &&
              r.s.crackMask == 0 && r.s.keys[0] == 0 && r.s.keys[1] == 0 && r.s.keys[2] == 0,
              "no-movimiento no cuenta ni cambia nada");
    }
    {   // Nieve: entra y se detiene (no sigue deslizándose); al segundo movimiento llega a E.
        Level L = mk("6 3\n######\n#P_.E#\n######\n");
        Run r = run(L, "R");
        check(r.rs[0].moved && !r.rs[0].won && r.s.pos == 1 * 6 + 2, "nieve: entra y se detiene");
        Run r2 = run(L, "RR");
        check(r2.rs[1].won, "nieve: segundo movimiento llega a E");
    }

    // ---- 2) Niveles a mano con mínimo conocido (calculado y explicado) ----
    // L1: camino libre "P . E" en fila -> un solo R llega a E. MIN = 1.
    checkSolve(mk("5 3\n#####\n#P.E#\n#####\n"), 1, "nivel a mano 1: MIN=1");
    // L2: la nieve frena el deslizamiento ("P _ . E") -> R (para en nieve) y R (llega a E). MIN = 2.
    checkSolve(mk("6 3\n######\n#P_.E#\n######\n"), 2, "nivel a mano 2: MIN=2");
    // L3: puerta con llave en el camino ("P a A E") -> R (recoge llave y abre puerta, para) y R (E). MIN = 2.
    checkSolve(mk("6 3\n######\n#PaAE#\n######\n"), 2, "nivel a mano 3: MIN=2");
    // L4: una pared obliga a dar la vuelta: R/U/L solos no llegan; D baja a la fila de abajo y R llega a E. MIN = 2.
    checkSolve(mk("5 4\n#####\n#P#.#\n#..E#\n#####\n"), 2, "nivel a mano 4: MIN=2");

    // ---- 3) Garantías del generador (TASK.md sección 4) para las seeds 1..1000 ----
    int minSeen = INT_MAX, maxSeen = 0;
    long long sum = 0;
    double maxGenMs = 0.0;
    for (uint64_t seed = 1; seed <= 1000; ++seed) {
        auto g0 = std::chrono::steady_clock::now();
        Level L;
        int mn = -1;
        bool ok = genLevel(seed, L, mn);
        double genMs = msSince(g0);
        if (genMs > maxGenMs) maxGenMs = genMs;
        std::string tag = "seed " + std::to_string(seed);
        if (!ok) { check(false, "gen " + tag); continue; }
        check(L.W >= 12 && L.W <= 16 && L.H >= 10 && L.H <= 12, "tamaño 12..16 x 10..12 " + tag);
        check(L.nCracks >= 2, ">=2 grietas " + tag);
        int kc[3] = {0, 0, 0}, dc[3] = {0, 0, 0};
        for (size_t i = 0; i < L.base.size(); ++i) {
            char c = L.base[i];
            if (isKeyC(c)) ++kc[c - 'a'];
            if (isDoorC(c)) ++dc[c - 'A'];
        }
        bool parOk = false;
        for (int k = 0; k < 3; ++k) if (dc[k] >= 1 && kc[k] >= 1) parOk = true;
        check(dc[0] + dc[1] + dc[2] >= 1 && parOk, ">=1 puerta con su llave " + tag);
        check(mn >= 8 && mn <= 20, "mínimo en 8..20 " + tag);
        // determinismo: regenerar la misma seed da exactamente el mismo nivel
        Level L2;
        int mn2 = -1;
        genLevel(seed, L2, mn2);
        check(L2.text == L.text && mn2 == mn, "determinismo " + tag);
        // el solucionador (sin tope) da el mismo mínimo y el replay llega a E en exactamente MIN
        SolveResult r = solveLevel(L, initialState(L), 0);
        int used = -1;
        bool movesOk = r.moves.find_first_not_of("UDLR") == std::string::npos;
        check(r.solvable && r.minMoves == mn && movesOk && replayMoves(L, r.moves, used) && used == mn,
              "solve+replay llega a E en MIN " + tag);
        // imprescindible: sin grietas (->pared) y sin puertas/llaves queda no resoluble u otro mínimo
        Level M = makeStrippedLevel(L);
        SolveResult r2 = solveLevel(M, initialState(M), 0);
        check(!r2.solvable || r2.minMoves != r.minMoves, "grieta/puerta imprescindible " + tag);
        check(genMs < 200.0, "generación < 200 ms " + tag);
        if (mn < minSeen) minSeen = mn;
        if (mn > maxSeen) maxSeen = mn;
        sum += mn;
        if (seed % 200 == 0)
            std::printf("  seeds 1..%llu: último min=%d, gen=%.1f ms\n",
                        (unsigned long long)seed, mn, genMs);
    }

    double totalS = msSince(t0) / 1000.0;
    std::printf("== RESUMEN SELFTEST: %s | casos ok=%d fail=%d | seeds 1..1000: MIN min=%d prom=%.2f max=%d"
                " | gen max=%.1f ms | tiempo total=%.2f s ==\n",
                g_fail == 0 ? "OK" : "FALLO", g_ok, g_fail, minSeen, sum / 1000.0, maxSeen, maxGenMs, totalS);
    return g_fail == 0 ? 0 : 1;
}
