#include "level.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/* ========================================================================== */
/*  Tuning                                                                    */
/* ========================================================================== */

static const int SHUFFLE_MAX_ATTEMPTS = 200;
static const int SHUFFLE_MAX_ADJACENT = 10; // allowed neighboring identical pairs
static const int SHUFFLE_MIN_MOVES = 5;    // too few moves feels bad too
static const int REPAIR_TRIES = 8;         // random swap tries per bad tile

/* ========================================================================== */
/*  Grid helpers                                                              */
/* ========================================================================== */

static inline uint32_t cell_index(int x, int y) { return (uint32_t)(y * LEVEL_WIDTH + x); }
static inline int cell_x(uint32_t idx) { return (int)(idx % LEVEL_WIDTH); }
static inline int cell_y(uint32_t idx) { return (int)(idx / LEVEL_WIDTH); }

static inline void swap_icons(Level *lvl, uint32_t a, uint32_t b) {
    const uint8_t tmp = lvl->cells[a].icon;
    lvl->cells[a].icon = lvl->cells[b].icon;
    lvl->cells[b].icon = tmp;
}

/* ========================================================================== */
/*  Path finding (max 2 turns, may run outside the board)                     */
/* ========================================================================== */

// Empty cell, or anywhere outside of the board.
static bool cell_free(const Level *lvl, int x, int y) {
    if (x < 0 || y < 0 || x >= LEVEL_WIDTH || y >= LEVEL_HEIGHT)
        return true;
    return lvl->cells[cell_index(x, y)].icon == 0;
}

// Checks cells STRICTLY between (x1,y1) and (x2,y2); the points must be aligned.
static bool line_free(const Level *lvl, int x1, int y1, int x2, int y2) {
    const int dx = (x2 > x1) - (x2 < x1);
    const int dy = (y2 > y1) - (y2 < y1);
    for (int x = x1 + dx, y = y1 + dy; x != x2 || y != y2; x += dx, y += dy) {
        if (!cell_free(lvl, x, y))
            return false;
    }
    return true;
}

// Writes start + corners + end into `out` (if not NULL) and returns true.
static bool emit_path(LevelPath *out, int x1, int y1, int x2, int y2, const PathPoint *corners, uint8_t corner_count) {
    if (out) {
        uint8_t n = 0;
        out->pts[n++] = (PathPoint){(int8_t)x1, (int8_t)y1};
        for (uint8_t i = 0; i < corner_count; i++)
            out->pts[n++] = corners[i];
        out->pts[n++] = (PathPoint){(int8_t)x2, (int8_t)y2};
        out->count = n;
    }
    return true;
}

// True if both tiles have the same icon and can be joined by a path of at
// most 3 segments. On success, the path is stored in `out` (may be NULL).
// Simpler paths are preferred: straight, then 1 turn, then 2 turns.
static bool level_is_pair(const Level *lvl, int x1, int y1, int x2, int y2, LevelPath *out) {
    if (x1 < 0 || x1 >= LEVEL_WIDTH || x2 < 0 || x2 >= LEVEL_WIDTH || y1 < 0 || y1 >= LEVEL_HEIGHT || y2 < 0 || y2 >= LEVEL_HEIGHT) {
        return false;
    }
    if (x1 == x2 && y1 == y2)
        return false;

    const uint8_t icon = lvl->cells[cell_index(x1, y1)].icon;
    if (icon == 0 || icon != lvl->cells[cell_index(x2, y2)].icon)
        return false;

    // 0 turns
    if ((x1 == x2 || y1 == y2) && line_free(lvl, x1, y1, x2, y2)) {
        return emit_path(out, x1, y1, x2, y2, NULL, 0);
    }

    // 1 turn, corner at (x1,y2)
    if (cell_free(lvl, x1, y2) && line_free(lvl, x1, y1, x1, y2) && line_free(lvl, x1, y2, x2, y2)) {
        return emit_path(out, x1, y1, x2, y2, (PathPoint[]){{(int8_t)x1, (int8_t)y2}}, 1);
    }
    // 1 turn, corner at (x2,y1)
    if (cell_free(lvl, x2, y1) && line_free(lvl, x1, y1, x2, y1) && line_free(lvl, x2, y1, x2, y2)) {
        return emit_path(out, x1, y1, x2, y2, (PathPoint[]){{(int8_t)x2, (int8_t)y1}}, 1);
    }

    // 2 turns: horizontal, vertical (on column x), horizontal
    for (int x = -1; x <= LEVEL_WIDTH; x++) {
        if (cell_free(lvl, x, y1) && cell_free(lvl, x, y2) && line_free(lvl, x1, y1, x, y1) && line_free(lvl, x, y1, x, y2) && line_free(lvl, x, y2, x2, y2)) {
            return emit_path(out, x1, y1, x2, y2, (PathPoint[]){{(int8_t)x, (int8_t)y1}, {(int8_t)x, (int8_t)y2}}, 2);
        }
    }

    // 2 turns: vertical, horizontal (on row y), vertical
    for (int y = -1; y <= LEVEL_HEIGHT; y++) {
        if (cell_free(lvl, x1, y) && cell_free(lvl, x2, y) && line_free(lvl, x1, y1, x1, y) && line_free(lvl, x1, y, x2, y) && line_free(lvl, x2, y, x2, y2)) {
            return emit_path(out, x1, y1, x2, y2, (PathPoint[]){{(int8_t)x1, (int8_t)y}, {(int8_t)x2, (int8_t)y}}, 2);
        }
    }
    return false;
}

