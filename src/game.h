#ifndef GAME_H
#define GAME_H

#include "app-context.h"

int gameCreate(AppContext *app);
void gameDestroy(void* gamedata);

void gameRender(void* gamedata);

#endif