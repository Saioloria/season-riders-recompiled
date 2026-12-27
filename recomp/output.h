#ifndef SR_RECOMP_OUTPUT_H
#define SR_RECOMP_OUTPUT_H

#include "base.h"
#include "json.h"

typedef struct {
    uint32_t address;
    char *text;
    size_t size;
} translated_t;

typedef struct {
    task_t *task;
    const char *folder;
    const json_t *config;
    const char *engine, *form;
    const translated_t *list;
    size_t count;
} output_t;

void check_config(task_t *task, const json_t *config, const char *form, const char *digest);
const char *hooked_name(const json_t *config, uint32_t address);
void write_output(const output_t *output);

#endif