/* ========================================================================== */
/*  Board metrics                                                             */
/* ========================================================================== */

// Number of 4-neighbors of cell idx with the same icon.
static int local_same(const Level *lvl, uint32_t idx) {
    const uint8_t icon = lvl->cells[idx].icon;
    if (icon == 0)
        return 0;

    const int x = cell_x(idx), y = cell_y(idx);
    int n = 0;
    if (x > 0 && lvl->cells[idx - 1].icon == icon)
        n++;
    if (x + 1 < LEVEL_WIDTH && lvl->cells[idx + 1].icon == icon)
        n++;
    if (y > 0 && lvl->cells[idx - LEVEL_WIDTH].icon == icon)
        n++;
    if (y + 1 < LEVEL_HEIGHT && lvl->cells[idx + LEVEL_WIDTH].icon == icon)
        n++;
    return n;
}

static int count_adjacent_pairs(const Level *lvl) {
    int n = 0;
    for (uint32_t i = 0; i < LEVEL_CELLS; i++)
        n += local_same(lvl, i);
    return n / 2; // each pair is counted from both sides
}

// Counts available moves, stops early at `limit`.
static int count_moves(const Level *lvl, int limit) {
    int found = 0;
    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        const uint8_t icon = lvl->cells[i].icon;
        if (icon == 0)
            continue;
        for (uint32_t j = i + 1; j < LEVEL_CELLS; j++) {
            if (lvl->cells[j].icon != icon)
                continue;
            if (level_is_pair(lvl, cell_x(i), cell_y(i), cell_x(j), cell_y(j), NULL) && ++found >= limit) {
                return found;
            }
        }
    }
    return found;
}

/* ========================================================================== */
/*  Shuffle                                                                   */
/* ========================================================================== */

// Collects positions and icons of non-empty tiles, clears stale flags.
static uint32_t collect_tiles(Level *lvl, uint16_t *pos, uint8_t *icons) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        lvl->cells[i].flags &= (uint8_t)~(CELL_SELECTED | CELL_HINT);
        if (lvl->cells[i].icon != 0) {
            pos[n] = (uint16_t)i;
            icons[n] = lvl->cells[i].icon;
            n++;
        }
    }
    return n;
}

static void shuffle_icons(uint8_t *icons, uint32_t n) {
    for (uint32_t i = n - 1; i > 0; i--) {
        const uint32_t j = (uint32_t)rand() % n;
        const uint8_t t = icons[i];
        icons[i] = icons[j];
        icons[j] = t;
    }
}

static void write_icons(Level *lvl, const uint16_t *pos, const uint8_t *icons, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        lvl->cells[pos[i]].icon = icons[i];
}

static void read_icons(const Level *lvl, const uint16_t *pos, uint8_t *icons, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        icons[i] = lvl->cells[pos[i]].icon;
}

// Tries random swaps for every tile that has an identical neighbor.
static void repair_adjacent(Level *lvl, const uint16_t *pos, uint32_t n) {
    for (uint32_t k = 0; k < n; k++) {
        const uint32_t i = pos[k];
        if (local_same(lvl, i) == 0)
            continue;

        for (int t = 0; t < REPAIR_TRIES; t++) {
            const uint32_t j = pos[(uint32_t)rand() % n];
            if (j == i || lvl->cells[j].icon == lvl->cells[i].icon)
                continue;

            const int before = local_same(lvl, i) + local_same(lvl, j);
            swap_icons(lvl, i, j);
            const int after = local_same(lvl, i) + local_same(lvl, j);

            if (after < before)
                break;             // improvement, keep it
            swap_icons(lvl, i, j); // no improvement, undo
        }
    }
}

