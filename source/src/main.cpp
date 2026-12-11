// Basalt - "Ice Keys": CLI (--solve-file, --gen, --selftest) y juego interactivo en consola.
#include "level.h"
#include "solver.h"
#include "gen.h"
#include "selftest.h"
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#ifdef _WIN32
#include <conio.h>
#include <io.h>
#endif

namespace {

// Códigos internos para las flechas (así la tecla R en letra puede ser "reiniciar" sin chocar).
enum { kArrowU = 1000, kArrowD, kArrowL, kArrowR };

bool readFileText(const std::string& path, std::string& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    std::fclose(f);
    return true;
}

bool parseSeed(const char* p, uint64_t& seed) {
    if (!p || !*p) return false;
    uint64_t v = 0;
    for (const char* q = p; *q; ++q) {
        if (*q < '0' || *q > '9') return false;
        v = v * 10 + (uint64_t)(*q - '0');
        if (v > 1000000000ULL) return false;
    }
    if (v == 0) return false;
    seed = v;
    return true;
}

int cmdSolveFile(const char* path) {
    std::string txt;
    if (!readFileText(path, txt)) {
        std::fprintf(stderr, "error: no se pudo leer %s\n", path);
        return 2;
    }
    Level L;
    std::string err;
    if (!parseLevel(txt, L, err)) {
        std::fprintf(stderr, "nivel inválido: %s\n", err.c_str());
        return 2;
    }
    SolveResult r = solveLevel(L, initialState(L), 0);
    if (!r.solvable) { std::printf("UNSOLVABLE\n"); return 0; }
    std::printf("MIN %d\n", r.minMoves);
    std::printf("MOVES %s\n", r.moves.c_str());
    return 0;
}

int cmdGen(uint64_t seed) {
    Level L;
    int mn = -1;
    if (!genLevel(seed, L, mn)) {
        std::fprintf(stderr, "error: no se pudo generar la seed %llu\n", (unsigned long long)seed);
        return 1;
    }
    std::fputs(L.text.c_str(), stdout);
    return 0;
}

int readKey() {
#ifdef _WIN32
    if (_isatty(_fileno(stdin))) {
        int c = _getch();
        if (c == 0 || c == 224) {                 // prefijo de tecla especial (flechas)
            int c2 = _getch();
            if (c2 == 72) return kArrowU;
            if (c2 == 80) return kArrowD;
            if (c2 == 75) return kArrowL;
            if (c2 == 77) return kArrowR;
            return -1;
        }
        return c;
    }
#endif
    int c = std::getchar();                       // stdin redirigido (pipe): leer de a caracteres
    return c == EOF ? 'q' : c;
}

void render(const Level& L, const GameState& s, int moves) {
    for (int y = 0; y < L.H; ++y) {
        for (int x = 0; x < L.W; ++x) {
            int idx = y * L.W + x;
            std::putchar(idx == s.pos ? 'P' : effCell(L, s, idx));
        }
        std::putchar('\n');
    }
    std::printf("Llaves a=%d b=%d c=%d | Movimientos: %d\n", s.keys[0], s.keys[1], s.keys[2], moves);
    std::printf("(WASD/flechas: mover | Z: deshacer | R: reiniciar | H: pista | N: siguiente seed | Q: salir)\n");
}

void play(Level L, uint64_t seed) {
    GameState s = initialState(L);
    std::vector<GameState> hist;                  // deshacer ilimitado
    auto doMove = [&](char mv) {
        GameState ns = s;
        MoveResult r = applyMove(L, ns, mv);
        if (!r.moved) { std::printf("(no-movimiento)\n"); return; }
        hist.push_back(s);
        s = ns;
        if (r.died) std::printf("¡cayó en un agujero! (Z deshacer, R reiniciar)\n");
        if (r.won) {
            SolveResult opt = solveLevel(L, initialState(L), 0);
            std::printf("¡GANASTE en %d movimientos! (óptimo: %d)\n", (int)hist.size(),
                        opt.solvable ? opt.minMoves : -1);
        }
    };
    for (;;) {
        render(L, s, (int)hist.size());
        int k = readKey();
        if (k >= kArrowU && k <= kArrowR) { doMove("UDLR"[k - kArrowU]); continue; }
        if (k < 0) continue;
        char c = (char)std::tolower((unsigned char)k);
        if (c == 'q') break;
        else if (c == 'r') { s = initialState(L); hist.clear(); }
        else if (c == 'z') { if (!hist.empty()) { s = hist.back(); hist.pop_back(); } }
        else if (c == 'n') {
            ++seed;
            Level L2;
            int mn = -1;
            if (genLevel(seed, L2, mn)) {
                L = L2;
                s = initialState(L);
                hist.clear();
                std::printf("(seed %llu, mínimo %d)\n", (unsigned long long)seed, mn);
            } else {
                std::printf("(no se pudo generar la seed %llu)\n", (unsigned long long)seed);
            }
        } else if (c == 'h') {
            SolveResult r = solveLevel(L, s, 0);
            if (r.solvable) std::printf("Pista: %c (mínimo restante: %d)\n", r.moves[0], r.minMoves);
            else std::printf("sin solución desde aquí\n");
        } else if (c == 'w') doMove('U');
        else if (c == 's') doMove('D');
        else if (c == 'a') doMove('L');
        else if (c == 'd') doMove('R');
    }
}

void usage() {
    std::fprintf(stderr,
                 "uso: icekeys [--seed N | --file ruta] | --solve-file ruta | --gen seed | --selftest\n");
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 2 && std::strcmp(argv[1], "--selftest") == 0) return runSelftest();
    if (argc >= 3 && std::strcmp(argv[1], "--solve-file") == 0) return cmdSolveFile(argv[2]);
    if (argc >= 3 && std::strcmp(argv[1], "--gen") == 0) {
        uint64_t seed;
        if (!parseSeed(argv[2], seed)) { std::fprintf(stderr, "seed inválida: %s\n", argv[2]); return 2; }
        return cmdGen(seed);
    }
    if (argc == 3 && std::strcmp(argv[1], "--seed") == 0) {
        uint64_t seed;
        if (!parseSeed(argv[2], seed)) { std::fprintf(stderr, "seed inválida: %s\n", argv[2]); return 2; }
        Level L;
        int mn = -1;
        if (!genLevel(seed, L, mn)) { std::fprintf(stderr, "no se pudo generar la seed %llu\n", (unsigned long long)seed); return 1; }
        play(L, seed);
        return 0;
    }
    if (argc == 3 && std::strcmp(argv[1], "--file") == 0) {
        std::string txt;
        if (!readFileText(argv[2], txt)) { std::fprintf(stderr, "error: no se pudo leer %s\n", argv[2]); return 2; }
        Level L;
        std::string err;
        if (!parseLevel(txt, L, err)) { std::fprintf(stderr, "nivel inválido: %s\n", err.c_str()); return 2; }
        play(L, 1);
        return 0;
    }
    if (argc != 1) { usage(); return 2; }
    Level L;                                            // sin argumentos: seed 1
    int mn = -1;
    if (!genLevel(1, L, mn)) { std::fprintf(stderr, "no se pudo generar la seed 1\n"); return 1; }
    play(L, 1);
    return 0;
}
