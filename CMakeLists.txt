cmake_minimum_required(VERSION 3.16)

project(game-pokemon-mahjong LANGUAGES C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
#set(CMAKE_COMPILE_WARNING_AS_ERROR ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
cmake_path(NORMAL_PATH PROJECT_DIR)
set(SOURCE_DIR "${PROJECT_DIR}/src")

include(FetchContent)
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

set(INCLUDE_DIR
    ${SOURCE_DIR}
    ${sdl_SOURCE_DIR}/include
)

add_executable(game-pokemon-mahjong src/main.c
    src/app-context.h "src/game.c" "src/game.h" "src/level.c" "src/level.h")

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
else() # Linux
    find_package(OpenGL REQUIRED COMPONENTS GLES3)
    target_link_libraries(gles3 INTERFACE OpenGL::GLES3)
endif()

target_link_libraries(game-pokemon-mahjong PRIVATE gles3 SDL3::SDL3)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(GLOBAL PROPERTY PREDEFINED_TARGETS_FOLDER meta)
