#pragma once
#include "level.h"
#include <cstdint>

// splitmix64: PRNG propio, sólo operaciones enteras de 64 bits -> determinista e idéntico
// en cualquier plataforma/compilador (prohibido rand(), std::random_device, uniform_*_distribution).
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) { s = seed * 0x9E3779B97F4A7C15ULL + 0x243F6A8885A308D3ULL; next(); next(); }
    uint64_t next() {
        s += 0x9E3779B97F4A7C15ULL;
        uint64_t z = s;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    int below(int n) { return (int)(next() % (uint64_t)n); }
};

// Genera el nivel de una seed cumpliendo TODAS las garantías de TASK.md sección 4:
// tamaño 12..16 x 10..12, >=1 puerta con su llave, >=2 grietas, resoluble con mínimo en 8..20,
// y mecánica imprescindible (quitando grietas/puertas/llaves queda no resoluble o con otro mínimo).
// Devuelve false sólo si agota los intentos (no pasa para seeds 1..1000).
bool genLevel(uint64_t seed, Level& out, int& minMoves);

// Nivel "recortado" de la garantía imprescindible: grietas -> pared, puertas y llaves quitadas.
Level makeStrippedLevel(const Level& L);
