// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "lift.h"

#include <string.h>

typedef struct {
    const char *name, *text;
} formula_t;

typedef struct {
    const char *name, *kind;
    int bits;
} lanes_t;

static const formula_t bitwise[] = {{"and", "%s & %s"}, {"andn", "~%s & %s"}, {"or", "%s | %s"}, {"xor", "%s ^ %s"}, {0}};
static const char *const predicates[] = {"eq", "lt", "le", "unord", "neq", "nlt", "nle", "ord"};
static const lanes_t additions[] = {{"b", "u8", 8}, {"w", "u16", 16}, {"d", "u32", 32}, {"q", "u64", 64}, {0}};
static const lanes_t shifts[] = {
    {"psrlw", "u16", 16}, {"psrld", "u32", 32}, {"psrlq", "u64", 64}, {"psllw", "u16", 16}, {"pslld", "u32", 32}, {"psllq", "u64", 64}, {0},
};
static const char *const moves[] = {"movaps", "movups", "movapd", "movupd", "movdqa", "movdqu", "lddqu", "movntps", "movntpd", "movntdq"};

static int vector(const operand_t *operand)
{
    return is_register(operand) && operand->base >= X86_REG_XMM0 && operand->base <= X86_REG_XMM7 ? operand->base - X86_REG_XMM0 : -1;
}

static bool ends(const char *text, const char *end)
{
    size_t length = strlen(text), tail = strlen(end);
    return length >= tail && !strcmp(text + length - tail, end);
}

static const char *whole(lifter_t *lifter, const operand_t *operand)
{
    int number = vector(operand);
    return number >= 0 ? say(lifter, "_xmm[%d]", number) : say(lifter, "xmm_ld(%s)", address_of(lifter, operand));
}

static const char *lane(lifter_t *lifter, const operand_t *operand, int place, const char *kind)
{
    int number = vector(operand), bytes = strstr(kind, "64") ? 8 : 4;
    if (number >= 0)
        return say(lifter, "_xmm[%d].%s[%d]", number, kind, place);
    const char *address = address_of(lifter, operand);
    if (place)
        address = say(lifter, "%s + %d", address, place * bytes);
    return say(lifter, *kind == 'f' ? "sse_%s(MEM%d(%s))" : "%sMEM%d(%s)", *kind == 'f' ? kind : "", bytes * 8, address);
}

static void lift_copy(lifter_t *lifter, const operand_t *to, const operand_t *from)
{
    if (vector(to) >= 0)
        line(lifter, "_xmm[%d] = %s; %s", vector(to), whole(lifter, from), lifter->comment);
    else
        line(lifter, "xmm_st(%s, _xmm[%d]); %s", address_of(lifter, to), vector(from), lifter->comment);
}

static void lift_scalar_copy(lifter_t *lifter, const operand_t *to, const operand_t *from, bool narrow)
{
    const char *kind = narrow ? "u32" : "u64";
    int bits = narrow ? 32 : 64;
    if (vector(to) >= 0 && vector(from) >= 0)
        line(lifter, "_xmm[%d].%s[0] = _xmm[%d].%s[0]; %s", vector(to), kind, vector(from), kind, lifter->comment);
    else if (vector(to) >= 0)
        line(lifter, "_xmm[%d].u64[0] = MEM%d(%s); _xmm[%d].u64[1] = 0; %s", vector(to), bits, address_of(lifter, from), vector(to), lifter->comment);
    else
        line(lifter, "MEM%d(%s) = _xmm[%d].%s[0]; %s", bits, address_of(lifter, to), vector(from), kind, lifter->comment);
}

