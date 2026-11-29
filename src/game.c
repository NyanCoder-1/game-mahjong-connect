#include "app-context.h"
#include "game.h"
#include "level.h"
#include <stdlib.h>

struct GameData {
	Level lvl;
};

int gameCreate(AppContext* app) {
	gameDestroy(app->gamedata);
	struct GameData* data = calloc(1, sizeof(struct GameData));
	app->gamedata = data;
	levelInit(&data->lvl, 0);
	return 0;
}
void gameDestroy(void* gamedata) {
}

void gameRender(void* gamedata) {
}