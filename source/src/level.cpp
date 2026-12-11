#include "level.h"
#include <cstdio>

bool parseLevel(const std::string& raw, Level& L, std::string& err) {
    std::vector<std::string> lines;
    size_t i = 0;
    while (i <= raw.size()) {
        size_t j = raw.find('\n', i);
        if (j == std::string::npos) j = raw.size();
        std::string ln = raw.substr(i, j - i);
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        lines.push_back(ln);
        if (j >= raw.size()) break;
        i = j + 1;
    }
    if (lines.empty() || lines[0].empty()) { err = "falta la primera línea W H"; return false; }
    int w = -1, h = -1;
    char extra = 0;
    if (std::sscanf(lines[0].c_str(), "%d %d %c", &w, &h, &extra) != 2 ||
        w < 3 || h < 3 || w > 32 || h > 32) {
        err = "la primera línea debe ser 'W H' con W y H entre 3 y 32";
        return false;
    }
    if ((int)lines.size() < 1 + h) { err = "faltan filas del mapa"; return false; }
    for (int k = 1 + h; k < (int)lines.size(); ++k) {
        for (char c : lines[k]) {
            if (c != ' ' && c != '\t') { err = "hay contenido extra después del mapa"; return false; }
        }
    }
    L.W = w;
    L.H = h;
    L.base.assign((size_t)w * h, '.');
    L.keyBit.assign((size_t)w * h, -1);
    L.doorBit.assign((size_t)w * h, -1);
    L.crackBit.assign((size_t)w * h, -1);
    L.nKeys = L.nDoors = L.nCracks = 0;
    L.start = L.exitIdx = -1;
    int pCount = 0, eCount = 0;
    for (int y = 0; y < h; ++y) {
        const std::string& ln = lines[1 + y];
        if ((int)ln.size() != w) { err = "hay una fila con largo distinto de W"; return false; }
        for (int x = 0; x < w; ++x) {
            char c = ln[x];
            if (!isAllowedChar(c)) { err = std::string("carácter inválido '") + c + "'"; return false; }
            int idx = y * w + x;
            if (c == 'P') { ++pCount; L.start = idx; c = '.'; }
            if (c == 'E') { ++eCount; L.exitIdx = idx; }
            if (isKeyC(c))  L.keyBit[idx]   = L.nKeys++;
            if (isDoorC(c)) L.doorBit[idx]  = L.nDoors++;
            if (c == 'x')   L.crackBit[idx] = L.nCracks++;
            L.base[idx] = c;
        }
    }
    if (pCount != 1) { err = "debe haber exactamente una casilla P"; return false; }
    if (eCount != 1) { err = "debe haber exactamente una casilla E"; return false; }
    if (L.nKeys > 64 || L.nDoors > 64 || L.nCracks > 64) {
        err = "más de 64 llaves, puertas o grietas no está soportado";
        return false;
    }
    L.text = std::to_string(w);
    L.text += ' ';
    L.text += std::to_string(h);
    L.text += '\n';
    for (int y = 0; y < h; ++y) { L.text += lines[1 + y]; L.text += '\n'; }
    return true;
}

GameState initialState(const Level& L) {
    GameState s;
    s.pos = L.start;
    return s;
}

char effCell(const Level& L, const GameState& s, int idx) {
    char c = L.base[idx];
    if (isKeyC(c))  return ((s.keyMask   >> L.keyBit[idx])   & 1) ? '.' : c;
    if (isDoorC(c)) return ((s.doorMask  >> L.doorBit[idx])  & 1) ? '.' : c;
    if (c == 'x')   return ((s.crackMask >> L.crackBit[idx]) & 1) ? 'O' : 'x';
    return c;
}

MoveResult applyMove(const Level& L, GameState& s, char mv, std::vector<int>* visited) {
    static const int dx[4] = {0, 0, -1, 1};
    static const int dy[4] = {-1, 1, 0, 0};
    int d = dirIndex(mv);
    MoveResult r;
    if (d < 0) return r;
    int cur = s.pos;
    auto leave = [&](int c) {           // salir de una casilla: la grieta se rompe
        if (L.base[c] == 'x') s.crackMask |= (1ULL << L.crackBit[c]);
    };
    auto enter = [&](int n) {           // entrar en la casilla n
        leave(cur);
        cur = n;
        s.pos = n;
        r.moved = true;
        if (visited) visited->push_back(n);
    };
    for (;;) {
        int x = cur % L.W, y = cur / L.W;
        int nx = x + dx[d], ny = y + dy[d];
        if (nx < 0 || ny < 0 || nx >= L.W || ny >= L.H) break;   // fuera del mapa = pared
        int n = ny * L.W + nx;
        char c = effCell(L, s, n);
        if (c == '#') break;                                     // pared: se detiene
        if (isDoorC(c)) {                                        // puerta cerrada
            int k = c - 'A';
            if (s.keys[k] > 0) {                                 // gasta UNA llave, queda hielo, entra y para
                --s.keys[k];
                s.doorMask |= (1ULL << L.doorBit[n]);
                enter(n);
            }
            return r;                                            // sin llave: se detiene en cur
        }
        if (c == 'O') { enter(n); r.died = true; return r; }     // agujero: cae y pierde
        if (c == '_') { enter(n); return r; }                    // nieve: entra y se detiene
        if (c == 'E') { enter(n); r.won = true; return r; }      // salida: gana
        if (isKeyC(c)) {                                         // llave: la recoge y SIGUE
            enter(n);
            ++s.keys[c - 'a'];
            s.keyMask |= (1ULL << L.keyBit[n]);
            continue;
        }
        enter(n);                                                // hielo o grieta intacta: sigue
    }
    return r;
}
