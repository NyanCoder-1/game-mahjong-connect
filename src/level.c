#include "level.h"

void levelInit(Level* lvl, uint32_t level) {
	for (uint32_t i = 0; i < LEVEL_HEIGHT * LEVEL_WIDTH; i++)
		lvl->cells[i] = LEVELCELL_DUMMY;
	lvl->logic = level % LEVELLOGIC_COUNT;
}
void levelPress(Level* lvl, double x, double y) {
}
void levelCancel(Level* lvl) {
}