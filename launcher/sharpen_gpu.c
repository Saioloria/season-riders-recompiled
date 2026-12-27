#include "sharpen_gpu.h"

#include <string.h>

#include "gl.h"
#include "log.h"
#include "sharpen.h"

#define CORE 256
#define MARGIN SHARPEN_LAYERS
#define WHOLE (CORE + 2 * MARGIN)
#define MAPS 16
#define TARGETS 4
#define SPOTS 9
#define PASSES (MAPS / TARGETS)

typedef struct {
    float weights[SPOTS * MAPS][TARGETS][4][4];
    float bias[TARGETS][4], slope[TARGETS][4];
} block_t;

static GLuint layer_program, last_program, maps[2], frames[2][PASSES], blocks[SHARPEN_LAYERS][PASSES], input, output, output_frame;

static GLuint make_texture(GLenum kind, GLint format, int width, int height, int depth, GLenum type)
{
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(kind, texture);
    if (depth)
        gl.TexImage3D(kind, 0, format, width, height, depth, 0, GL_RGBA, type, NULL);
    else
        glTexImage2D(kind, 0, format, width, height, 0, GL_RGBA, type, NULL);
    glTexParameteri(kind, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(kind, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return texture;
}

static void fill_block(block_t *block, const sharpen_layer_t *layer, int pass)
{
    memset(block, 0, sizeof *block);
    for (int target = 0; target < TARGETS; target++) {
        for (int part = 0; part < 4; part++) {
            int out = (pass * TARGETS + target) * 4 + part;
            if (out >= layer->outputs)
                continue;
            block->bias[target][part] = layer->bias[out];
            block->slope[target][part] = layer->slope[out];
            for (int spot = 0; spot < SPOTS; spot++)
                for (int in = 0; in < layer->inputs; in++)
                    block->weights[spot * MAPS + in / 4][target][in % 4][part] = sharpen_weight(layer, out, spot, in);
        }
    }
}

bool sharpen_gpu_start(void)
{
    static const GLenum targets[TARGETS] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
    GLint largest = 0;
    glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &largest);
    layer_program = gl_program("screen.vert", "layer.frag");
    last_program = gl_program("screen.vert", "last.frag");
    block_t *block = SDL_malloc(sizeof *block);
    if (largest < (GLint)sizeof *block || !layer_program || !last_program || !block) {
        log_line("this graphics card cannot sharpen, blocks of %d bytes", largest);
        SDL_free(block);
        return false;
    }
    gl.UniformBlockBinding(layer_program, gl.GetUniformBlockIndex(layer_program, "Layer"), 0);
    for (int i = 0; i < 2; i++) {
        maps[i] = make_texture(GL_TEXTURE_2D_ARRAY, GL_RGBA16F, WHOLE, WHOLE, MAPS, GL_FLOAT);
        gl.GenFramebuffers(PASSES, frames[i]);
        for (int pass = 0; pass < PASSES; pass++) {
            gl.BindFramebuffer(GL_FRAMEBUFFER, frames[i][pass]);
            for (int target = 0; target < TARGETS; target++)
                gl.FramebufferTextureLayer(GL_FRAMEBUFFER, targets[target], maps[i], 0, pass * TARGETS + target);
            gl.DrawBuffers(TARGETS, targets);
        }
    }
    bool ok = gl.CheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    input = make_texture(GL_TEXTURE_2D_ARRAY, GL_RGBA8, WHOLE, WHOLE, 1, GL_UNSIGNED_BYTE);
    output = make_texture(GL_TEXTURE_2D, GL_RGBA8, CORE * SHARPEN_TIMES, CORE * SHARPEN_TIMES, 0, GL_UNSIGNED_BYTE);
    gl.GenFramebuffers(1, &output_frame);
    gl.BindFramebuffer(GL_FRAMEBUFFER, output_frame);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, output, 0);
    for (int i = 0; i < SHARPEN_LAYERS; i++) {
        gl.GenBuffers(PASSES, blocks[i]);
        for (int pass = 0; pass < PASSES; pass++) {
            fill_block(block, sharpen_layer(i), pass);
            gl.BindBuffer(GL_UNIFORM_BUFFER, blocks[i][pass]);
            gl.BufferData(GL_UNIFORM_BUFFER, sizeof *block, block, GL_STATIC_DRAW);
        }
    }
    SDL_free(block);
    return ok && glGetError() == GL_NO_ERROR;
}

static void bind_array(GLuint program, const char *name, int unit, GLuint texture)
{
    gl.ActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
    gl.Uniform1i(gl.GetUniformLocation(program, name), unit);
}

static void run_layers(void)
{
    gl_use(layer_program);
    glDisable(GL_BLEND);
    glViewport(0, 0, WHOLE, WHOLE);
    for (int i = 0; i < SHARPEN_LAYERS; i++) {
        const sharpen_layer_t *layer = sharpen_layer(i);
        bind_array(layer_program, "source", 0, i ? maps[(i + 1) % 2] : input);
        gl.Uniform1i(gl.GetUniformLocation(layer_program, "inputs"), (layer->inputs + 3) / 4);
        for (int pass = 0; pass * TARGETS * 4 < layer->outputs; pass++) {
            gl.BindFramebuffer(GL_FRAMEBUFFER, frames[i % 2][pass]);
            gl.BindBufferBase(GL_UNIFORM_BUFFER, 0, blocks[i][pass]);
            gl_square();
        }
    }
}

static void sharpen_tile(const Uint8 *pixels, int width, int height, int left, int top, int times, Uint8 *sharp)
{
    static Uint8 tile[WHOLE * WHOLE * 4], done[CORE * SHARPEN_TIMES * CORE * SHARPEN_TIMES * 4];
    int wide = SDL_min(CORE, width - left), high = SDL_min(CORE, height - top);
    for (int y = 0; y < WHOLE; y++)
        for (int x = 0; x < WHOLE; x++) {
            int from_x = ((left + x - MARGIN) % width + width) % width, from_y = ((top + y - MARGIN) % height + height) % height;
            memcpy(tile + (y * WHOLE + x) * 4, pixels + ((size_t)from_y * width + from_x) * 4, 4);
        }
    gl.ActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, input);
    gl.TexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, WHOLE, WHOLE, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, tile);
    run_layers();
    gl_use(last_program);
    bind_array(last_program, "source", 0, maps[(SHARPEN_LAYERS + 1) % 2]);
    bind_array(last_program, "first", 1, input);
    gl.Uniform1i(gl.GetUniformLocation(last_program, "margin"), MARGIN);
    gl.Uniform1i(gl.GetUniformLocation(last_program, "times"), times);
    gl.BindFramebuffer(GL_FRAMEBUFFER, output_frame);
    glViewport(0, 0, wide * times, high * times);
    gl_square();
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, wide * times, high * times, GL_RGBA, GL_UNSIGNED_BYTE, done);
    for (int y = 0; y < high * times; y++)
        memcpy(sharp + (((size_t)top * times + y) * width * times + (size_t)left * times) * 4, done + (size_t)y * wide * times * 4, (size_t)wide * times * 4);
}

bool sharpen_gpu(const Uint8 *pixels, int width, int height, int times, Uint8 *sharp)
{
    for (int top = 0; top < height; top += CORE)
        for (int left = 0; left < width; left += CORE)
            sharpen_tile(pixels, width, height, left, top, times, sharp);
    return glGetError() == GL_NO_ERROR;
}
