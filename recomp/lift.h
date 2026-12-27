// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#ifndef SR_RECOMP_LIFT_H
#define SR_RECOMP_LIFT_H

#include "decode.h"

#define FLAGS "_flag_a, _flag_b"
#define CARRY "recomp_carry(_flag_k, _flag_a, _flag_b, _cf)"
#define EFLAGS "recomp_eflags(_flag_k, _flag_a, _flag_b, _cf, _df)"

typedef struct lifter lifter_t;
typedef void (*rule_function_t)(lifter_t *lifter, const instruction_t *at);

typedef struct {
    const char *name;
    rule_function_t lift;
} rule_t;

struct lifter {
    task_t *task;
    const program_t *program;
    pool_t pool;
    text_t text;
    const char *comment, *leave;
    const char *flags;
    int written, width, own_width;
    bool pushed;
    int far_jumps;
    addresses_t jumps;
    const bool *lifted;
    rule_function_t *rules;
    int rule_count;
};

extern const rule_t integer_rules[], string_rules[], x87_rules[];

void lifter_open(lifter_t *lifter, const program_t *program, const bool *lifted);
void lift(lifter_t *lifter, const instruction_t *at, bool joined);
bool lift_vector(lifter_t *lifter, const instruction_t *at);

void line(lifter_t *lifter, const char *format, ...);
#define say(lifter, ...) pool_text(&(lifter)->pool, __VA_ARGS__)
_Noreturn void refuse(lifter_t *lifter, const instruction_t *at);

const char *address_of(lifter_t *lifter, const operand_t *operand);
const char *offset_of(lifter_t *lifter, const operand_t *operand);
const char *value_of(lifter_t *lifter, const operand_t *operand);
const char *assign(lifter_t *lifter, const operand_t *operand, const char *value);
const char *register_name(lifter_t *lifter, unsigned reg);
int bits_of(const operand_t *operand);
bool is_register(const operand_t *operand);
bool is_memory(const operand_t *operand);
bool is_number(const operand_t *operand);
bool same_register(const instruction_t *at);

void capture(lifter_t *lifter, const char *a, const char *b, int width);
void set_flags(lifter_t *lifter, const char *setter);
const char *condition(lifter_t *lifter, const instruction_t *at, const char *suffix);
const char *go(lifter_t *lifter, uint32_t target);
void jump_far(lifter_t *lifter, const char *target);

#endif
