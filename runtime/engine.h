#ifndef SR_ENGINE_H
#define SR_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { REQUEST_CLICK, REQUEST_MOUNT, REQUEST_TREE } request_t;

uint32_t engine_find(const char *path);
uint32_t engine_message(uint32_t object, uint32_t message, uint32_t first, uint32_t second);
bool engine_event(const char *path, uint32_t event);
void engine_click(uint32_t object);
bool engine_choose_row(uint32_t list, uint32_t row);
void engine_queue(request_t request, const char *path);
void engine_run_queue(void);

#endif