static bool lift_moves(lifter_t *lifter, const instruction_t *at)
{
    const operand_t *to = &at->operands[0], *from = &at->operands[1];
    const char *name = at->name->text;
    if (at->count != 2)
        return false;
    for (size_t i = 0; i < sizeof moves / sizeof moves[0]; i++)
        if (!strcmp(moves[i], name)) {
            lift_copy(lifter, to, from);
            return true;
        }
    if (!strcmp(name, "movss") || !strcmp(name, "movsd"))
        lift_scalar_copy(lifter, to, from, name[4] == 's');
    else if (!strcmp(name, "movd") && vector(to) >= 0)
        line(lifter, "_xmm[%d].u64[0] = (uint32_t)(%s); _xmm[%d].u64[1] = 0; %s", vector(to), value_of(lifter, from), vector(to), lifter->comment);
    else if (!strcmp(name, "movd"))
        line(lifter, "%s; %s", assign(lifter, to, say(lifter, "_xmm[%d].u32[0]", vector(from))), lifter->comment);
    else if (!strcmp(name, "movq") && vector(to) >= 0 && (is_memory(from) || vector(from) >= 0))
        line(lifter, "_xmm[%d].u64[0] = %s; _xmm[%d].u64[1] = 0; %s", vector(to), lane(lifter, from, 0, "u64"), vector(to), lifter->comment);
    else if (!strcmp(name, "movq") && is_memory(to))
        line(lifter, "MEM64(%s) = _xmm[%d].u64[0]; %s", address_of(lifter, to), vector(from), lifter->comment);
    else
        return false;
    return true;
}

static bool lift_scalar(lifter_t *lifter, const instruction_t *at, const char *name)
{
    static const formula_t formulas[] = {
        {"add", "(_xmm[%d].%s[0] + _s)"}, {"sub", "(_xmm[%d].%s[0] - _s)"}, {"mul", "(_xmm[%d].%s[0] * _s)"}, {"div", "(_xmm[%d].%s[0] / _s)"}, {0},
    };
    bool narrow = ends(at->name->text, "ss");
    const char *kind = narrow ? "f32" : "f64", *type = narrow ? "float" : "double", *value = NULL;
    int number = vector(at->operands);
    for (const formula_t *formula = formulas; formula->name; formula++)
        if (!strcmp(formula->name, name))
            value = say(lifter, formula->text, number, kind);
    if (!strcmp(name, "min") || !strcmp(name, "max"))
        value = say(lifter, "sse_%s%s(_xmm[%d].%s[0], _s)", name, narrow ? "f" : "d", number, kind);
    if (!strcmp(name, "sqrt"))
        value = narrow ? "sqrtf(_s)" : "sqrt(_s)";
    if (!value || at->count != 2 || number < 0)
        return false;
    line(lifter, "{ %s _s = %s; _xmm[%d].%s[0] = (%s)%s; } %s", type, lane(lifter, &at->operands[1], 0, kind), number, kind, type, value, lifter->comment);
    return true;
}

static int predicate_of(const instruction_t *at, const char *name)
{
    if (!strcmp(name, "cmp") && at->count == 3)
        return (int)(at->operands[2].value & 7);
    for (int i = 0; !strncmp(name, "cmp", 3) && i < 8; i++)
        if (!strcmp(name + 3, predicates[i]))
            return i;
    return -1;
}

static bool lift_predicate(lifter_t *lifter, const instruction_t *at, const char *name)
{
    int predicate = predicate_of(at, name), number = vector(at->operands);
    bool narrow = at->name->text[strlen(at->name->text) - 1] == 's', packed = at->name->text[strlen(at->name->text) - 2] == 'p';
    int count = !packed ? 1 : narrow ? 4 : 2;
    const char *kind = narrow ? "f32" : "f64", *sources = "", *results = "";
    if (predicate < 0 || number < 0)
        return false;
    for (int i = 0; i < count; i++) {
        sources = say(lifter, "%s%sdouble _s%d = %s;", sources, i ? " " : "", i, lane(lifter, &at->operands[1], i, kind));
        results = say(lifter, "%s _xmm[%d].%s[%d] = %ssse_cmp_pred(_xmm[%d].%s[%d], _s%d, %d);", results, number, narrow ? "u32" : "u64", i,
            narrow ? "" : "(uint64_t)(int64_t)(int32_t)", number, kind, i, i, predicate);
    }
    line(lifter, "{ %s%s } %s", sources, results, lifter->comment);
    return true;
}

static bool lift_bitwise(lifter_t *lifter, const instruction_t *at, const char *name)
{
    int number = vector(at->operands);
    for (const formula_t *formula = bitwise; formula->name; formula++) {
        if (strcmp(formula->name, name) || at->count != 2 || number < 0)
            continue;
        const char *value = say(lifter, formula->text, say(lifter, "_xmm[%d].u32[_k]", number), "_s.u32[_k]");
        line(lifter, "{ xmm_t _s = %s; for (int _k = 0; _k < 4; _k++) _xmm[%d].u32[_k] = %s; } %s", whole(lifter, &at->operands[1]), number, value, lifter->comment);
        return true;
    }
    return false;
}

