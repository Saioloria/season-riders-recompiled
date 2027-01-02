#ifndef SR_HOOKS_H
#define SR_HOOKS_H

#include "recomp_types.h"

extern const recomp_func_t lifted_animate;
extern const recomp_func_t lifted_action_value;
extern const recomp_func_t lifted_action_pressed;
extern const recomp_func_t lifted_action_released;
extern const recomp_func_t lifted_horse_input;
extern const recomp_func_t lifted_walk_input;
extern const recomp_func_t lifted_pointer_shown;
extern const recomp_func_t lifted_draw_picture;
extern const recomp_func_t lifted_draw_entry;
extern const recomp_func_t lifted_find_object;
extern const recomp_func_t lifted_run_script;
extern const recomp_func_t lifted_draw_text;
extern const recomp_func_t lifted_measure_line;
extern const recomp_func_t lifted_measure_text;
extern const recomp_func_t lifted_quest_message;
extern const recomp_func_t lifted_thing_state;
extern const recomp_func_t lifted_take_item;
extern const recomp_func_t lifted_quest_gone;
extern const recomp_func_t lifted_step_world;
extern const recomp_func_t lifted_collide_two;
extern const recomp_func_t lifted_collide_all;
extern const recomp_func_t lifted_multiply;
extern const recomp_func_t lifted_transform;
extern const recomp_func_t lifted_distance;
extern const recomp_func_t lifted_insert_sorted;
extern const recomp_func_t lifted_view_limits;
extern const uint32_t address_step_world;
extern const uint32_t address_collide_two;
extern const uint32_t address_collide_all;

void hook_animate(void);
void hook_action_value(void);
void hook_action_pressed(void);
void hook_action_released(void);
void hook_horse_input(void);
void hook_walk_input(void);
void hook_pointer_shown(void);
void hook_draw_picture(void);
void hook_draw_entry(void);
void hook_find_object(void);
void hook_run_script(void);
void hook_draw_text(void);
void hook_measure_line(void);
void hook_measure_text(void);
void hook_quest_message(void);
void hook_thing_state(void);
void hook_take_item(void);
void hook_quest_gone(void);
void hook_step_world(void);
void hook_collide_two(void);
void hook_collide_all(void);
void hook_multiply(void);
void hook_transform(void);
void hook_distance(void);
void hook_insert_sorted(void);
void hook_view_limits(void);
void hook_math_report(void);
void hook_physics_report(void);
void hooks_report(void);

#endif
