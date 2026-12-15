#ifndef LEVEL_SHADER_H
#define LEVEL_SHADER_H

// clang-format off: keep shader indentation intact
#define GLSL(...) "#version 300 es\n" #__VA_ARGS__
// static const char *level_shader_vert_src = GLSL(
// uniform mat4 MVP;
// in vec3 inPos;
// in vec2 inTexCoord;
// out vec2 uv;
// void main() {
//     gl_Position = MVP * vec4(inPos, 1.0);
//     uv = inTexCoord;
// });
static const char *level_shader_vert_src = GLSL(
uniform mat4 MVP;
uniform vec2 uPitch;      // 40, 50
uniform vec2 uQuadSize;   // pass 0: 46,56   pass 1: 40,50
uniform ivec2 uGrid;      // pass 0: 6,2     pass 1: 9,4
uniform int uPass;        // 0 = frame, 1 = icon
uniform int uColor;       // level color
in uvec4 inTile;          // x, y, icon, flags
out vec2 uv;
void main() {
    vec2 c = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    ivec2 a;
    if (uPass == 0) {
        a = ivec2(uColor, int(inTile.w));       // background: color column, state row
    } else {
        int i = int(inTile.z) - 1;              // icon: index into the 9x4 atlas
        a = ivec2(i % uGrid.x, i / uGrid.x);
    }
    uv = (vec2(a) + c) / vec2(uGrid);
    vec2 pos = vec2(inTile.xy) * uPitch + c * uQuadSize;
    gl_Position = MVP * vec4(pos, 0.0, 1.0);
});
static const char *level_shader_frag_src = GLSL(
precision mediump float;
uniform sampler2D uTexture;
in vec2 uv;
out vec4 fragColor;
void main()
{
    fragColor = texture(uTexture, uv);
});
#undef GLSL
// clang-format on

#endif