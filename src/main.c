#include "app-context.h"
#include <GLES3/gl3.h>
#include <stdbool.h>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

static void main_loop(AppContext *ctx);

static int createWindow(AppContext *ctx);
static int initGL(AppContext *ctx);
static void freeResources(AppContext *ctx);

SDL_AppResult SDL_Fail()
{
    SDL_LogError(SDL_LOG_CATEGORY_CUSTOM, "Error %s", SDL_GetError());
    return SDL_APP_FAILURE;
}

int main()
{
    AppContext ctx = {
        .isRunning = true,
    };

    int result = createWindow(&ctx);
    if (result) {
        return result;
    }
    result = initGL(&ctx);
    if (result) {
        return result;
    }

#if __EMSCRIPTEN__
    // on Emscripten, we cannot have an infinite loop in main. Instead, we must
    // tell emscripten to call our main loop.
    emscripten_set_main_loop_arg((void (*)(void *))main_loop, &ctx, 0, 1);
#else
    while (ctx.isRunning) {
        main_loop(&ctx);
    }
#endif

    freeResources(&ctx);

    return 0;
}

static void main_loop(AppContext *ctx)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            ctx->isRunning = false;
        }
    }
    int width, height;
    SDL_GetWindowSizeInPixels(ctx->window, &width, &height);
    bool isResized = ctx->windowWidth != width || ctx->windowHeight != height;
    if (isResized) {
        ctx->windowWidth = width;
        ctx->windowHeight = height;
        glViewport(0, 0, ctx->windowWidth, ctx->windowHeight);
        ctx->isResize = true;
    } else {
        ctx->isResize = false;
    }
    glClearColor(0x25 / 255.f, 0xa9 / 255.f, 0xf8 / 255.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    SDL_GL_SwapWindow(ctx->window);
}

#ifndef __EMSCRIPTEN__
constexpr int WindowInitialWidth = 1280;
constexpr int WindowInitialHeight = 720;
#endif
constexpr int WindowMinimumWidth = 640;
constexpr int WindowMinimumHeight = 360;
static int createWindow(AppContext *ctx)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        return SDL_Fail();
    }
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 8);
#ifdef __EMSCRIPTEN__
    int WindowInitialWidth = 1280;
    int WindowInitialHeight = 720;
    emscripten_get_canvas_element_size("#canvas", &WindowInitialWidth, &WindowInitialHeight);
#endif
    ctx->window = SDL_CreateWindow("Window", WindowInitialWidth, WindowInitialHeight, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!ctx->window) {
        return SDL_Fail();
    }
    SDL_SetWindowMinimumSize(ctx->window, WindowMinimumWidth, WindowMinimumHeight);
    SDL_SetWindowRelativeMouseMode(ctx->window, true);
    return 0;
}
static int initGL(AppContext *ctx)
{
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GLContext glContext = SDL_GL_CreateContext(ctx->window);
    if (!glContext) {
        return SDL_Fail();
    }
    SDL_ShowWindow(ctx->window);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glFrontFace(GL_CW);
    SDL_GetWindowSize(ctx->window, &ctx->windowWidth, &ctx->windowHeight);
    glViewport(0, 0, ctx->windowWidth, ctx->windowHeight);

    return 0;
}
static void freeResources(AppContext *ctx)
{
#if !__EMSCRIPTEN__
    SDL_DestroyWindow(ctx->window);
    SDL_Quit();
#endif
}
