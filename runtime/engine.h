#ifndef SR_ENGINE_H
#define SR_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum { REQUEST_CLICK, REQUEST_MOUNT, REQUEST_TREE, REQUEST_SCRIPT, REQUEST_OPEN_PLACE, REQUEST_QUESTS } request_t;

uint32_t engine_find(const char *path);
uint32_t engine_font(const char *name);
uint32_t engine_message(uint32_t object, uint32_t message, uint32_t first, uint32_t second);
void engine_ask(uint32_t object, uint32_t message, void *data, size_t size, uint32_t second);
bool engine_event(const char *path, uint32_t event);
void engine_click(uint32_t object);
uint32_t engine_row_count(uint32_t list);
bool engine_choose_row(uint32_t list, uint32_t row);
uint32_t engine_copy(uint32_t object, uint32_t parent);
void engine_run_script(uint32_t object, const char *script);
void engine_get_off(void);
void engine_set_click(uint32_t object, const char *script);
void engine_set_name(uint32_t object, const char *name);
void engine_set_active(uint32_t object, bool active);
extern bool engine_text_is_utf8;
void engine_fill_text(char *text, size_t size);
void engine_load_texts(const char *path);
void engine_translate_views(void);
void engine_set_text(uint32_t object, const char *text);
bool engine_in_competition(void);
bool engine_icon(uint32_t object, float *size);
bool engine_accepts(uint32_t object, uint32_t carried);
bool engine_answers(uint32_t object);
bool engine_has_words(uint32_t person);
bool engine_in_reach(uint32_t object);
bool engine_set_in_reach(uint32_t object, bool in_reach);
void engine_queue(request_t request, const char *path);
void engine_run_queue(void);

#endif
