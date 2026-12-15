#ifndef TILE_BATCH_H
#define TILE_BATCH_H

#include <stdint.h>

#if defined(USE_GLAD)
#include <glad/gles2.h>
#else
#include <GLES3/gl3.h>
#endif

typedef struct TileInstance { uint8_t x, y, icon, row; } TileInstance;

typedef struct TileBatch {
    GLuint vao;
    GLuint vbo;
    GLsizei count;
} TileBatch;

TileBatch TileBatch_Create(GLuint attribLocation, int capacity);
void TileBatch_Destroy(TileBatch *batch);
void TileBatch_Update(TileBatch *batch, const TileInstance *instances,
                      int count);
void TileBatch_Render(const TileBatch batch);

#endif