#ifndef APP_CONTEXT_H
#define APP_CONTEXT_H

#include <GLES3/gl3.h>
#include <SDL3/SDL_video.h>
#include <stdbool.h>

typedef struct AppContext {
    SDL_Window *window;
    int windowWidth;
    int windowHeight;
    double mousePositionX;
    double mousePositionY;

    bool isRunning : 1;
    bool isResize : 1;
} AppContext;

#endif // APP_CONTEXT_H
