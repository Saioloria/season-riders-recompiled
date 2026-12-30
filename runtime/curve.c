#include "curve.h"

#include "effect_shaders.h"
#include "effects.h"
#include "log.h"

static float steps[256][4];
static bool bent;

void curve_steps(const D3DGAMMARAMP *ramp, float into[256][4])
{
    for (int i = 0; i < 256; i++) {
        into[i][0] = (float)ramp->red[i] / 65535.0f;
        into[i][1] = (float)ramp->green[i] / 65535.0f;
        into[i][2] = (float)ramp->blue[i] / 65535.0f;
        into[i][3] = 1.0f;
    }
}

void curve_set(const D3DGAMMARAMP *ramp)
{
    curve_steps(ramp, steps);
    bent = false;
    for (int i = 0; i < 256; i++)
        for (int k = 0; k < 3; k++)
            bent |= SDL_fabsf(steps[i][k] - (float)i / 255.0f) > 0.002f;
    log_line("gamma: %s, 64 becomes %.0f and 192 becomes %.0f", bent ? "a curve of the game" : "straight", steps[64][0] * 255.0f, steps[192][0] * 255.0f);
}

static SDL_GPUGraphicsPipeline *pipeline_for(SDL_GPUDevice *device, SDL_GPUTextureFormat format)
{
    static SDL_GPUGraphicsPipeline *made;
    static SDL_GPUTextureFormat made_for;
    if (made_for == format)
        return made;
    SDL_GPUShader *whole = SHADER(device, whole_vert, true, 0, 0), *bend = SHADER(device, curve_frag, false, 1, 1);
    made_for = format;
    made = whole && bend ? SDL_CreateGPUGraphicsPipeline(device, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = whole, .fragment_shader = bend, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
                               .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = format}, .num_color_targets = 1}}) : NULL;
    if (!made)
        log_line("gamma: the curve cannot be drawn: %s", SDL_GetError());
    return made;
}

bool curve_draw(SDL_GPUDevice *device, SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, SDL_GPUTexture *screen, SDL_GPUTextureFormat format, const RECT *place)
{
    static SDL_GPUSampler *soft;
    SDL_GPUGraphicsPipeline *pipeline = bent ? pipeline_for(device, format) : NULL;
    if (!pipeline)
        return false;
    if (!soft)
        soft = SDL_CreateGPUSampler(device, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                     .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    SDL_PushGPUFragmentUniformData(commands, 0, steps, sizeof steps);
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = screen, .clear_color = {0, 0, 0, 1}, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL);
    SDL_SetGPUViewport(pass, &(SDL_GPUViewport){(float)place->left, (float)place->top, (float)(place->right - place->left), (float)(place->bottom - place->top), 0.0f, 1.0f});
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){picture, soft}, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    return true;
}
