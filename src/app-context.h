#ifndef APP_CONTEXT_H
#define APP_CONTEXT_H

#include "music.h"
#include <SDL3/SDL_video.h>
#include <stdbool.h>
#include <stdint.h>

#if defined(USE_GLAD)
#include <glad/gles2.h>
#else
#include <GLES3/gl3.h>
#endif

typedef struct AppContext {
    void *gamedata;
    SDL_Window *window;
    SDL_GLContext glContext;
    int windowWidth;
    int windowHeight;
    double mousePositionX;
    double mousePositionY;

    MusicPlayer *music;
    uint64_t lastTicks; // for the game timer

    bool isRunning : 1;
    bool isResize : 1;
} AppContext;

#endif // APP_CONTEXT_H
