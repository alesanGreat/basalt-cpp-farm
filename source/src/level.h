#pragma once
// Basalt - "Ice Keys": modelo del nivel y motor de reglas (fuente única de verdad).
#include <cstdint>
#include <string>
#include <vector>

struct Level {
    int W = 0, H = 0;
    std::vector<char> base;                     // celda estática; 'P' ya normalizado a '.'
    std::vector<int> keyBit, doorBit, crackBit; // bit dentro de la máscara dinámica (-1 si no aplica)
    int nKeys = 0, nDoors = 0, nCracks = 0;
    int start = -1, exitIdx = -1;
    std::string text;                           // texto normalizado del nivel (lo que imprime --gen)
};

inline bool isKeyC(char c)  { return c >= 'a' && c <= 'c'; }
inline bool isDoorC(char c) { return c >= 'A' && c <= 'C'; }
inline bool isAllowedChar(char c) {
    return c == '#' || c == '.' || c == 'P' || c == 'E' || c == '_' || c == 'x' ||
           c == 'O' || isKeyC(c) || isDoorC(c);
}
inline int dirIndex(char mv) {
    switch (mv) { case 'U': return 0; case 'D': return 1; case 'L': return 2; case 'R': return 3; }
    return -1;
}

// Estado dinámico del juego. Las máscaras cubren celdas llave/puerta/grieta (hasta 64 de cada tipo).
// La grilla efectiva queda determinada por (base, keyMask, doorMask, crackMask) y la posición.
struct GameState {
    int pos = 0;
    int keys[3] = {0, 0, 0};
    uint64_t keyMask = 0, doorMask = 0, crackMask = 0;
};

struct MoveResult { bool moved = false, died = false, won = false; };

// Parsea y valida un nivel (TASK.md sección 1). Devuelve false con err claro si es inválido.
bool parseLevel(const std::string& raw, Level& L, std::string& err);
GameState initialState(const Level& L);
// Celda efectiva aplicando las máscaras dinámicas (puerta abierta -> hielo, llave recogida -> hielo,
// grieta rota -> agujero).
char effCell(const Level& L, const GameState& s, int idx);
// Aplica UN movimiento (U/D/L/R) con las reglas de TASK.md sección 2.
// Si visited != nullptr, agrega allí cada celda en la que entra el jugador (recorrido del deslizamiento).
MoveResult applyMove(const Level& L, GameState& s, char mv, std::vector<int>* visited = nullptr);
