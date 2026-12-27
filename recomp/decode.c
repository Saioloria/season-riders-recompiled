// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "decode.h"

#include <string.h>

#define LONGEST 15
#define BRANCHES "je jne jz jnz ja jae jb jbe jg jge jl jle js jns jo jno jp jnp jcxz jecxz loop loope loopne"
#define BEFORE_JUMP 32
#define USUAL_LIMIT 256
#define HIGHEST_LIMIT 0x10000u

static const instruction_t undecodable = {0};

static bool is_one_of(const char *text, const char *names)
{
    size_t length = strlen(text);
    for (const char *at = names; (at = strstr(at, text)) != NULL; at += length)
        if ((at == names || at[-1] == ' ') && (at[length] == ' ' || !at[length]))
            return true;
    return false;
}

static unsigned kind_of(const mnemonic_t *name)
{
    unsigned kind = 0;
    if (!strcmp(name->text, "call"))
        kind |= IS_CALL;
    if (!strcmp(name->text, "jmp"))
        kind |= IS_JUMP;
    if (!strcmp(name->text, "int3"))
        kind |= IS_BREAK;
    if (!strcmp(name->text, "hlt"))
        kind |= IS_HALT;
    if (is_one_of(name->last, "ret retn retf"))
        kind |= IS_RETURN;
    if (is_one_of(name->text, "ret retn retf"))
        kind |= IS_PLAIN_RETURN;
    if (is_one_of(name->last, "ret retn retf iret iretd"))
        kind |= ENDS_WALK;
    if (is_one_of(name->text, BRANCHES))
        kind |= IS_CONDITIONAL;
    if (is_one_of(name->last, BRANCHES) || is_one_of(name->last, "call jmp"))
        kind |= IS_BRANCH;
    if (is_one_of(name->text, "arpl bound into salc sldt str lsl lar ud2 daa das aaa aas"))
        kind |= IS_NEVER_COMPILED;
    return kind;
}

static const mnemonic_t *name_of(decoder_t *decoder, const char *text)
{
    unsigned hash = 0;
    for (const char *at = text; *at; at++)
        hash = hash * 31 + (unsigned char)*at;
    mnemonic_t **place = &decoder->names[hash % 256];
    for (mnemonic_t *name = *place; name; name = name->next)
        if (!strcmp(name->text, text))
            return name;
    mnemonic_t *name = task_take(decoder->task, 1, sizeof *name);
    memcpy(name->text, text, strlen(text) + 1);
    const char *space = strrchr(name->text, ' ');
    name->last = space ? space + 1 : name->text;
    name->number = decoder->name_count++;
    name->kind = kind_of(name);
    name->next = *place;
    *place = name;
    return name;
}

static void close_decoder(void *data)
{
    decoder_t *decoder = data;
    if (decoder->space)
        cs_free(decoder->space, 1);
    cs_close(&decoder->handle);
}

void decoder_open(decoder_t *decoder, view_t view)
{
    task_t *task = view.program->task;
    *decoder = (decoder_t){.view = view, .task = task};
    pool_start(&decoder->pool, task);
    if (cs_open(CS_ARCH_X86, CS_MODE_32, &decoder->handle) != CS_ERR_OK)
        task_stop(task, "cannot start the disassembler");
    task_at_end(task, close_decoder, decoder);
    cs_option(decoder->handle, CS_OPT_DETAIL, CS_OPT_ON);
    decoder->space = cs_malloc(decoder->handle);
    if (!decoder->space)
        task_stop(task, "out of memory");
    decoder->known = task_take(task, view.program->code.end - view.program->code.start, sizeof *decoder->known);
}

void decoder_give(decoder_t *decoder)
{
    task_give(decoder->task, decoder->known);
    pool_give(&decoder->pool);
}

static const instruction_t *copy_instruction(decoder_t *decoder, const uint8_t *bytes)
{
    const cs_insn *found = decoder->space;
    const cs_x86 *detail = &found->detail->x86;
    instruction_t *copy = pool_take(&decoder->pool, sizeof *copy);
    operand_t *operands = pool_take(&decoder->pool, detail->op_count * sizeof *operands);
    size_t length = strlen(found->op_str) + 1;
    char *text = pool_take(&decoder->pool, length);
    memcpy(text, found->op_str, length);
    for (int i = 0; i < detail->op_count; i++) {
        const cs_x86_op *from = &detail->operands[i];
        operands[i] = (operand_t){.type = (uint8_t)from->type, .size = from->size};
        if (from->type == X86_OP_REG)
            operands[i].base = (uint16_t)from->reg;
        else if (from->type == X86_OP_IMM)
            operands[i].value = from->imm;
        else if (from->type == X86_OP_MEM) {
            operands[i].base = (uint16_t)from->mem.base;
            operands[i].index = (uint16_t)from->mem.index;
            operands[i].segment = (uint16_t)from->mem.segment;
            operands[i].scale = (uint8_t)from->mem.scale;
            operands[i].value = from->mem.disp;
        }
    }
    *copy = (instruction_t){.address = (uint32_t)found->address, .size = (uint8_t)found->size, .count = detail->op_count,
        .name = name_of(decoder, found->mnemonic), .text = text, .operands = operands, .bytes = bytes};
    return copy;
}

