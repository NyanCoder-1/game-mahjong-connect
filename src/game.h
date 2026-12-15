#ifndef GAME_H
#define GAME_H

#include "app-context.h"
#include <cglm/cglm.h>

int gameCreate(AppContext *app);
void gameDestroy(void* gamedata);

void gameRender(void* gamedata);

void gameResizeWindow(void* gamedata, int width, int height);

#endif