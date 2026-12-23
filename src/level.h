#ifndef LEVEL_H
#define LEVEL_H

#include <stdbool.h>
#include <stdint.h>

enum CellFlags {
    CELL_SELECTED = 1 << 0, // 0b001, player clicked this tile
    CELL_HOVER = 1 << 1,    // 0b010, mouse is over it
    CELL_HINT = 1 << 2,     // 0b100, highlighted by a hint
};

typedef struct Cell {
    uint8_t icon;
    uint8_t flags;
} Cell;

enum {
    LEVEL_WIDTH = 16,
    LEVEL_HEIGHT = 9,
    LEVEL_CELLS = LEVEL_WIDTH * LEVEL_HEIGHT,
    TILE_COLORS = 6,
    ICONS_COLS_COUNT = 9,
    ICONS_ROWS_COUNT = 4,
    ICON_TYPES = ICONS_COLS_COUNT * ICONS_ROWS_COUNT,
};

enum LevelLogic {
    LEVELLOGIC_SIMPLE,
    LEVELLOGIC_UP,
    LEVELLOGIC_DOWN,
    LEVELLOGIC_LEFT,
    LEVELLOGIC_RIGHT,
    LEVELLOGIC_CONVERGE,
    LEVELLOGIC_DIVERGE,

    LEVELLOGIC_COUNT
};

typedef struct PathPoint {
    int8_t x, y; // may be -1 or LEVEL_WIDTH/LEVEL_HEIGHT (outside the board)
} PathPoint;

// Polyline through cell centers: start, up to 2 corners, end.
typedef struct LevelPath {
    PathPoint pts[4];
    uint8_t count; // 0 = no path
} LevelPath;

typedef struct Level {
    Cell cells[LEVEL_CELLS];
    enum LevelLogic logic;
    uint8_t color;
    uint8_t first_pick_x;
    uint8_t first_pick_y;
    LevelPath path;
} Level;

void levelInit(Level *lvl, uint32_t level);
bool levelPress(Level *lvl, uint32_t x, uint32_t y);
bool levelCancel(Level *lvl);

#endif