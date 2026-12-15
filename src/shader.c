#include "shader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GLuint compileShader(GLenum type, const char *src, const char *label) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == GL_FALSE) {
        GLint len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        char *log = calloc(len > 0 ? len : 1, 1);
        if (log) {
            glGetShaderInfoLog(shader, len, NULL, log);
            fprintf(stderr, "%s Shader Compilation Failed:\n%s\n", label, log);
            free(log);
        }
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

Shader Shader_Create(const char *vertexShaderText,
                     const char *fragmentShaderText,
                     const AttribLocation *attribLocations, int attribCount) {
    const GLuint vertex_shader =
        compileShader(GL_VERTEX_SHADER, vertexShaderText, "Vertex");
    if (!vertex_shader)
        return (Shader){0};

    const GLuint fragment_shader =
        compileShader(GL_FRAGMENT_SHADER, fragmentShaderText, "Fragment");
    if (!fragment_shader) {
        glDeleteShader(vertex_shader);
        return (Shader){0};
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);

    for (int i = 0; i < attribCount; i++) {
        const AttribLocation *attribLocation = &attribLocations[i];
        glBindAttribLocation(program, attribLocation->location,
                             attribLocation->name);
    }
    glLinkProgram(program);

    // Predelete shader objects, so they automatically delete when the program
    // is deleted
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    GLint isLinked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &isLinked);
    if (isLinked == GL_FALSE) {
        GLint maxLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &maxLength);
        char *infoLog = calloc(maxLength > 0 ? maxLength : 1, 1);
        if (infoLog) {
            glGetProgramInfoLog(program, maxLength, NULL, infoLog);
            fprintf(stderr, "Shader Program Linking Failed:\n%s\n", infoLog);
            free(infoLog);
        }
        glDeleteProgram(program);
        return (Shader){0};
    }

    GLuint uniformLocationMVP = glGetUniformLocation(program, "MVP");

    return (Shader){.program = program, .locationMVP = uniformLocationMVP};
}
void Shader_Destroy(const Shader shader) { glDeleteProgram(shader.program); }
void Shader_SetMVP(const Shader shader, const mat4 mvp) {
    mat4 matMVP = {
        {mvp[0][0], mvp[0][1], mvp[0][2], mvp[0][3]},
        {mvp[1][0], mvp[1][1], mvp[1][2], mvp[1][3]},
        {mvp[2][0], mvp[2][1], mvp[2][2], mvp[2][3]},
        {mvp[3][0], mvp[3][1], mvp[3][2], mvp[3][3]},
    };
    glUniformMatrix4fv(shader.locationMVP, 1, GL_FALSE, (GLfloat *)matMVP);
}
void Shader_Apply(const Shader shader) { glUseProgram(shader.program); }
void Shader_GetUniformLocations(const Shader shader,
                                UniformLocation *uniformLocations,
                                int uniformCount) {
    for (int i = 0; i < uniformCount; i++) {
        uniformLocations[i].location =
            glGetUniformLocation(shader.program, uniformLocations[i].name);
    }
}