#ifndef LEVEL_SHADER_H
#define LEVEL_SHADER_H

// clang-format off: keep shader indentation intact
#define GLSL(...) "#version 300 es\n" #__VA_ARGS__
static const char *level_shader_vert_src = GLSL(
uniform mat4 MVP;
in vec3 inPos;
in vec2 inTexCoord;
out vec2 uv;
void main() {
    gl_Position = MVP * vec4(inPos, 1.0);
    uv = inTexCoord;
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