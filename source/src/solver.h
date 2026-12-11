#pragma once
#include "level.h"
#include <string>

struct SolveResult {
    bool solvable = false;
    int minMoves = 0;
    std::string moves;   // cadena U/D/L/R de largo minMoves (cualquiera de las óptimas)
};

// BFS sobre estados (posición, llaves, puertas abiertas, grietas rotas): óptimo en número de
// movimientos que cuentan. depthCap <= 0 = sin tope; con tope solo encuentra soluciones con
// min <= depthCap (sirve para rechazar rápido en el generador).
SolveResult solveLevel(const Level& L, const GameState& s0, int depthCap);

// Replay con el motor de reglas: true si la cadena gana desde el estado inicial;
// usedMoves = movimientos que contaron (los no-movimientos no cuentan).
bool replayMoves(const Level& L, const std::string& moves, int& usedMoves);
