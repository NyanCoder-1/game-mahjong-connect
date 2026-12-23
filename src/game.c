#include "game.h"
#include "app-context.h"
#include "level-shader.h"
#include "level.h"
#include "shader.h"
#include "texture.h"
#include "texture_icons_data.h"
#include "texture_tiles_data.h"
#include "tile-batch.h"
#include <cglm/cglm.h>
#include <stddef.h>
#include <stdlib.h>

enum { UNI_PITCH, UNI_QUAD, UNI_GRID, UNI_PASS, UNI_COLOR, UNI_COUNT };

struct GameData {
    Level lvl;
    Texture texture_tiles;
    Texture texture_icons;
    Shader shader;

    UniformLocation uniforms[UNI_COUNT];
    TileBatch batch;

    mat4 matrix_projection;
    int width;
    int height;
};
enum {
    TILE_WIDTH = 40,
    TILE_HEIGHT = 50,
    TILE_TEXTURE_WIDTH = 46,
    TILE_TEXTURE_HEIGHT = 56,
    QUAD_VERTICES_COUNT = LEVEL_WIDTH * LEVEL_HEIGHT * 4,
    QUAD_INDICES_COUNT = LEVEL_WIDTH * LEVEL_HEIGHT * 6,
};

static void rebuildBatch(struct GameData *d);

int gameCreate(AppContext *app) {
    struct GameData *data = calloc(1, sizeof(struct GameData));
    app->gamedata = data;
    data->texture_tiles = Texture_LoadFromMemory(texture_tiles_data, texture_tiles_data_len);
    data->texture_icons = Texture_LoadFromMemory(texture_icons_data, texture_icons_data_len);
    static const AttribLocation attribs[] = {{.name = "inTile", .location = 0}};
    data->shader = Shader_Create(level_shader_vert_src, level_shader_frag_src, attribs, 1);

    data->uniforms[UNI_PITCH] = (UniformLocation){.name = "uPitch"};
    data->uniforms[UNI_QUAD] = (UniformLocation){.name = "uQuadSize"};
    data->uniforms[UNI_GRID] = (UniformLocation){.name = "uGrid"};
    data->uniforms[UNI_PASS] = (UniformLocation){.name = "uPass"};
    data->uniforms[UNI_COLOR] = (UniformLocation){.name = "uColor"};
    Shader_GetUniformLocations(data->shader, data->uniforms, UNI_COUNT);

    data->batch = TileBatch_Create(0, LEVEL_CELLS);
    levelNewGame(&data->lvl);
    rebuildBatch(data);

    return 0;
}
void gameDestroy(void *gamedata) {
    struct GameData *data = gamedata;
    TileBatch_Destroy(&data->batch);
    Texture_Destroy(&data->texture_tiles);
    Texture_Destroy(&data->texture_icons);
    Shader_Destroy(data->shader);
    free(gamedata);
}

void gameUpdate(void *gamedata, float dt_ms) {
    struct GameData *data = gamedata;
    if (levelUpdate(&data->lvl, dt_ms))
        rebuildBatch(data);
}

void gameRender(void *gamedata) {
    struct GameData *data = gamedata;
    Shader_Apply(data->shader);
    mat4 model = GLM_MAT4_IDENTITY_INIT;
    const int horizontal_offset = (int)(data->width - TILE_WIDTH * LEVEL_WIDTH) / 2;
    const int vertical_offset = (int)(data->height - TILE_HEIGHT * LEVEL_HEIGHT) / 2;
    glm_translate_make(model, (vec3){horizontal_offset, vertical_offset, 0.f});
    mat4 mvp = GLM_MAT4_IDENTITY_INIT;
    glm_mat4_mul(data->matrix_projection, model, mvp);
    Shader_SetMVP(data->shader, mvp);
    glUniform2f(data->uniforms[UNI_PITCH].location, TILE_WIDTH, TILE_HEIGHT);

    glUniform1i(data->uniforms[UNI_PASS].location, 0);
    glUniform2f(data->uniforms[UNI_QUAD].location, TILE_TEXTURE_WIDTH, TILE_TEXTURE_HEIGHT);
    glUniform2i(data->uniforms[UNI_GRID].location, 6, 2);
    Texture_Bind(data->texture_tiles);
    TileBatch_Render(data->batch);

    glUniform1i(data->uniforms[UNI_PASS].location, 1);
    glUniform2f(data->uniforms[UNI_QUAD].location, TILE_WIDTH, TILE_HEIGHT);
    glUniform2i(data->uniforms[UNI_GRID].location, ICONS_COLS_COUNT, ICONS_ROWS_COUNT);
    glUniform1i(data->uniforms[UNI_COLOR].location, data->lvl.color);
    Texture_Bind(data->texture_icons);
    TileBatch_Render(data->batch);
}

void gameResizeWindow(void *gamedata, int width, int height) {
    struct GameData *data = gamedata;
    glm_ortho(0.f, width, height, 0.f, 1.f, -1.f, data->matrix_projection);
    data->width = width;
    data->height = height;
}
void gameClickLeft(void *gamedata, int x, int y) {
    struct GameData *data = gamedata;
    if (data->lvl.status != LEVELSTATUS_PLAYING) {
        levelNewGame(&data->lvl);
        rebuildBatch(data);
        return;
    }
    const int GAME_AREA_X = (int)(data->width - TILE_WIDTH * LEVEL_WIDTH) / 2;
    const int GAME_AREA_Y = (int)(data->height - TILE_HEIGHT * LEVEL_HEIGHT) / 2;
    const int GAME_AREA_WIDTH = TILE_WIDTH * LEVEL_WIDTH;
    const int GAME_AREA_HEIGHT = TILE_HEIGHT * LEVEL_HEIGHT;
    if (x >= GAME_AREA_X && x < GAME_AREA_X + GAME_AREA_WIDTH && y >= GAME_AREA_Y && y < GAME_AREA_Y + GAME_AREA_HEIGHT) {
        const uint32_t tile_x = (x - GAME_AREA_X) / TILE_WIDTH;
        const uint32_t tile_y = (y - GAME_AREA_Y) / TILE_HEIGHT;
        bool update_board = levelPress(&data->lvl, tile_x, tile_y);
        if (update_board)
            rebuildBatch(gamedata);
    }
}
void gameClickRight(void *gamedata, int x, int y) {
    (void)x;
    (void)y;
    struct GameData *data = gamedata;
    bool update_board = levelCancel(&data->lvl);
    if (update_board)
        rebuildBatch(gamedata);
}

static void rebuildBatch(struct GameData *d) {
    TileInstance inst[LEVEL_CELLS];
    int n = 0;
    for (int y = 0; y < LEVEL_HEIGHT; y++)
        for (int x = 0; x < LEVEL_WIDTH; x++) {
            Cell c = d->lvl.cells[x + y * LEVEL_WIDTH];
            if (c.icon == 0)
                continue; // removed tile: simply not drawn
            inst[n++] = (TileInstance){x, y, c.icon, (c.flags & CELL_SELECTED) ? 1 : 0};
        }
    TileBatch_Update(&d->batch, inst, n);
}