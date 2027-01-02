#ifndef SR_HOOK_LIST_H
#define SR_HOOK_LIST_H

#define HOOK_LIST(X) \
    X(animate) X(action_value) X(action_pressed) X(action_released) X(horse_input) \
    X(walk_input) X(pointer_shown) X(draw_picture) X(draw_entry) X(find_object) X(run_script) \
    X(draw_text) X(measure_line) X(measure_text) X(quest_message) X(thing_state) X(take_item) X(quest_gone) X(step_world) \
    X(collide_two) X(collide_all) X(multiply) X(transform) X(distance) \
    X(insert_sorted) X(view_limits)

#endif
