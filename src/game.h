#ifndef GAME_H
#define GAME_H

#include "app-context.h"
#include <cglm/cglm.h>

int gameCreate(AppContext *app);
void gameDestroy(void *gamedata);

void gameUpdate(void *gamedata, float dt_ms);
void gameRender(void *gamedata);

void gameResizeWindow(void *gamedata, int width, int height);
void gameClickLeft(void *gamedata, int x, int y);
void gameClickRight(void *gamedata, int x, int y);

#endif