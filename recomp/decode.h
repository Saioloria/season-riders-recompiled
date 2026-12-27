#ifndef SR_RECOMP_DECODE_H
#define SR_RECOMP_DECODE_H

#include <capstone/capstone.h>

#include "program.h"

enum {
    IS_CALL = 1,
    IS_RETURN = 2,
    IS_PLAIN_RETURN = 4,
    IS_JUMP = 8,
    IS_CONDITIONAL = 16,
    IS_BREAK = 32,
    IS_HALT = 64,
    IS_NEVER_COMPILED = 128,
    ENDS_WALK = 256,
    IS_BRANCH = 512
};

typedef struct mnemonic {
    struct mnemonic *next;
    char text[CS_MNEMONIC_SIZE];
    const char *last;
    int number;
    unsigned kind;
} mnemonic_t;

typedef struct {
    uint8_t type, size, scale;
    uint16_t base, index, segment;
    int64_t value;
} operand_t;

typedef struct {
    uint32_t address;
    uint8_t size, count;
    const mnemonic_t *name;
    const char *text;
    const operand_t *operands;
    const uint8_t *bytes;
} instruction_t;

typedef struct {
    view_t view;
    task_t *task;
    csh handle;
    cs_insn *space;
    const instruction_t **known;
    pool_t pool;
    mnemonic_t *names[256];
    int name_count;
} decoder_t;

void decoder_open(decoder_t *decoder, view_t view);
void decoder_give(decoder_t *decoder);
const instruction_t *decode(decoder_t *decoder, uint32_t address, uint32_t end);

uint32_t instruction_end(const instruction_t *instruction);
bool instruction_is(const instruction_t *instruction, const char *name);
bool instruction_number(const instruction_t *instruction, uint32_t *number);
bool instruction_table(const instruction_t *instruction, uint32_t *table);
bool text_number(const char *text, int64_t *number);

typedef bool (*is_code_t)(const program_t *program, uint32_t address);
bool in_code_range(const program_t *program, uint32_t address);
unsigned table_limit(const view_t *view, uint32_t jump);
void table_entries(const view_t *view, uint32_t table, is_code_t is_code, unsigned limit, addresses_t *entries);

#endif
