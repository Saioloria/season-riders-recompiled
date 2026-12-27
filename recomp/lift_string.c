// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "lift.h"

#include <string.h>

static uint8_t opcode_of(const instruction_t *at)
{
    static const uint8_t prefixes[] = {0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67, 0xF0, 0xF2, 0xF3};
    for (int i = 0; i < at->size; i++)
        if (!memchr(prefixes, at->bytes[i], sizeof prefixes))
            return at->bytes[i];
    return 0;
}

static bool repeats(const instruction_t *at)
{
    for (int i = 0; i < at->size && i < 4; i++)
        if (at->bytes[i] == 0xF2 || at->bytes[i] == 0xF3)
            return true;
    return at->name->last != at->name->text;
}

static int size_of(const instruction_t *at)
{
    char letter = at->name->last[4];
    return letter == 'b' ? 1 : letter == 'w' ? 2 : 4;
}

static void need_opcode(lifter_t *lifter, const instruction_t *at, uint8_t opcode)
{
    if ((opcode_of(at) & 0xFE) != opcode)
        refuse(lifter, at);
}

static const char *step_of(int size)
{
    return size == 1 ? "_df" : size == 2 ? "_df * 2" : "_df * 4";
}

static void lift_move(lifter_t *lifter, const instruction_t *at)
{
    int size = size_of(at);
    need_opcode(lifter, at, 0xA4);
    if (repeats(at))
        line(lifter, "{ uint32_t _b = ecx * %du; %s recomp_rep_movs(edi, esi, ecx, %du, _df); if (_df > 0) { esi += _b; edi += _b; } "
            "else { esi -= _b; edi -= _b; } ecx = 0; }", size, lifter->comment, size);
    else
        line(lifter, "MEM%d(edi) = MEM%d(esi); esi += %s; edi += %s; %s", size * 8, size * 8, step_of(size), step_of(size), lifter->comment);
}

static const char *fill(lifter_t *lifter, int size, const char *place)
{
    static const char *const calls[] = {
        NULL, "memset((void*)ADDR(%s), LO8(eax), _n)", "MEMSET16((void*)ADDR(%s), (uint16_t)LO16(eax), _n)", NULL, "MEMSET32((void*)ADDR(%s), eax, _n)",
    };
    return say(lifter, calls[size], place);
}

static void lift_store(lifter_t *lifter, const instruction_t *at)
{
    int size = size_of(at);
    need_opcode(lifter, at, 0xAA);
    if (repeats(at))
        line(lifter, "{ uint32_t _n = ecx, _b = _n * %du; %s if (_df > 0) { %s; edi += _b; } else { %s; edi -= _b; } ecx = 0; }", size, lifter->comment,
            fill(lifter, size, "edi"), fill(lifter, size, say(lifter, "edi - _b + %du", size)));
    else
        line(lifter, "MEM%d(edi) = %s; edi += %s; %s", size * 8, size == 1 ? "LO8(eax)" : size == 2 ? "(uint16_t)LO16(eax)" : "eax", step_of(size), lifter->comment);
}

static void lift_load(lifter_t *lifter, const instruction_t *at)
{
    int size = size_of(at);
    need_opcode(lifter, at, 0xAC);
    if (size == 4)
        line(lifter, "eax = MEM32(esi); esi += _df * 4; %s", lifter->comment);
    else
        line(lifter, "SET_LO%d(eax, MEM%d(esi)); esi += %s; %s", size * 8, size * 8, step_of(size), lifter->comment);
}

static void lift_search(lifter_t *lifter, const instruction_t *at)
{
    int size = size_of(at);
    bool compares = at->name->last[0] == 'c', prefixed = at->name->last != at->name->text;
    need_opcode(lifter, at, compares ? 0xA6 : 0xAE);
    const char *step = size == 1 ? "_df" : say(lifter, "(_df * %d)", size), *load;
    if (compares)
        load = say(lifter, "_a = MEM%d(esi); _b = MEM%d(edi); esi += %s; edi += %s;", size * 8, size * 8, step, step);
    else
        load = say(lifter, "_a = %s; _b = MEM%d(edi); edi += %s;", size == 1 ? "LO8(eax)" : size == 2 ? "LO16(eax)" : "eax", size * 8, step);
    lifter->written++;
    if (!prefixed) {
        line(lifter, "{ uint32_t _a, _b; %s _flag_a = _a; _flag_b = _b; _cf = (uint32_t)CMP_B(_a, _b); } %s", load, lifter->comment);
        set_flags(lifter, "cmp");
        return;
    }
    bool until_equal = !strncmp(at->name->text, "repn", 4);
    line(lifter, "if (ecx) { uint32_t _a = 0, _b = 0; while (ecx) { %s ecx--; if (%s) break; } _flag_a = _a; _flag_b = _b; "
        "_cf = (uint32_t)CMP_B(_a, _b); _flag_k = FK_CMP; } %s", load, until_equal ? "_a == _b" : "_a != _b", lifter->comment);
    set_flags(lifter, NULL);
}

const rule_t string_rules[] = {
    {"movsb", lift_move}, {"movsw", lift_move}, {"movsd", lift_move}, {"stosb", lift_store}, {"stosw", lift_store}, {"stosd", lift_store},
    {"lodsb", lift_load}, {"lodsw", lift_load}, {"lodsd", lift_load}, {"cmpsb", lift_search}, {"cmpsw", lift_search}, {"cmpsd", lift_search},
    {"scasb", lift_search}, {"scasw", lift_search}, {"scasd", lift_search}, {0},
};
