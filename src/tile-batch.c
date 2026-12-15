#include "tile-batch.h"
#include <stddef.h>

TileBatch TileBatch_Create(GLuint loc, int capacity) {
    TileBatch b = {0};
    glGenVertexArrays(1, &b.vao);
    glBindVertexArray(b.vao);

    glGenBuffers(1, &b.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, b.vbo);
    glBufferData(GL_ARRAY_BUFFER, capacity * sizeof(TileInstance), NULL,
                 GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(loc);
    glVertexAttribIPointer(loc, 4, GL_UNSIGNED_BYTE, sizeof(TileInstance),
                           (const void *)0);
    glVertexAttribDivisor(loc, 1); // <- this line is "instancing"

    glBindVertexArray(0);
    return b;
}

void TileBatch_Destroy(TileBatch *b) {
    if (!b || !b->vao)
        return;
    glDeleteBuffers(1, &b->vbo);
    glDeleteVertexArrays(1, &b->vao);
    *b = (TileBatch){0};
}

void TileBatch_Update(TileBatch *b, const TileInstance *inst, int count) {
    glBindBuffer(GL_ARRAY_BUFFER, b->vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, count * sizeof(TileInstance), inst);
    b->count = count;
}

void TileBatch_Render(const TileBatch b) {
    glBindVertexArray(b.vao);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, b.count);
}