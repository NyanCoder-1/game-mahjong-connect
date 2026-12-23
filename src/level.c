#include "level.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

// Game logic ported from the reconstructed code of the original game.

/* ========================================================================== */
/*  Path finding (max 2 turns, may run outside the board)                     */
/* ========================================================================== */

// A route is valid when the only tiles counted along it are the two end tiles.
// Corners belong to two legs and are counted twice, which rejects a corner
// that is occupied. The search order decides which route is picked, so it is
// not necessarily the shortest one.

static bool occupied(const Level *lvl, int x, int y) {
    if (x < 0 || y < 0 || x >= LEVEL_WIDTH || y >= LEVEL_HEIGHT)
        return false;
    return lvl->cells[y * LEVEL_WIDTH + x].icon != 0;
}

// Tiles in row y, from x0 to x1 inclusive.
static int row_count(const Level *lvl, int y, int x0, int x1) {
    int n = 0;
    for (int x = x0; x <= x1; x++)
        n += occupied(lvl, x, y);
    return n;
}

// Tiles in column x, from y0 to y1 inclusive.
static int col_count(const Level *lvl, int x, int y0, int y1) {
    int n = 0;
    for (int y = y0; y <= y1; y++)
        n += occupied(lvl, x, y);
    return n;
}

static PathPoint point(int x, int y) { return (PathPoint){(int8_t)x, (int8_t)y}; }

// `out` may be NULL.
static bool found(LevelPath *out, uint8_t count, PathPoint p0, PathPoint p1, PathPoint p2, PathPoint p3) {
    if (out)
        *out = (LevelPath){.pts = {p0, p1, p2, p3}, .count = count};
    return true;
}

#define FOUND_STRAIGHT(a, b) found(out, 2, a, b, point(0, 0), point(0, 0))
#define FOUND_ONE_TURN(a, c, b) found(out, 3, a, c, b, point(0, 0))
// two turns, the middle leg is in column c / in row r
#define FOUND_VIA_COL(c) found(out, 4, point(x1, y1), point(c, y1), point(c, y2), point(x2, y2))
#define FOUND_VIA_ROW(r) found(out, 4, point(x1, y1), point(x1, r), point(x2, r), point(x2, y2))

// y1 < y2
static bool path_same_column(const Level *lvl, int x, int y1, int y2, LevelPath *out) {
    const int x1 = x, x2 = x;
    if (col_count(lvl, x, y1, y2) == 2)
        return FOUND_STRAIGHT(point(x, y1), point(x, y2));
    for (int c = x - 1; c >= -1; c--)
        if (row_count(lvl, y1, c, x) + row_count(lvl, y2, c, x) + col_count(lvl, c, y1, y2) == 2)
            return FOUND_VIA_COL(c);
    for (int c = x + 1; c <= LEVEL_WIDTH; c++)
        if (row_count(lvl, y1, x, c) + row_count(lvl, y2, x, c) + col_count(lvl, c, y1, y2) == 2)
            return FOUND_VIA_COL(c);
    return false;
}

// x1 < x2
static bool path_same_row(const Level *lvl, int x1, int x2, int y, LevelPath *out) {
    const int y1 = y, y2 = y;
    if (row_count(lvl, y, x1, x2) == 2)
        return FOUND_STRAIGHT(point(x1, y), point(x2, y));
    for (int r = y - 1; r >= -1; r--)
        if (col_count(lvl, x1, r, y) + col_count(lvl, x2, r, y) + row_count(lvl, r, x1, x2) == 2)
            return FOUND_VIA_ROW(r);
    for (int r = y + 1; r <= LEVEL_HEIGHT; r++)
        if (col_count(lvl, x1, y, r) + col_count(lvl, x2, y, r) + row_count(lvl, r, x1, x2) == 2)
            return FOUND_VIA_ROW(r);
    return false;
}

// x1 < x2, y1 != y2
static bool path_diagonal(const Level *lvl, int x1, int y1, int x2, int y2, LevelPath *out) {
    const int top = y1 < y2 ? y1 : y2;
    const int bottom = y1 < y2 ? y2 : y1;

    // one turn
    if (row_count(lvl, y1, x1, x2) + col_count(lvl, x2, top, bottom) == 2)
        return FOUND_ONE_TURN(point(x1, y1), point(x2, y1), point(x2, y2));
    if (col_count(lvl, x1, top, bottom) + row_count(lvl, y2, x1, x2) == 2)
        return FOUND_ONE_TURN(point(x1, y1), point(x1, y2), point(x2, y2));

    // two turns: between the tiles
    for (int c = x1 + 1; c < x2; c++)
        if (row_count(lvl, y1, x1, c) + row_count(lvl, y2, c, x2) + col_count(lvl, c, top, bottom) == 2)
            return FOUND_VIA_COL(c);
    for (int r = top + 1; r < bottom; r++) {
        const int n = y1 < y2 ? col_count(lvl, x1, y1, r) + col_count(lvl, x2, r, y2) : col_count(lvl, x1, r, y1) + col_count(lvl, x2, y2, r);
        if (n + row_count(lvl, r, x1, x2) == 2)
            return FOUND_VIA_ROW(r);
    }
    // two turns: around the tiles (above, below, left, right)
    for (int r = top - 1; r >= -1; r--)
        if (col_count(lvl, x1, r, y1) + col_count(lvl, x2, r, y2) + row_count(lvl, r, x1, x2) == 2)
            return FOUND_VIA_ROW(r);
    for (int r = bottom + 1; r <= LEVEL_HEIGHT; r++)
        if (col_count(lvl, x1, y1, r) + col_count(lvl, x2, y2, r) + row_count(lvl, r, x1, x2) == 2)
            return FOUND_VIA_ROW(r);
    for (int c = x1 - 1; c >= -1; c--)
        if (row_count(lvl, y1, c, x1) + row_count(lvl, y2, c, x2) + col_count(lvl, c, top, bottom) == 2)
            return FOUND_VIA_COL(c);
    for (int c = x2 + 1; c <= LEVEL_WIDTH; c++)
        if (row_count(lvl, y1, x1, c) + row_count(lvl, y2, x2, c) + col_count(lvl, c, top, bottom) == 2)
            return FOUND_VIA_COL(c);
    return false;
}

