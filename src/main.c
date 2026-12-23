#include "SDL3/SDL_events.h"
#include "app-context.h"
#include "bgm1.h"
#include "bgm2.h"
#include "bgm3.h"
#include "game.h"
#include "music.h"
#include "soundfont.h"
#include <cglm/cglm.h>
#include <stdbool.h>
#include <time.h>

#if defined(USE_GLAD)
#include <glad/gles2.h>
#else
#include <GLES3/gl3.h>
#endif

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

static void main_loop(AppContext *ctx);

static SDL_AppResult createWindow(AppContext *ctx);
static SDL_AppResult initGL(AppContext *ctx);
static void freeResources(AppContext *ctx);

static void onMusicTrackEnd(void *userdata, size_t trackIndex);

// static const char *const musicFiles[] = {"assets/1.mid", "assets/2.mid", "assets/3.mid"};
static const MusicData musicFilesData[] = {(MusicData){.data = bgm1, .size = bgm1_len}, (MusicData){.data = bgm2, .size = bgm2_len}, (MusicData){.data = bgm3, .size = bgm3_len}};

enum { MusicFileCount = sizeof(musicFilesData) / sizeof(musicFilesData[0]) };

static SDL_AppResult SDL_Fail() {
    SDL_LogError(SDL_LOG_CATEGORY_CUSTOM, "Error %s", SDL_GetError());
    return SDL_APP_FAILURE;
}

int main() {
    srand(time(NULL));

    AppContext ctx = {
        .isRunning = true,
    };

    SDL_AppResult result = createWindow(&ctx);
    if (result != SDL_APP_CONTINUE) {
        freeResources(&ctx);
        return 1;
    }
    result = initGL(&ctx);
    if (result != SDL_APP_CONTINUE) {
        freeResources(&ctx);
        return 1;
    }

    if (gameCreate(&ctx) != 0) {
        freeResources(&ctx);
        return 1;
    }
    int width, height;
    SDL_GetWindowSizeInPixels(ctx.window, &width, &height);
    gameResizeWindow(ctx.gamedata, width, height);

    // ctx.music = musicCreate("assets/soundfont.sf2", musicFiles, MusicFileCount, onMusicTrackEnd, &ctx);
    ctx.music = musicCreateFromMemory((MusicData){.data = soundfont, .size = soundfont_len}, musicFilesData, MusicFileCount, onMusicTrackEnd, &ctx);
    if (!ctx.music) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Music initialization failed");
        freeResources(&ctx);
        return 1;
    }
    if (!musicPlay(ctx.music)) {
        freeResources(&ctx);
        return 1;
    }

    ctx.lastTicks = SDL_GetTicks();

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

static void main_loop(AppContext *ctx) {
    musicUpdate(ctx->music);

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            ctx->isRunning = false;
            return;
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            if (event.button.button == SDL_BUTTON_LEFT)
                gameClickLeft(ctx->gamedata, event.button.x, event.button.y);
            if (event.button.button == SDL_BUTTON_RIGHT)
                gameClickRight(ctx->gamedata, event.button.x, event.button.y);
        }
    }
    const Uint64 now = SDL_GetTicks();
    gameUpdate(ctx->gamedata, (float)(now - ctx->lastTicks));
    ctx->lastTicks = now;

    int width, height;
    SDL_GetWindowSizeInPixels(ctx->window, &width, &height);
    bool isResized = ctx->windowWidth != width || ctx->windowHeight != height;
    if (isResized) {
        ctx->windowWidth = width;
        ctx->windowHeight = height;
        glViewport(0, 0, ctx->windowWidth, ctx->windowHeight);
        gameResizeWindow(ctx->gamedata, width, height);
        ctx->isResize = true;
    } else {
        ctx->isResize = false;
    }
    glClearColor(0.f, 0.f, 0.f, 1.f);
    // glClearColor(0x25 / 255.f, 0xa9 / 255.f, 0xf8 / 255.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    gameRender(ctx->gamedata);

    SDL_GL_SwapWindow(ctx->window);
}

enum {
#ifndef __EMSCRIPTEN__
    WindowInitialWidth = 1280,
    WindowInitialHeight = 720,
#endif
    // SVGA
    WindowMinimumWidth = 800,
    WindowMinimumHeight = 600
};
static SDL_AppResult createWindow(AppContext *ctx) {
#ifdef _WIN32
    SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL, "1");
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");
#endif
    SDL_SetLogPriority(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_VERBOSE);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_RENDER, SDL_LOG_PRIORITY_VERBOSE);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        return SDL_Fail();
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 1);
    SDL_SetLogPriority(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_VERBOSE);
#ifndef __EMSCRIPTEN__
    if (!SDL_GL_LoadLibrary(NULL)) {
        SDL_Log("GL load failed: %s", SDL_GetError());
    }
#else
    int WindowInitialWidth = 1280;
    int WindowInitialHeight = 720;
    emscripten_get_canvas_element_size("#canvas", &WindowInitialWidth, &WindowInitialHeight);
#endif
    ctx->window = SDL_CreateWindow("Window", WindowInitialWidth, WindowInitialHeight, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!ctx->window) {
        return SDL_Fail();
    }
    SDL_SetWindowMinimumSize(ctx->window, WindowMinimumWidth, WindowMinimumHeight);
    // SDL_SetWindowRelativeMouseMode(ctx->window, true);
    return SDL_APP_CONTINUE;
}
static SDL_AppResult initGL(AppContext *ctx) {
    SDL_GLContext glContext = SDL_GL_CreateContext(ctx->window);
    if (!glContext) {
        return SDL_Fail();
    }
    ctx->glContext = glContext;

#if defined(USE_GLAD)
    if (!gladLoadGLES2((GLADloadfunc)SDL_GL_GetProcAddress)) {
        SDL_LogError(SDL_LOG_CATEGORY_CUSTOM, "Failed to load GLES functions");
        return SDL_APP_FAILURE;
    }
#endif

    SDL_ShowWindow(ctx->window);

    // glEnable(GL_DEPTH_TEST);
    // glEnable(GL_STENCIL_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    // glDepthMask(GL_TRUE);
    // glEnable(GL_CULL_FACE);
    // glFrontFace(GL_CW);
    SDL_GetWindowSizeInPixels(ctx->window, &ctx->windowWidth, &ctx->windowHeight);
    glViewport(0, 0, ctx->windowWidth, ctx->windowHeight);

    return SDL_APP_CONTINUE;
}
static void freeResources(AppContext *ctx) {
    musicDestroy(ctx->music);
    ctx->music = NULL;

    gameDestroy(ctx->gamedata);
#if !__EMSCRIPTEN__
    if (ctx->glContext)
        SDL_GL_DestroyContext(ctx->glContext);
    if (ctx->window)
        SDL_DestroyWindow(ctx->window);
    SDL_Quit();
#endif
}

static void onMusicTrackEnd(void *userdata, size_t trackIndex) {
    AppContext *ctx = userdata;

    // SDL_Log("Music track finished!");

    // Game logic goes here.
    // For example: transition to another screen.
}
