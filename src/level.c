#include "level.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

static void level_shuffle(Level *lvl);
static bool level_has_any_move(Level *lvl);
static bool level_is_pair(Level *lvl, uint32_t first_x, uint32_t first_y, uint32_t second_x, uint32_t second_y);

void levelInit(Level *lvl, uint32_t level) {
    for (uint32_t i = 0; i < LEVEL_HEIGHT * LEVEL_WIDTH; i++) {
        uint32_t tile_id = (i % ICON_TYPES) + 1;
        lvl->cells[i] = (Cell){.icon = tile_id, .flags = 0};
    }
    level_shuffle(lvl);
    lvl->logic = ((level % LEVELLOGIC_COUNT) + LEVELLOGIC_COUNT) % LEVELLOGIC_COUNT;
}
void levelPress(Level *lvl, uint32_t x, uint32_t y) {}
void levelCancel(Level *lvl) {}

// true: paths may go around the outside of the board
static const bool PATH_MAY_USE_OUTSIDE = true;
static const int SHUFFLE_MAX_ATTEMPTS = 200;

/* ---------- helpers ---------- */

// Empty cell or (optionally) outside of the board.
static bool cell_free(const Level *lvl, int x, int y) {
    if (x < 0 || y < 0 || x >= LEVEL_WIDTH || y >= LEVEL_HEIGHT) {
        return PATH_MAY_USE_OUTSIDE;
    }
    return lvl->cells[y * LEVEL_WIDTH + x].icon == 0;
}

// Checks cells STRICTLY between (x1,y1) and (x2,y2); the points must be aligned.
static bool line_free(const Level *lvl, int x1, int y1, int x2, int y2) {
    int dx = (x2 > x1) - (x2 < x1);
    int dy = (y2 > y1) - (y2 < y1);
    for (int x = x1 + dx, y = y1 + dy; x != x2 || y != y2; x += dx, y += dy) {
        if (!cell_free(lvl, x, y)) return false;
    }
    return true;
}

/* ---------- level_is_pair ---------- */

static bool level_is_pair(Level *lvl, uint32_t first_x, uint32_t first_y, uint32_t second_x, uint32_t second_y) {
    if (first_x >= LEVEL_WIDTH || second_x >= LEVEL_WIDTH ||
        first_y >= LEVEL_HEIGHT || second_y >= LEVEL_HEIGHT) {
        return false;
    }
    if (first_x == second_x && first_y == second_y) return false;

    const int x1 = (int)first_x, y1 = (int)first_y;
    const int x2 = (int)second_x, y2 = (int)second_y;

    const uint8_t a = lvl->cells[y1 * LEVEL_WIDTH + x1].icon;
    const uint8_t b = lvl->cells[y2 * LEVEL_WIDTH + x2].icon;
    if (a == 0 || a != b) return false;

    // 0 turns: straight line
    if ((x1 == x2 || y1 == y2) && line_free(lvl, x1, y1, x2, y2)) return true;

    // 1 turn: via corner (x1,y2) or (x2,y1)
    if (cell_free(lvl, x1, y2) && line_free(lvl, x1, y1, x1, y2) && line_free(lvl, x1, y2, x2, y2)) return true;
    if (cell_free(lvl, x2, y1) && line_free(lvl, x1, y1, x2, y1) && line_free(lvl, x2, y1, x2, y2)) return true;

    const int lo_x = PATH_MAY_USE_OUTSIDE ? -1 : 0;
    const int hi_x = PATH_MAY_USE_OUTSIDE ? LEVEL_WIDTH : LEVEL_WIDTH - 1;
    const int lo_y = PATH_MAY_USE_OUTSIDE ? -1 : 0;
    const int hi_y = PATH_MAY_USE_OUTSIDE ? LEVEL_HEIGHT : LEVEL_HEIGHT - 1;

    // 2 turns: horizontal, vertical (on column x), horizontal
    for (int x = lo_x; x <= hi_x; x++) {
        if (cell_free(lvl, x, y1) && cell_free(lvl, x, y2) &&
            line_free(lvl, x1, y1, x, y1) &&
            line_free(lvl, x, y1, x, y2) &&
            line_free(lvl, x, y2, x2, y2)) {
            return true;
        }
    }

    // 2 turns: vertical, horizontal (on row y), vertical
    for (int y = lo_y; y <= hi_y; y++) {
        if (cell_free(lvl, x1, y) && cell_free(lvl, x2, y) &&
            line_free(lvl, x1, y1, x1, y) &&
            line_free(lvl, x1, y, x2, y) &&
            line_free(lvl, x2, y, x2, y2)) {
            return true;
        }
    }
    return false;
}

/* ---------- level_has_any_move ---------- */

static bool level_has_any_move(Level *lvl) {
    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        const uint8_t icon = lvl->cells[i].icon;
        if (icon == 0) continue;
        for (uint32_t j = i + 1; j < LEVEL_CELLS; j++) {
            if (lvl->cells[j].icon != icon) continue;
            if (level_is_pair(lvl, i % LEVEL_WIDTH, i / LEVEL_WIDTH, j % LEVEL_WIDTH, j / LEVEL_WIDTH)) {
                return true;
            }
        }
    }
    return false;
}

/* ---------- level_shuffle ---------- */

static void level_shuffle(Level *lvl) {
    uint16_t pos[LEVEL_CELLS];   // positions of non-empty cells
    uint8_t icons[LEVEL_CELLS];  // their icons
    uint32_t n = 0;

    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        lvl->cells[i].flags &= (uint8_t)~(CELL_SELECTED | CELL_HINT);
        if (lvl->cells[i].icon != 0) {
            pos[n] = (uint16_t)i;
            icons[n] = lvl->cells[i].icon;
            n++;
        }
    }
    if (n < 2) return;

    for (int attempt = 0; attempt < SHUFFLE_MAX_ATTEMPTS; attempt++) {
        // Fisher-Yates
        for (uint32_t i = n - 1; i > 0; i--) {
            uint32_t j = (uint32_t)rand() % (i + 1);
            uint8_t t = icons[i]; icons[i] = icons[j]; icons[j] = t;
        }
        for (uint32_t i = 0; i < n; i++) lvl->cells[pos[i]].icon = icons[i];

        if (level_has_any_move(lvl)) return;
    }

    // Fallback (practically never reached): force a guaranteed move by making
    // two orthogonally adjacent tiles identical.
    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        if (lvl->cells[i].icon == 0) continue;
        const uint32_t x = i % LEVEL_WIDTH;
        const uint32_t y = i / LEVEL_WIDTH;
        const uint32_t neighbors[2] = {
            x + 1 < LEVEL_WIDTH  ? i + 1 : LEVEL_CELLS,
            y + 1 < LEVEL_HEIGHT ? i + LEVEL_WIDTH : LEVEL_CELLS,
        };
        for (int k = 0; k < 2; k++) {
            const uint32_t q = neighbors[k];
            if (q >= LEVEL_CELLS || lvl->cells[q].icon == 0) continue;
            // find another tile r with the same icon as i, swap its icon with q's
            for (uint32_t r = 0; r < LEVEL_CELLS; r++) {
                if (r != i && r != q && lvl->cells[r].icon == lvl->cells[i].icon) {
                    lvl->cells[r].icon = lvl->cells[q].icon;
                    lvl->cells[q].icon = lvl->cells[i].icon;
                    return;
                }
            }
        }
    }
}