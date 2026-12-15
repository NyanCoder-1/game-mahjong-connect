#ifndef LEVEL_H
#define LEVEL_H

#include <stdint.h>

enum {
    LEVEL_WIDTH = 16,
    LEVEL_HEIGHT = 9,
};

enum LevelCells {
    LEVELCELL_CLEAR,
    LEVELCELL_DUMMY,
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

typedef struct Level {
    enum LevelCells cells[LEVEL_HEIGHT * LEVEL_WIDTH];
    enum LevelLogic logic;
} Level;

void levelInit(Level *lvl, uint32_t level);
void levelPress(Level *lvl, uint32_t x, uint32_t y);
void levelCancel(Level *lvl);

#endif