const instruction_t *decode(decoder_t *decoder, uint32_t address, uint32_t end)
{
    const program_t *program = decoder->view.program;
    bool keep = in_code_range(program, address);
    const instruction_t *found = keep ? decoder->known[address - program->code.start] : NULL;
    if (address >= end)
        return NULL;
    if (!found) {
        size_t size;
        const uint8_t *bytes = view_read(&decoder->view, address, LONGEST, &size), *at = bytes;
        uint64_t place = address;
        found = size && cs_disasm_iter(decoder->handle, &at, &size, &place, decoder->space) ? copy_instruction(decoder, bytes) : &undecodable;
        if (keep)
            decoder->known[address - program->code.start] = found;
    }
    return found != &undecodable && found->size <= end - address ? found : NULL;
}

uint32_t instruction_end(const instruction_t *instruction)
{
    return instruction->address + instruction->size;
}

bool instruction_is(const instruction_t *instruction, const char *name)
{
    return !strcmp(instruction->name->text, name);
}

bool instruction_number(const instruction_t *instruction, uint32_t *number)
{
    if (!instruction->count || instruction->operands[0].type != X86_OP_IMM)
        return false;
    *number = (uint32_t)instruction->operands[0].value;
    return true;
}

static bool is_word(char letter)
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_';
}

bool instruction_table(const instruction_t *instruction, uint32_t *table)
{
    const char *at = strstr(instruction->text, "dword ptr ");
    if (!at)
        return false;
    at += 10;
    bool by_code = !strncmp(at, "cs:[", 4);
    if (!by_code && *at != '[')
        return false;
    at += by_code ? 4 : 1;
    const char *name = at;
    while (is_word(*at))
        at++;
    if (at == name || (!by_code && strncmp(at, "*4", 2)))
        return false;
    at += by_code ? 0 : 2;
    bool minus = at[0] == ' ' && at[1] == '-';
    if (at[0] != ' ' || (at[1] != '+' && !minus) || strncmp(at + 2, " 0x", 3))
        return false;
    uint32_t value = 0;
    const char *digits = "0123456789abcdef", *digit;
    for (name = at += 5; *at && (digit = strchr(digits, *at)) != NULL; at++)
        value = value << 4 | (uint32_t)(digit - digits);
    *table = minus ? 0u - value : value;
    return at > name && !strcmp(at, "]");
}

bool text_number(const char *text, int64_t *number)
{
    bool minus = *text == '-';
    text += *text == '-' || *text == '+';
    bool hexadecimal = text[0] == '0' && text[1] == 'x';
    const char *digits = "0123456789abcdef", *digit = NULL;
    int64_t value = 0;
    int count = 0;
    for (text += hexadecimal ? 2 : 0; *text && (digit = strchr(digits, *text)) != NULL && count < LONGEST; text++, count++) {
        if (!hexadecimal && digit - digits > 9)
            return false;
        value = value * (hexadecimal ? 16 : 10) + (digit - digits);
    }
    *number = minus ? -value : value;
    return count && !*text;
}

bool in_code_range(const program_t *program, uint32_t address)
{
    return address >= program->code.start && address < program->code.end;
}

static size_t bound_length(const uint8_t *bytes, size_t size)
{
    size_t compare = bytes[0] == 0x3D ? 5 : size > 1 && bytes[0] == 0x81 && bytes[1] >= 0xF8 ? 6 : 0;
    if (!compare || size <= compare)
        return 0;
    if (bytes[compare] == 0x77 && size >= compare + 2)
        return compare + 2;
    return size >= compare + 6 && bytes[compare] == 0x0F && bytes[compare + 1] == 0x87 ? compare + 6 : 0;
}

unsigned table_limit(const view_t *view, uint32_t jump)
{
    size_t size, after = 0;
    const uint8_t *before = view_read(view, jump - BEFORE_JUMP, BEFORE_JUMP, &size);
    uint32_t highest = 0;
    for (size_t at = 0; at < size;) {
        size_t length = bound_length(before + at, size - at);
        if (length) {
            highest = number_at(before + at + (before[at] == 0x3D ? 1 : 2));
            after = at + length;
        }
        at += length ? length : 1;
    }
    if (!after)
        return USUAL_LIMIT;
    for (size_t at = after; at < size; at++)
        if (before[at] == 0x8A || (at + 1 < size && before[at] == 0x0F && before[at + 1] == 0xB6))
            return USUAL_LIMIT;
    return highest < USUAL_LIMIT ? USUAL_LIMIT : highest >= HIGHEST_LIMIT ? HIGHEST_LIMIT : highest + 1;
}

void table_entries(const view_t *view, uint32_t table, is_code_t is_code, unsigned limit, addresses_t *entries)
{
    int missed = 0;
    uint32_t entry;
    entries->count = 0;
    for (unsigned i = 0; i < limit && view_number(view, table + i * 4, &entry); i++) {
        if (is_code(view->program, entry)) {
            addresses_add(entries, entry);
            missed = 0;
        } else if (++missed >= (entries->count ? 2 : 4))
            return;
    }
}
