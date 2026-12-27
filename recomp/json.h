#ifndef SR_RECOMP_JSON_H
#define SR_RECOMP_JSON_H

#include <stdint.h>

typedef struct json json_t;

json_t *json_read(const char *path);
void json_free(json_t *json);

const json_t *json_find(const json_t *object, const char *name);
const json_t *json_first(const json_t *list_or_object);
const json_t *json_next(const json_t *item);
const char *json_name(const json_t *item);
const char *json_text(const json_t *item, const char *otherwise);
uint32_t json_number(const json_t *item, uint32_t otherwise);

#endif