#undef FOUND_STRAIGHT
#undef FOUND_ONE_TURN
#undef FOUND_VIA_COL
#undef FOUND_VIA_ROW

// True if two tiles on the board match and can be joined.
static bool find_path(const Level *lvl, int x1, int y1, int x2, int y2, LevelPath *out) {
    if ((x1 == x2 && y1 == y2) || !occupied(lvl, x1, y1) || !occupied(lvl, x2, y2))
        return false;
    if (lvl->cells[y1 * LEVEL_WIDTH + x1].icon != lvl->cells[y2 * LEVEL_WIDTH + x2].icon)
        return false;

    // the search expects x1 <= x2 (and y1 < y2 within one column)
    if (x2 < x1 || (x1 == x2 && y2 < y1)) {
        const int tx = x1, ty = y1;
        x1 = x2, y1 = y2;
        x2 = tx, y2 = ty;
    }
    if (x1 == x2)
        return path_same_column(lvl, x1, y1, y2, out);
    if (y1 == y2)
        return path_same_row(lvl, x1, x2, y1, out);
    return path_diagonal(lvl, x1, y1, x2, y2, out);
}

bool levelHasAnyMove(const Level *lvl) {
    for (int i = 0; i < LEVEL_CELLS; i++) {
        if (lvl->cells[i].icon == 0)
            continue;
        for (int j = i + 1; j < LEVEL_CELLS; j++) {
            if (find_path(lvl, i % LEVEL_WIDTH, i / LEVEL_WIDTH, j % LEVEL_WIDTH, j / LEVEL_WIDTH, NULL))
                return true;
        }
    }
    return false;
}

/* ========================================================================== */
/*  Deal and shuffle                                                          */
/* ========================================================================== */

// 0..n-1
static int rnd_int(int n) { return (int)((double)rand() / ((double)RAND_MAX + 1.0) * n); }

// Shuffles the remaining tiles among the cells that are occupied.
static void shuffle_tiles(Level *lvl) {
    Cell *slots[LEVEL_CELLS];
    uint8_t icons[LEVEL_CELLS];
    int n = 0;
    for (int i = 0; i < LEVEL_CELLS; i++) {
        if (lvl->cells[i].icon == 0)
            continue;
        slots[n] = &lvl->cells[i];
        icons[n] = lvl->cells[i].icon;
        n++;
    }
    for (int pass = 0; pass < 80; pass++) {
        for (int i = 0; i < n; i++) {
            const int j = rnd_int(n - 1); // as in the original: never picks the last one
            const uint8_t tmp = icons[j];
            icons[j] = icons[i];
            icons[i] = tmp;
        }
    }
    for (int i = 0; i < n; i++)
        *slots[i] = (Cell){.icon = icons[i], .flags = 0};
}

static void shuffle_until_playable(Level *lvl) {
    do {
        shuffle_tiles(lvl);
    } while (!levelHasAnyMove(lvl));
}

// Starts level lvl->number: 4 tiles of each of the 36 icons.
static void start_level(Level *lvl) {
    for (int i = 0; i < LEVEL_CELLS; i++)
        lvl->cells[i] = (Cell){.icon = (uint8_t)(i / 4 + 1), .flags = 0};
    shuffle_until_playable(lvl);

    lvl->logic = (enum LevelLogic)lvl->number;
    lvl->color = (uint8_t)rnd_int(TILE_COLORS);
    lvl->tiles_left = LEVEL_CELLS;
    lvl->has_pick = false;
    lvl->path.count = 0;
    lvl->elapsed_ms = 0.f;
}

/* ========================================================================== */
/*  Slide                                                                     */
/* ========================================================================== */

