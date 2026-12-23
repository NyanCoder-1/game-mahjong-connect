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

// Rules of the original game.
enum {
    START_SHUFFLES = 10,
    LEVEL_SECONDS = 600,
    PAIR_SCORE = 20,
    SHUFFLE_BONUS = 50, // per unused shuffle, when the game is won or time runs out
};

enum LevelLogic {
    LEVELLOGIC_SIMPLE,
    LEVELLOGIC_UP,
    LEVELLOGIC_DOWN,
    LEVELLOGIC_LEFT,
    LEVELLOGIC_RIGHT,
    LEVELLOGIC_DIVERGE,  // halves slide to the left and right sides
    LEVELLOGIC_CONVERGE, // halves slide to the center

    LEVELLOGIC_COUNT
};

enum LevelStatus {
    LEVELSTATUS_PLAYING,
    LEVELSTATUS_WON, // all 7 levels cleared
    LEVELSTATUS_TIME_UP,
    LEVELSTATUS_NO_SHUFFLES, // no moves left and nothing to reshuffle with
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
    bool has_pick;
    uint8_t first_pick_x;
    uint8_t first_pick_y;
    LevelPath path; // route of the last matched pair

    enum LevelStatus status;
    int number; // 0..6, also selects the slide
    int tiles_left;
    int shuffles;
    int score;
    float elapsed_ms;
} Level;

void levelNewGame(Level *lvl);
// Advances the timer. Returns true if the board needs to be redrawn.
bool levelUpdate(Level *lvl, float dt_ms);
bool levelPress(Level *lvl, uint32_t x, uint32_t y);
bool levelCancel(Level *lvl);
bool levelHasAnyMove(const Level *lvl);

#endif