static bool lift_addition(lifter_t *lifter, const instruction_t *at, const char *name)
{
    int number = vector(at->operands);
    if (strncmp(name, "padd", 4) && strncmp(name, "psub", 4))
        return false;
    for (const lanes_t *lanes = additions; lanes->name; lanes++) {
        if (strcmp(lanes->name, name + 4) || number < 0)
            continue;
        line(lifter, "{ xmm_t _s = %s; for (int _k = 0; _k < %d; _k++) _xmm[%d].%s[_k] %s= _s.%s[_k]; } %s", whole(lifter, &at->operands[1]), 128 / lanes->bits, number,
            lanes->kind, name[1] == 'a' ? "+" : "-", lanes->kind, lifter->comment);
        return true;
    }
    return false;
}

static bool lift_shifts(lifter_t *lifter, const instruction_t *at, const char *name)
{
    int number = vector(at->operands);
    for (const lanes_t *lanes = shifts; lanes->name; lanes++) {
        if (strcmp(lanes->name, name) || number < 0)
            continue;
        const operand_t *by = &at->operands[1];
        const char *count = is_number(by) ? say(lifter, "%du", (int)(by->value & 0xFF)) : lane(lifter, by, 0, "u64");
        line(lifter, "{ uint64_t _c = %s; for (int _k = 0; _k < %d; _k++) _xmm[%d].%s[_k] = _c > %d ? 0 : (uint%d_t)(_xmm[%d].%s[_k] %s _c); } %s", count,
            128 / lanes->bits, number, lanes->kind, lanes->bits - 1, lanes->bits, number, lanes->kind, name[2] == 'r' ? ">>" : "<<", lifter->comment);
        return true;
    }
    return false;
}

static bool lift_ordered(lifter_t *lifter, const instruction_t *at, const char *name)
{
    if (strcmp(name, "comiss") && strcmp(name, "ucomiss") && strcmp(name, "comisd") && strcmp(name, "ucomisd"))
        return false;
    const char *kind = ends(name, "ss") ? "f32" : "f64";
    line(lifter, "_flag_a = SSE_COMI(_xmm[%d].%s[0], %s); _flag_b = 0; _cf = _flag_a & 1u; %s", vector(at->operands), kind, lane(lifter, &at->operands[1], 0, kind),
        lifter->comment);
    set_flags(lifter, "eflags");
    lifter->written++;
    return true;
}

static bool lift_floats(lifter_t *lifter, const instruction_t *at)
{
    char name[CS_MNEMONIC_SIZE];
    size_t length = strlen(at->name->text);
    if (length < 3)
        return false;
    memcpy(name, at->name->text, length + 1);
    bool packed = ends(name, "ps") || ends(name, "pd"), scalar = ends(name, "ss") || ends(name, "sd");
    if (!packed && !scalar)
        return false;
    name[length - 2] = 0;
    return (scalar && lift_scalar(lifter, at, name)) || (packed && lift_bitwise(lifter, at, name)) || lift_predicate(lifter, at, name);
}

bool lift_vector(lifter_t *lifter, const instruction_t *at)
{
    const char *name = at->name->text;
    bool used = !strncmp(name, "cvt", 3);
    for (int i = 0; i < at->count; i++)
        used |= vector(&at->operands[i]) >= 0;
    if (!strcmp(name, "stmxcsr") || !strcmp(name, "ldmxcsr")) {
        line(lifter, *name == 's' ? "MEM32(%s) = g_mxcsr; %s" : "g_mxcsr = MEM32(%s); %s", address_of(lifter, at->operands), lifter->comment);
        return true;
    }
    if (!used)
        return false;
    if (!lift_moves(lifter, at) && !lift_ordered(lifter, at, name) && !lift_floats(lifter, at) && !lift_addition(lifter, at, name) && !lift_shifts(lifter, at, name))
        refuse(lifter, at);
    return true;
}