// Packs the tiles of one line segment toward its start or its end.
// `len` cells beginning at `first`; step is 1 for a row, LEVEL_WIDTH for a column.
static void pack(Cell *first, int len, int step, bool to_end) {
    Cell tiles[LEVEL_WIDTH];
    int n = 0;
    for (int i = 0; i < len; i++)
        if (first[i * step].icon != 0)
            tiles[n++] = first[i * step];

    const int start = to_end ? len - n : 0;
    for (int i = 0; i < len; i++)
        first[i * step] = (i >= start && i < start + n) ? tiles[i - start] : (Cell){0};
}

static void slide_tiles(Level *lvl) {
    enum { HALF = LEVEL_WIDTH / 2 };

    if (lvl->logic == LEVELLOGIC_UP || lvl->logic == LEVELLOGIC_DOWN) {
        for (int x = 0; x < LEVEL_WIDTH; x++)
            pack(&lvl->cells[x], LEVEL_HEIGHT, LEVEL_WIDTH, lvl->logic == LEVELLOGIC_DOWN);
        return;
    }

    for (int y = 0; y < LEVEL_HEIGHT; y++) {
        Cell *row = &lvl->cells[y * LEVEL_WIDTH];
        switch (lvl->logic) {
        case LEVELLOGIC_LEFT:
            pack(row, LEVEL_WIDTH, 1, false);
            break;
        case LEVELLOGIC_RIGHT:
            pack(row, LEVEL_WIDTH, 1, true);
            break;
        case LEVELLOGIC_DIVERGE:
            pack(row, HALF, 1, false);
            pack(row + HALF, HALF, 1, true);
            break;
        case LEVELLOGIC_CONVERGE:
            pack(row, HALF, 1, true);
            pack(row + HALF, HALF, 1, false);
            break;
        default:
            break;
        }
    }
}

/* ========================================================================== */
/*  Scoring and level flow                                                    */
/* ========================================================================== */

static void clear_pick(Level *lvl) {
    if (lvl->has_pick)
        lvl->cells[lvl->first_pick_y * LEVEL_WIDTH + lvl->first_pick_x].flags &= (uint8_t)~CELL_SELECTED;
    lvl->has_pick = false;
}

static void on_cleared(Level *lvl) {
    const int time_bonus = LEVEL_SECONDS - (int)lvl->elapsed_ms / 1000;
    lvl->score += time_bonus;
    lvl->shuffles++;

    if (lvl->number + 1 < LEVELLOGIC_COUNT) {
        lvl->number++;
        start_level(lvl);
    } else { // the game ends after the last level
        lvl->score += lvl->shuffles * SHUFFLE_BONUS;
        lvl->status = LEVELSTATUS_WON;
    }
}

// No connectable pair left: reshuffle, which costs one shuffle.
static void on_stuck(Level *lvl) {
    if (lvl->shuffles == 0) {
        lvl->status = LEVELSTATUS_NO_SHUFFLES;
        return;
    }
    lvl->shuffles--;
    shuffle_until_playable(lvl);
}

/* ========================================================================== */
/*  Public API                                                                */
/* ========================================================================== */

void levelNewGame(Level *lvl) {
    lvl->status = LEVELSTATUS_PLAYING;
    lvl->number = 0;
    lvl->score = 0;
    lvl->shuffles = START_SHUFFLES;
    start_level(lvl);
}

bool levelUpdate(Level *lvl, float dt_ms) {
    if (lvl->status != LEVELSTATUS_PLAYING)
        return false;

    lvl->elapsed_ms += dt_ms;
    if (lvl->elapsed_ms < LEVEL_SECONDS * 1000.f)
        return false;

    clear_pick(lvl);
    lvl->score += lvl->shuffles * SHUFFLE_BONUS;
    lvl->status = LEVELSTATUS_TIME_UP;
    return true;
}

bool levelPress(Level *lvl, uint32_t x, uint32_t y) {
    if (lvl->status != LEVELSTATUS_PLAYING || x >= LEVEL_WIDTH || y >= LEVEL_HEIGHT)
        return false;

    Cell *cell = &lvl->cells[y * LEVEL_WIDTH + x];
    if (cell->icon == 0)
        return false;

    if (!lvl->has_pick) {
        lvl->has_pick = true;
        lvl->first_pick_x = (uint8_t)x;
        lvl->first_pick_y = (uint8_t)y;
        cell->flags |= CELL_SELECTED;
        return true;
    }
    if (x == lvl->first_pick_x && y == lvl->first_pick_y)
        return false;

    const int first_x = lvl->first_pick_x, first_y = lvl->first_pick_y;
    clear_pick(lvl);
    lvl->path.count = 0;
    if (!find_path(lvl, first_x, first_y, (int)x, (int)y, &lvl->path))
        return true;

    lvl->cells[first_y * LEVEL_WIDTH + first_x] = (Cell){0};
    *cell = (Cell){0};
    slide_tiles(lvl);
    lvl->score += PAIR_SCORE;
    lvl->tiles_left -= 2;

    if (lvl->tiles_left == 0)
        on_cleared(lvl);
    else if (!levelHasAnyMove(lvl))
        on_stuck(lvl);
    return true;
}

bool levelCancel(Level *lvl) {
    if (!lvl->has_pick)
        return false;
    clear_pick(lvl);
    return true;
}
