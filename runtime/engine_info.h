#ifndef SR_ENGINE_INFO_H
#define SR_ENGINE_INFO_H

#include <stdint.h>

typedef struct {
    const char *engine;
    const char *form;
    const char *exe_name;
    uint8_t exe_sha256[32];
    uint32_t image_base;
    uint32_t entry_point;
    uint32_t fullscreen;
    uint32_t engine_object;
    uint32_t find_object;
    uint32_t copy_object;
    uint32_t run_script;
    uint32_t assign_text;
    uint32_t horse_obeys;
    uint32_t facing;
    uint32_t vector_angle;
    uint32_t camera_angle;
    uint32_t quest_text;
    uint32_t quest_windows;
    uint32_t fill_text;
    uint32_t resources;
    uint32_t load_font;
    uint32_t load_texts;
    uint32_t pointer;
    uint32_t pointer_base;
    uint32_t pointer_area;
    uint32_t modal_window;
    uint32_t hovered;
    uint32_t carried;
    uint32_t screen_size;
    uint32_t renderer;
    uint32_t buffer_vertices;
    uint32_t skin_source;
    uint32_t skin_vertices;
    uint32_t loaded_message;
    uint32_t texture_image;
    uint32_t camera_follows;
    uint32_t missing_messages;
} engine_info_t;

extern const engine_info_t engine_info;

#define BASIC_MESSAGE(number) ((number) - engine_info.missing_messages)

#endif
