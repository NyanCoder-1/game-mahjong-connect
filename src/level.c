#include "level.h"

void levelInit(Level *lvl, uint32_t level) {
    for (uint32_t i = 0; i < LEVEL_HEIGHT * LEVEL_WIDTH; i++) {
        uint32_t tile_id = i % (ICONS_COLS_COUNT * ICONS_ROWS_COUNT) + 1;
        lvl->cells[i] = (Cell){.icon = tile_id, .flags = 0};
    }
    lvl->cells[0].flags = CELL_SELECTED;
    lvl->cells[8].flags = CELL_SELECTED;
    lvl->logic = level % LEVELLOGIC_COUNT;
}
void levelPress(Level *lvl, uint32_t x, uint32_t y) {}
void levelCancel(Level *lvl) {}