// Last resort (practically never reached): make two orthogonally adjacent
// tiles identical so that at least one move exists.
static void force_one_move(Level *lvl) {
    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        if (lvl->cells[i].icon == 0)
            continue;

        const int x = cell_x(i), y = cell_y(i);
        const uint32_t neighbors[2] = {
            x + 1 < LEVEL_WIDTH ? i + 1 : LEVEL_CELLS,
            y + 1 < LEVEL_HEIGHT ? i + LEVEL_WIDTH : LEVEL_CELLS,
        };
        for (int k = 0; k < 2; k++) {
            const uint32_t q = neighbors[k];
            if (q >= LEVEL_CELLS || lvl->cells[q].icon == 0)
                continue;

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

// Reshuffles existing tiles: few adjacent pairs, several available moves.
static void level_shuffle(Level *lvl) {
    uint16_t pos[LEVEL_CELLS];
    uint8_t icons[LEVEL_CELLS];
    uint8_t best[LEVEL_CELLS];

    const uint32_t n = collect_tiles(lvl, pos, icons);
    if (n < 2)
        return;

    int best_adj = INT32_MAX;
    bool have_best = false;

    for (int attempt = 0; attempt < SHUFFLE_MAX_ATTEMPTS; attempt++) {
        shuffle_icons(icons, n);
        write_icons(lvl, pos, icons, n);
        repair_adjacent(lvl, pos, n);

        const int moves = count_moves(lvl, SHUFFLE_MIN_MOVES);
        if (moves == 0)
            continue; // unplayable, never accept

        const int adj = count_adjacent_pairs(lvl);
        if (adj <= SHUFFLE_MAX_ADJACENT && moves >= SHUFFLE_MIN_MOVES)
            return;

        // remember the best playable board in case no attempt hits the targets
        if (adj < best_adj && best_adj > SHUFFLE_MAX_ADJACENT) {
            best_adj = adj;
            have_best = true;
            read_icons(lvl, pos, best, n);
        }
    }

    if (have_best) {
        write_icons(lvl, pos, best, n);
        return;
    }
    force_one_move(lvl);
}

/* ========================================================================== */
/*  Update clicked state                                                      */
/* ========================================================================== */

static void update_tiles_bg(Level *lvl) {
    enum { STATE_NO_BG = 0, STATE_ONE_CLICKED = 1, STATE_TWO_CLICKED = 2 };
    uint8_t state = lvl->path.count == 1 ? STATE_ONE_CLICKED : lvl->path.count > 1 ? STATE_TWO_CLICKED : STATE_NO_BG;
    for (uint32_t y = 0; y < LEVEL_HEIGHT; y++) {
        for (uint32_t x = 0; x < LEVEL_WIDTH; x++) {
            const uint32_t i = x + y * LEVEL_WIDTH;
            const bool is_tile = lvl->cells[i].icon != 0;
            if (!is_tile)
                continue;
            lvl->cells[i].flags &= ~CELL_SELECTED;
            switch (state) {
            case STATE_TWO_CLICKED:
                if (x == lvl->path.pts[lvl->path.count - 1].x && y == lvl->path.pts[lvl->path.count - 1].y)
                    lvl->cells[i].flags |= CELL_SELECTED;
            case STATE_ONE_CLICKED:
                if (x == lvl->path.pts[0].x && y == lvl->path.pts[0].y)
                    lvl->cells[i].flags |= CELL_SELECTED;
            }
        }
    }
}

/* ========================================================================== */
/*  Public API                                                                */
/* ========================================================================== */

bool levelHasAnyMove(const Level *lvl) { return count_moves(lvl, 1) > 0; }

void levelInit(Level *lvl, uint32_t level) {
    // placeholder fill
    for (uint32_t i = 0; i < LEVEL_CELLS; i++) {
        lvl->cells[i] = (Cell){.icon = (uint8_t)((i % ICON_TYPES) + 1), .flags = 0};
    }
    level_shuffle(lvl);

    lvl->path.count = 0;
    lvl->logic = ((level % LEVELLOGIC_COUNT) + LEVELLOGIC_COUNT) % LEVELLOGIC_COUNT;
    lvl->color = (uint8_t)(rand() % TILE_COLORS);
}

bool levelPress(Level *lvl, uint32_t x, uint32_t y) {
    bool update_board = false;
    bool isFirst = lvl->path.count == 0;
    if (isFirst) {
        const uint32_t i = x + y * LEVEL_WIDTH;
        if (lvl->cells[i].icon != 0) {
            lvl->path.count = 1;
            lvl->path.pts[0].x = (uint8_t)x;
            lvl->path.pts[0].y = (uint8_t)y;
            update_board = true;
        }
    } else {
        const uint8_t first_x = lvl->path.pts[0].x;
        const uint8_t first_y = lvl->path.pts[0].y;
        if (x == first_x && y == first_y)
            return false;
        const bool is_eliminate = level_is_pair(lvl, first_x, first_y, x, y, &lvl->path);
        if (is_eliminate) {
            const uint32_t first_i = first_x + first_y * LEVEL_WIDTH;
            const uint32_t second_i = x + y * LEVEL_WIDTH;
            lvl->cells[first_i].icon = 0;
            lvl->cells[second_i].icon = 0;
            if (!levelHasAnyMove(lvl)) {
                level_shuffle(lvl);
            }
        }
        lvl->path.count = 0;
        update_board = true;
    }
    update_tiles_bg(lvl);
    return update_board;
}
bool levelCancel(Level *lvl) {
    bool update_board = lvl->path.count != 0;
    lvl->path.count = 0;
    if (update_board)
        update_tiles_bg(lvl);
    return update_board;
}