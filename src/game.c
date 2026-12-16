#include "game.h"
#include "app-context.h"
#include "level-shader.h"
#include "level.h"
#include "mesh.h"
#include "shader.h"
#include "texture.h"
#include "texture_icons_data.h"
#include "texture_tiles_data.h"
#include "tile-batch.h"
#include "type-vertex.h"
#include <cglm/cglm.h>
#include <stddef.h>
#include <stdlib.h>

enum { UNI_PITCH, UNI_QUAD, UNI_GRID, UNI_PASS, UNI_COLOR, UNI_COUNT };

struct GameData {
    Level lvl;
    Texture texture_tiles;
    Texture texture_icons;
    Mesh mesh_tiles;
    Mesh mesh_icons;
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
    data->shader = Shader_Create(level_shader_vert_src, level_shader_frag_src,
                                 vertexTexturedAttributeLocations,
                                 vertexTexturedAttributeLocationsLength);
    data->texture_tiles =
        Texture_LoadFromMemory(texture_tiles_data, texture_tiles_data_len);
    data->texture_icons =
        Texture_LoadFromMemory(texture_icons_data, texture_icons_data_len);
    // VertexTextured vertices_tiles[QUAD_VERTICES_COUNT];
    // uint16_t indices_tiles[QUAD_INDICES_COUNT];
    // const size_t vertices_tiles_size = sizeof(vertices_tiles);
    // const size_t indices_tiles_size = sizeof(indices_tiles);
    // for (uint32_t y = 0; y < LEVEL_HEIGHT; y++) {
    //     for (uint32_t x = 0; x < LEVEL_WIDTH; x++) {
    //         const uint64_t vertex_i = (x + y * LEVEL_WIDTH) * 4;
    //         // clang-format off: keep table alignment intact
    //         vertices_tiles[vertex_i + 0] = (VertexTextured){.position = {x *
    //         TILE_WIDTH,                      y * TILE_HEIGHT, 0.f},
    //         .textureCoord = {0.f,     0.f}}; vertices_tiles[vertex_i + 1] =
    //         (VertexTextured){.position = {x * TILE_WIDTH +
    //         TILE_TEXTURE_WIDTH, y * TILE_HEIGHT,                       0.f},
    //         .textureCoord = {1.f / 6, 0.f}}; vertices_tiles[vertex_i + 2] =
    //         (VertexTextured){.position = {x * TILE_WIDTH, y * TILE_HEIGHT +
    //         TILE_TEXTURE_HEIGHT, 0.f}, .textureCoord = {0.f,     .5f}};
    //         vertices_tiles[vertex_i + 3] = (VertexTextured){.position = {x *
    //         TILE_WIDTH + TILE_TEXTURE_WIDTH, y * TILE_HEIGHT +
    //         TILE_TEXTURE_HEIGHT, 0.f}, .textureCoord = {1.f / 6, .5f}};
    //         // clang-format on
    //         const uint64_t index_i = (x + y * LEVEL_WIDTH) * 6;
    //         indices_tiles[index_i + 0] = (uint16_t)(vertex_i + 0);
    //         indices_tiles[index_i + 1] = (uint16_t)(vertex_i + 1);
    //         indices_tiles[index_i + 2] = (uint16_t)(vertex_i + 2);
    //         indices_tiles[index_i + 3] = (uint16_t)(vertex_i + 2);
    //         indices_tiles[index_i + 4] = (uint16_t)(vertex_i + 1);
    //         indices_tiles[index_i + 5] = (uint16_t)(vertex_i + 3);
    //     }
    // }
    // data->mesh_tiles =
    //     Mesh_Create(vertexTexturedDescription,
    //     vertexTexturedDescriptionLength,
    //                 vertices_tiles, vertices_tiles_size, indices_tiles,
    //                 indices_tiles_size, MeshIndexTypeUint16);

