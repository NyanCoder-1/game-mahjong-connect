cmake_minimum_required(VERSION 4.5)

project(game-pokemon-mahjong LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
#set(CMAKE_COMPILE_WARNING_AS_ERROR ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
cmake_path(NORMAL_PATH PROJECT_DIR)
set(SOURCE_DIR "${PROJECT_DIR}/src")

include(FetchContent)

#===============================================================================
# SDL
#===============================================================================
FetchContent_Declare(
    sdl
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        f00dc919ca35b9756316e86c4777392de442f9b2
    GIT_SUBMODULES ""
)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_DEPS_SHARED OFF CACHE BOOL "" FORCE)

set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL_DOCS OFF CACHE BOOL "" FORCE)

set(SDL_AUDIO ON CACHE BOOL "" FORCE)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
set(SDL_JOYSTICK ON CACHE BOOL "" FORCE)
set(SDL_HIDAPI ON CACHE BOOL "" FORCE)
set(SDL_HIDAPI_JOYSTICK ON CACHE BOOL "" FORCE)
set(SDL_OPENGLES ON CACHE BOOL "" FORCE)
set(SDL_OPENGL OFF CACHE BOOL "" FORCE)

set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG OFF CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(sdl)

#===============================================================================
# cglm
#===============================================================================
FetchContent_Declare(
  cglm
  GIT_REPOSITORY https://github.com/recp/cglm.git
  GIT_TAG        144d1e7c29b3b0c6dede7917a0476cc95248559c
  GIT_SUBMODULES ""
)
FetchContent_MakeAvailable(cglm)

#===============================================================================
# stb
#===============================================================================
FetchContent_Declare(
  stb
  GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG        21866938dc8288aec83f31bb02e655a0d3847cd7
  GIT_SUBMODULES ""
)
FetchContent_MakeAvailable(stb)

#===============================================================================
# miniaudio
#===============================================================================
set(ENABLE_SF3 ON CACHE BOOL "" FORCE)
set(STB_VORBIS ON CACHE BOOL "" FORCE)
set(WITH_FLOAT ON CACHE BOOL "" FORCE)
set(FLUIDLITE_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(FLUIDLITE_BUILD_SHARED OFF CACHE BOOL "" FORCE)

set(MINIAUDIO_INSTALL OFF CACHE BOOL "" FORCE)
set(MINIAUDIO_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(MINIAUDIO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MINIAUDIO_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(MINIAUDIO_NO_LIBVORBIS ON CACHE BOOL "" FORCE)
set(MINIAUDIO_NO_LIBOPUS ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        0.11.26
    GIT_SHALLOW    TRUE
)

#===============================================================================
# tsf_tml
#===============================================================================
FetchContent_Declare(
    tsf_tml
    GIT_REPOSITORY https://github.com/schellingb/TinySoundFont.git
    GIT_TAG        853a0a171759f1ddba0de1442133a75912bbeffa
    GIT_SHALLOW    FALSE
)
FetchContent_MakeAvailable(miniaudio tsf_tml)

set(INCLUDE_DIR
    ${SOURCE_DIR}
    ${sdl_SOURCE_DIR}/include
    ${cglm_SOURCE_DIR}/include
    ${stb_SOURCE_DIR}
    ${tsf_tml_SOURCE_DIR}
)

add_executable(game-pokemon-mahjong src/main.c
    src/app-context.h "src/game.c" "src/game.h" "src/level.c" "src/level.h" "src/mesh.c" "src/shader.c" "src/texture.c" "src/tile-batch.c" "src/music.c")

add_library(gles3 INTERFACE)

if(WIN32)
    # No GLES on Windows: use a generated loader (glad) + ANGLE DLLs at runtime
    add_library(glad STATIC ${PROJECT_DIR}/third_party/glad/src/gles2.c ${PROJECT_DIR}/third_party/glad/src/egl.c)
    target_include_directories(glad PUBLIC ${PROJECT_DIR}/third_party/glad/include)
    target_compile_definitions(glad INTERFACE USE_GLAD=1)
    target_link_libraries(gles3 INTERFACE glad)

    set(ANGLE_ROOT "${PROJECT_DIR}/vcpkg_installed/x64-windows")
    set(ANGLE_DLL_DIR "${ANGLE_ROOT}/$<$<CONFIG:Debug>:debug/>bin")
    set(ANGLE_ZLIB_DLL "$<IF:$<CONFIG:Debug>,zd.dll,z.dll>")

    add_custom_command(TARGET game-pokemon-mahjong POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ANGLE_DLL_DIR}/libEGL.dll"
            "${ANGLE_DLL_DIR}/libGLESv2.dll"
            "${ANGLE_DLL_DIR}/${ANGLE_ZLIB_DLL}"
            $<TARGET_FILE_DIR:game-pokemon-mahjong>
        COMMAND_EXPAND_LISTS)
elseif (${CMAKE_SYSTEM_NAME} MATCHES "Emscripten")
    target_link_options(game-pokemon-mahjong PRIVATE "SHELL:-sFULL_ES3=1 -sSTACK_SIZE=8388608 -sALLOW_MEMORY_GROWTH -sFILESYSTEM=1")
else() # Linux
    find_package(OpenGL REQUIRED COMPONENTS GLES3)
    target_link_libraries(gles3 INTERFACE OpenGL::GLES3)
endif()

target_link_libraries(game-pokemon-mahjong PRIVATE gles3 SDL3::SDL3 cglm miniaudio)

#===============================================================================
# embed assets
#===============================================================================
find_program(XXD_EXECUTABLE xxd REQUIRED)

set(EMBEDDED_ASSETS
    "assets/tiles.png:texture_tiles_data"
    "assets/icons.png:texture_icons_data"
    "assets/soundfont.sf2:soundfont"
    "assets/1.mid:bgm1"
    "assets/2.mid:bgm2"
    "assets/3.mid:bgm3"
)

set(EMBED_OUT_DIR "${PROJECT_DIR}/generated")
file(MAKE_DIRECTORY "${EMBED_OUT_DIR}")

set(GENERATED_HEADERS "")

foreach(pair IN LISTS EMBEDDED_ASSETS)
    string(REPLACE ":" ";" pair_parts "${pair}")
    list(GET pair_parts 0 asset_rel)
    list(GET pair_parts 1 var_name)

    set(asset_abs "${PROJECT_DIR}/${asset_rel}")
    set(out_header "${EMBED_OUT_DIR}/${var_name}.h")

    add_custom_command(
        OUTPUT "${out_header}"
        COMMAND ${CMAKE_COMMAND}
            -DXXD=${XXD_EXECUTABLE}
            -DINPUT=${asset_abs}
            -DOUTPUT=${out_header}
            -DVAR_NAME=${var_name}
            -P "${PROJECT_DIR}/cmake/EmbedAsset.cmake"
        DEPENDS "${asset_abs}" "${PROJECT_DIR}/cmake/EmbedAsset.cmake"
        COMMENT "Embedding ${asset_rel} -> ${var_name}.h"
        VERBATIM
    )

    list(APPEND GENERATED_HEADERS "${out_header}")
endforeach()

add_custom_target(generate_embedded_headers DEPENDS ${GENERATED_HEADERS})
add_dependencies(game-pokemon-mahjong generate_embedded_headers)
target_include_directories(game-pokemon-mahjong PRIVATE ${INCLUDE_DIR} "${EMBED_OUT_DIR}")

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER meta)
