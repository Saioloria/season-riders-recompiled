#include "gl.h"

#include <string.h>

#include "log.h"
#include "shader_files.h"

#define HEADER "#version 330 core\n"
#define OLD_HEADER "#version 130\n#define layout(place)\n"

gl_functions_t gl;
GLuint gl_window;
bool gl_old;

static GLuint current, corners;

bool gl_load(void)
{
#define X(type, name)                                                                                                  \
    gl.name = (type)SDL_GL_GetProcAddress("gl" #name);                                                                 \
    if (!gl.name) {                                                                                                    \
        log_line("OpenGL has no gl" #name);                                                                            \
        return false;                                                                                                  \
    }
    GL_FUNCTIONS(X)
#undef X
    log_line("OpenGL %s, %s", (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER));
    gl.GenVertexArrays(1, &corners);
    return true;
}

static const char *find_shader(const char *name)
{
    for (const shader_file_t *file = shader_files; file->name; file++)
        if (!strcmp(file->name, name))
            return file->text;
    log_line("no shader %s", name);
    return "";
}

static GLuint compile(GLenum kind, const char *name)
{
    const char *parts[] = {gl_old ? OLD_HEADER : HEADER, find_shader(name)};
    GLuint shader = gl.CreateShader(kind);
    GLint ok;
    char message[1024];
    gl.ShaderSource(shader, SDL_arraysize(parts), parts, NULL);
    gl.CompileShader(shader);
    gl.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        gl.GetShaderInfoLog(shader, sizeof message, NULL, message);
        log_line("shader %s: %s", name, message);
    }
    return shader;
}

GLuint gl_program(const char *vertex, const char *fragment)
{
    static const char *const inputs[] = {"place", "from", "tint", "kind"};
    GLuint program = gl.CreateProgram(), shaders[] = {compile(GL_VERTEX_SHADER, vertex), compile(GL_FRAGMENT_SHADER, fragment)};
    GLint ok;
    char message[1024];
    for (size_t i = 0; i < SDL_arraysize(shaders); i++) {
        gl.AttachShader(program, shaders[i]);
        gl.DeleteShader(shaders[i]);
    }
    for (GLuint i = 0; i < SDL_arraysize(inputs); i++)
        gl.BindAttribLocation(program, i, inputs[i]);
    gl.LinkProgram(program);
    gl.GetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        gl.GetProgramInfoLog(program, sizeof message, NULL, message);
        log_line("program %s: %s", fragment, message);
        return 0;
    }
    return program;
}

void gl_use(GLuint program)
{
    current = program;
    gl.UseProgram(program);
}

void gl_numbers(const char *name, int size, int count, const float *values)
{
    GLint place = gl.GetUniformLocation(current, name);
    if (size == 1)
        gl.Uniform1fv(place, count, values);
    else if (size == 2)
        gl.Uniform2fv(place, count, values);
    else if (size == 3)
        gl.Uniform3fv(place, count, values);
    else
        gl.Uniform4fv(place, count, values);
}

void gl_number(const char *name, float value)
{
    gl_numbers(name, 1, 1, &value);
}

void gl_bind(const char *name, int unit, const texture_t *texture)
{
    gl.ActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture->id);
    gl.Uniform1i(gl.GetUniformLocation(current, name), unit);
}

static void filter(GLint small)
{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, small);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void gl_upload(texture_t *texture, SDL_Surface *surface, bool see_through)
{
    if (see_through)
        SDL_PremultiplySurfaceAlpha(surface, false);
    if (!texture->id)
        glGenTextures(1, &texture->id);
    texture->width = surface->w;
    texture->height = surface->h;
    glBindTexture(GL_TEXTURE_2D, texture->id);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, surface->w, surface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl.GenerateMipmap(GL_TEXTURE_2D);
    filter(GL_LINEAR_MIPMAP_LINEAR);
}

void gl_forget(texture_t *texture)
{
    if (texture->id)
        glDeleteTextures(1, &texture->id);
    *texture = (texture_t){0};
}

bool gl_target(target_t *target, int width, int height)
{
    if (target->color.id && target->color.width == width && target->color.height == height)
        return true;
    if (!target->color.id) {
        glGenTextures(1, &target->color.id);
        gl.GenFramebuffers(1, &target->buffer);
    }
    target->color.width = width;
    target->color.height = height;
    glBindTexture(GL_TEXTURE_2D, target->color.id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    filter(GL_LINEAR);
    gl.BindFramebuffer(GL_FRAMEBUFFER, target->buffer);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target->color.id, 0);
    if (gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
        return true;
    log_line("OpenGL cannot draw into a picture of %d x %d", width, height);
    return false;
}

void gl_square(void)
{
    gl.BindVertexArray(corners);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