    // static const size_t vertices_icons_count = LEVEL_WIDTH * LEVEL_HEIGHT *
    // 4; VertexTextured vertices_icons[vertices_icons_count]; static const
    // size_t vertices_icons_size =
    //     vertices_icons_count * sizeof(vertices_icons[0]);
    // static const size_t indices_icons_count = LEVEL_WIDTH * LEVEL_HEIGHT * 6;
    // uint16_t indices_icons[indices_icons_count];
    // static const size_t indices_icons_size =
    //     indices_icons_count * sizeof(indices_icons[0]);
    // for (uint32_t y = 0; y < LEVEL_HEIGHT; y++) {
    //     for (uint32_t x = 0; x < LEVEL_WIDTH; x++) {
    //         const uint64_t i = (x + y * LEVEL_WIDTH);
    //         const uint32_t tile_id = i % (ICONS_COLS_COUNT *
    //         ICONS_ROWS_COUNT); const uint32_t tile_x = tile_id %
    //         ICONS_COLS_COUNT; const uint32_t tile_y = tile_id /
    //         ICONS_COLS_COUNT; const uint64_t vertex_i = i * 4;
    //         // clang-format off: keep table alignment intact
    //         vertices_icons[vertex_i + 0] = (VertexTextured){.position = {x *
    //         TILE_WIDTH,       y * TILE_HEIGHT,       0.f}, .textureCoord =
    //         {(float)tile_x / ICONS_COLS_COUNT,       (float)tile_y /
    //         ICONS_ROWS_COUNT}}; vertices_icons[vertex_i + 1] =
    //         (VertexTextured){.position = {(x + 1) * TILE_WIDTH, y *
    //         TILE_HEIGHT,       0.f}, .textureCoord = {(float)(tile_x + 1) /
    //         ICONS_COLS_COUNT, (float)tile_y / ICONS_ROWS_COUNT}};
    //         vertices_icons[vertex_i + 2] = (VertexTextured){.position = {x *
    //         TILE_WIDTH,       (y + 1) * TILE_HEIGHT, 0.f}, .textureCoord =
    //         {(float)tile_x / ICONS_COLS_COUNT,       (float)(tile_y + 1) /
    //         ICONS_ROWS_COUNT}}; vertices_icons[vertex_i + 3] =
    //         (VertexTextured){.position = {(x + 1) * TILE_WIDTH, (y + 1) *
    //         TILE_HEIGHT, 0.f}, .textureCoord = {(float)(tile_x + 1) /
    //         ICONS_COLS_COUNT, (float)(tile_y + 1) / ICONS_ROWS_COUNT}};
    //         // clang-format on
    //         const uint64_t index_i = i * 6;
    //         indices_icons[index_i + 0] = (uint16_t)(vertex_i + 0);
    //         indices_icons[index_i + 1] = (uint16_t)(vertex_i + 1);
    //         indices_icons[index_i + 2] = (uint16_t)(vertex_i + 2);
    //         indices_icons[index_i + 3] = (uint16_t)(vertex_i + 2);
    //         indices_icons[index_i + 4] = (uint16_t)(vertex_i + 1);
    //         indices_icons[index_i + 5] = (uint16_t)(vertex_i + 3);
    //     }
    // }
    // data->mesh_icons =
    //     Mesh_Create(vertexTexturedDescription,
    //     vertexTexturedDescriptionLength,
    //                 vertices_icons, vertices_icons_size, indices_icons,
    //                 indices_icons_size, MeshIndexTypeUint16);
    static const AttribLocation attribs[] = {{.name = "inTile", .location = 0}};
    data->shader =
        Shader_Create(level_shader_vert_src, level_shader_frag_src, attribs, 1);

    data->uniforms[UNI_PITCH] = (UniformLocation){.name = "uPitch"};
    data->uniforms[UNI_QUAD] = (UniformLocation){.name = "uQuadSize"};
    data->uniforms[UNI_GRID] = (UniformLocation){.name = "uGrid"};
    data->uniforms[UNI_PASS] = (UniformLocation){.name = "uPass"};
    data->uniforms[UNI_COLOR] = (UniformLocation){.name = "uColor"};
    Shader_GetUniformLocations(data->shader, data->uniforms, UNI_COUNT);

    data->batch = TileBatch_Create(0, LEVEL_CELLS);
    levelInit(&data->lvl, 0);
    rebuildBatch(data);

    levelInit(&data->lvl, 0);
    return 0;
}
void gameDestroy(void *gamedata) {
    struct GameData *data = gamedata;
    Mesh_Destroy(&data->mesh_icons);
    Mesh_Destroy(&data->mesh_tiles);
    Texture_Destroy(&data->texture_tiles);
    Texture_Destroy(&data->texture_icons);
    Shader_Destroy(data->shader);
    free(gamedata);
}

void gameRender(void *gamedata) {
    struct GameData *data = gamedata;
    Shader_Apply(data->shader);
    mat4 model = GLM_MAT4_IDENTITY_INIT;
    const int horizontal_offset =
        (int)(data->width - TILE_WIDTH * LEVEL_WIDTH) / 2;
    const int vertical_offset =
        (int)(data->height - TILE_HEIGHT * LEVEL_HEIGHT) / 2;
    glm_translate_make(model, (vec3){horizontal_offset, vertical_offset, 0.f});
    mat4 mvp = GLM_MAT4_IDENTITY_INIT;
    glm_mat4_mul(data->matrix_projection, model, mvp);
    Shader_SetMVP(data->shader, mvp);
    glUniform2f(data->uniforms[UNI_PITCH].location, TILE_WIDTH, TILE_HEIGHT);

    glUniform1i(data->uniforms[UNI_PASS].location, 0);
    glUniform2f(data->uniforms[UNI_QUAD].location, TILE_TEXTURE_WIDTH,
                TILE_TEXTURE_HEIGHT);
    glUniform2i(data->uniforms[UNI_GRID].location, 6, 2);
    Texture_Bind(data->texture_tiles);
    TileBatch_Render(data->batch);

    glUniform1i(data->uniforms[UNI_PASS].location, 1);
    glUniform2f(data->uniforms[UNI_QUAD].location, TILE_WIDTH, TILE_HEIGHT);
    glUniform2i(data->uniforms[UNI_GRID].location, ICONS_COLS_COUNT,
                ICONS_ROWS_COUNT);
    glUniform1i(data->uniforms[UNI_COLOR].location, data->lvl.color);
    Texture_Bind(data->texture_icons);
    TileBatch_Render(data->batch);
    // Texture_Bind(data->texture_tiles);
    // Mesh_Render(data->mesh_tiles);
    // Texture_Bind(data->texture_icons);
    // Mesh_Render(data->mesh_icons);
}

void gameResizeWindow(void *gamedata, int width, int height) {
    struct GameData *data = gamedata;
    glm_ortho(0.f, width, height, 0.f, 1.f, -1.f, data->matrix_projection);
    data->width = width;
    data->height = height;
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