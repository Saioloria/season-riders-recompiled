#include "draw_list.h"

#include <stdio.h>
#include <string.h>

#include "log.h"
#include "render9_inner.h"

static char path_wanted[MAX_PATH];
static SDL_AtomicInt asked;
static SDL_IOStream *file;
static int number;

uint32_t draw_list_sum(picture_t *picture)
{
    const level_t *level = &picture->levels[0];
    if (!picture->sum && level->data && !picture->target && !picture->depth)
        picture->sum = ~SDL_crc32(0, level->data, (size_t)level->pitch * level->rows);
    return picture->sum;
}

void draw_list_ask(const char *path)
{
    snprintf(path_wanted, sizeof path_wanted, "%s", path);
    SDL_SetAtomicInt(&asked, 1);
}

void draw_list_frame(void)
{
    if (file) {
        SDL_CloseIO(file);
        file = NULL;
        log_line("draws: %d written", number);
    }
    file = SDL_SetAtomicInt(&asked, 0) ? SDL_IOFromFile(path_wanted, "w") : NULL;
    if (!file)
        return;
    number = 0;
    SDL_IOprintf(file, "number,back,flat,ground,lit,fog,blend,from,to,test,limit,depth,write,cull,format,strip,count,indexed,streamed,dynamic,op,first,second,op1,sums,x,y,z,sun_x,sun_y,sun_z,sun_r,sun_g,sun_b,"
                  "ambient_r,ambient_g,ambient_b,diffuse_r,diffuse_g,diffuse_b,fog_from,fog_to,fog_color,near,far\n");
}

static float as_float(DWORD value)
{
    float result;
    memcpy(&result, &value, sizeof result);
    return result;
}

void draw_list_add(const device_t *device, D3DPRIMITIVETYPE type, UINT count, bool indexed, bool streamed)
{
    const state_t *state = &device->state;
    const DWORD *s = state->states;
    const D3DMATRIX *p = &state->projection;
    char sums[STAGES * 9 + 1] = "";
    if (!file)
        return;
    for (int i = 0; i < STAGES; i++)
        if (state->textures[i])
            snprintf(sums + strlen(sums), sizeof sums - strlen(sums), "%s%08X", *sums ? " " : "", (unsigned)draw_list_sum(state->textures[i]->picture));
    bool flat = (state->format & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW, deep = p->m[2][3] != 0.0f;
    SDL_IOprintf(file, "%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%X,%d,%u,%d,%d,%d,%u,%u,%u,%u,%s,%.2f,%.2f,%.2f,", number++, device->target == device->back, flat ? 2 : !deep, state->shader ? state->shader->kind : 0,
            (unsigned)s[D3DRS_LIGHTING], (unsigned)s[D3DRS_FOGENABLE], (unsigned)s[D3DRS_ALPHABLENDENABLE], (unsigned)s[D3DRS_SRCBLEND], (unsigned)s[D3DRS_DESTBLEND], (unsigned)s[D3DRS_ALPHATESTENABLE], (unsigned)s[D3DRS_ALPHAREF], (unsigned)s[D3DRS_ZENABLE], (unsigned)s[D3DRS_ZWRITEENABLE],
            (unsigned)s[D3DRS_CULLMODE], (unsigned)state->format, type == D3DPT_TRIANGLESTRIP, count, indexed, streamed, state->vertices && state->vertices->usage & D3DUSAGE_DYNAMIC, (unsigned)state->stages[0][D3DTSS_COLOROP],
            (unsigned)state->stages[0][D3DTSS_COLORARG1], (unsigned)state->stages[0][D3DTSS_COLORARG2], (unsigned)state->stages[1][D3DTSS_COLOROP], sums, state->world.m[3][0], state->world.m[3][1], state->world.m[3][2]);
    SDL_IOprintf(file, "%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.1f,%.1f,%08X,%.3f,%.1f\n", state->light.Direction.x, state->light.Direction.y, state->light.Direction.z, state->light.Diffuse.r,
            state->light.Diffuse.g, state->light.Diffuse.b, state->material.Emissive.r + state->material.Ambient.r * state->light.Ambient.r, state->material.Emissive.g + state->material.Ambient.g * state->light.Ambient.g,
            state->material.Emissive.b + state->material.Ambient.b * state->light.Ambient.b, state->material.Diffuse.r, state->material.Diffuse.g, state->material.Diffuse.b, as_float(s[D3DRS_FOGSTART]),
            as_float(s[D3DRS_FOGEND]), (unsigned)s[D3DRS_FOGCOLOR], deep ? -p->m[3][2] / p->m[2][2] : 0.0f, deep ? p->m[3][2] / (1.0f - p->m[2][2]) : 0.0f);
}
