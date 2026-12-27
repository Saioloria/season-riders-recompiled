// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "lift.h"

#include <string.h>

#define STATUS "((_fpu_cmp >= 0x10000) ? (uint32_t)(_fpu_cmp & 0x4700) : _fpu_cmp == 2 ? 0x4500u : _fpu_cmp < 0 ? 0x0100u : " \
    "_fpu_cmp == 0 ? 0x4000u : 0x0000u)"
#define TOO_LARGE "if (fabs(_ST(0)) >= 9223372036854775808.0 && !isinf(_ST(0))) _fpu_cmp = 0x10400; else "

static int slot(lifter_t *lifter, const instruction_t *at, int number)
{
    if (number < 0 || number >= at->count || !is_register(&at->operands[number]) || at->operands[number].base < X86_REG_ST0 || at->operands[number].base > X86_REG_ST7)
        refuse(lifter, at);
    return at->operands[number].base - X86_REG_ST0;
}

static const char *need_memory(lifter_t *lifter, const instruction_t *at)
{
    if (!at->count || !is_memory(at->operands))
        refuse(lifter, at);
    return address_of(lifter, at->operands);
}

static const char *source(lifter_t *lifter, const instruction_t *at)
{
    if (!at->count)
        return "_ST(1)";
    const operand_t *operand = &at->operands[at->count > 1 ? 1 : 0];
    if (is_register(operand))
        return say(lifter, "_ST(%d)", slot(lifter, at, at->count > 1 ? 1 : 0));
    if (!is_memory(operand) || (operand->size != 4 && operand->size != 8))
        refuse(lifter, at);
    return say(lifter, operand->size == 4 ? "(double)*(float*)ADDR(%s)" : "*(double*)ADDR(%s)", address_of(lifter, operand));
}

static void lift_fld(lifter_t *lifter, const instruction_t *at)
{
    if (at->count && is_register(at->operands)) {
        int from = slot(lifter, at, 0);
        line(lifter, "{ double _v = _ST(%d); int64_t _s = _STI(%d); fp_push(_v); _STI(0) = _s; } %s", from, from, lifter->comment);
        return;
    }
    const char *address = need_memory(lifter, at);
    int size = at->operands[0].size;
    line(lifter, size == 4 ? "fp_push(*(float*)&MEM32(%s)); %s" : size == 8 ? "fp_push(*(double*)ADDR(%s)); %s" : "fp_push(fp_ld80((const uint8_t*)ADDR(%s))); %s",
        address, lifter->comment);
}

static void lift_fild(lifter_t *lifter, const instruction_t *at)
{
    const char *address = need_memory(lifter, at);
    int size = at->operands[0].size;
    line(lifter, size == 2 ? "fp_push((double)(int16_t)MEM16(%s)); %s" : size == 4 ? "fp_push((double)(int32_t)MEM32(%s)); %s" : "fp_push_i64((int64_t)MEM64(%s)); %s",
        address, lifter->comment);
}

static void lift_fst(lifter_t *lifter, const instruction_t *at)
{
    bool pops = instruction_is(at, "fstp");
    if (at->count && is_register(at->operands)) {
        int to = slot(lifter, at, 0);
        line(lifter, "{ _ST(%d) = _ST(0); _STI(%d) = _STI(0);%s } %s", to, to, pops ? " fp_pop();" : "", lifter->comment);
        return;
    }
    const char *address = need_memory(lifter, at), *value = pops ? "fp_pop()" : "_ST(0)";
    if (at->operands[0].size == 4)
        line(lifter, "{ float _v = (float)%s; *(float*)ADDR(%s) = _v; } %s", value, address, lifter->comment);
    else if (at->operands[0].size == 8 && pops)
        line(lifter, "{ double _v = fp_pop(); *(double*)ADDR(%s) = _v; } %s", address, lifter->comment);
    else if (at->operands[0].size == 8)
        line(lifter, "*(double*)ADDR(%s) = _ST(0); %s", address, lifter->comment);
    else if (pops)
        line(lifter, "fp_st80((uint8_t*)ADDR(%s), fp_pop()); %s", address, lifter->comment);
    else
        refuse(lifter, at);
}

static void lift_fist(lifter_t *lifter, const instruction_t *at)
{
    bool pops = instruction_is(at, "fistp");
    const char *address = need_memory(lifter, at), *value = pops ? "fp_pop()" : "_ST(0)";
    int bits = at->operands[0].size * 8;
    if (bits == 16 || bits == 32)
        line(lifter, "MEM%d(%s) = fp_fit%d(fp_to_int(%s)); %s", bits, address, bits, value, lifter->comment);
    else
        line(lifter, "{ int64_t _q = fp_st0_to_i64(_ST(0), _STI(0), _fpu_cw);%s MEM64(%s) = (uint64_t)_q; } %s", pops ? " (void)fp_pop();" : "", address,
            lifter->comment);
}

static char sign_of(const char *name)
{
    return !strncmp(name, "add", 3) ? '+' : !strncmp(name, "mul", 3) ? '*' : !strncmp(name, "sub", 3) ? '-' : '/';
}

static void compute(lifter_t *lifter, const char *to, const char *a, char sign, const char *b, bool reversed, const char *before, const char *after)
{
    const char text[2] = {sign, 0};
    line(lifter, "%s%s = FP_PC(%s %s %s);%s %s", before, to, reversed ? b : a, text, reversed ? a : b, after, lifter->comment);
}

static void lift_arithmetic(lifter_t *lifter, const instruction_t *at)
{
    const char *name = at->name->text + 1, *to = "_ST(0)";
    if (!at->count && name[3] == 'r')
        refuse(lifter, at);
    if (at->count >= 2 && is_register(at->operands))
        to = say(lifter, "_ST(%d)", slot(lifter, at, 0));
    compute(lifter, to, to, sign_of(name), source(lifter, at), name[3] == 'r', "", "");
}

static void lift_popping(lifter_t *lifter, const instruction_t *at)
{
    const char *name = at->name->text + 1;
    int number = at->count && is_register(at->operands) ? slot(lifter, at, 0) : 1;
    const char *to = say(lifter, "_ST(%d)", number ? number - 1 : 0);
    compute(lifter, to, to, sign_of(name), "_v", name[3] == 'r', "{ double _v = fp_pop(); ", " }");
}

static void lift_with_integer(lifter_t *lifter, const instruction_t *at)
{
    const char *name = at->name->text + 2, *address = need_memory(lifter, at);
    const char *value = say(lifter, at->operands[0].size == 2 ? "(double)(int16_t)MEM16(%s)" : "(double)(int32_t)MEM32(%s)", address);
    compute(lifter, "_ST(0)", "_ST(0)", sign_of(name), value, name[3] == 'r', "", "");
}

static void lift_fxch(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "fp_xch(%d); %s", at->count ? slot(lifter, at, at->count - 1) : 1, lifter->comment);
}

static void lift_fcmov(lifter_t *lifter, const instruction_t *at)
{
    static const struct {
        const char *name, *suffix;
    } suffixes[] = {{"b", "b"}, {"nb", "ae"}, {"e", "e"}, {"ne", "ne"}, {"be", "be"}, {"nbe", "a"}, {"u", "p"}, {"nu", "np"}};
    size_t i = 0;
    while (strcmp(suffixes[i].name, at->name->text + 5))
        i++;
    int from = at->count ? slot(lifter, at, at->count - 1) : 1;
    line(lifter, "if (%s) { _ST(0) = _ST(%d); _STI(0) = _STI(%d); } %s", condition(lifter, at, suffixes[i].suffix), from, from, lifter->comment);
}

static void lift_fcom(lifter_t *lifter, const instruction_t *at)
{
    const char *name = at->name->text;
    size_t length = strlen(name);
    bool twice = !strcmp(name + length - 2, "pp"), once = !twice && name[length - 1] == 'p';
    line(lifter, "_fpu_cmp = FPU_CMP(_ST(0), %s); %s", twice ? "_ST(1)" : source(lifter, at), lifter->comment);
    if (twice || once)
        line(lifter, twice ? "fp_pop(); fp_pop();" : "fp_pop();");
}

static void lift_fcomi(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "_flag_a = SSE_COMI(_ST(0), %s); _flag_b = 0; _cf = _flag_a & 1u; %s", source(lifter, at), lifter->comment);
    if (strchr(at->name->text, 'p'))
        line(lifter, "fp_pop();");
    set_flags(lifter, "eflags");
    lifter->written++;
}

static void lift_status(lifter_t *lifter, const instruction_t *at)
{
    if (at->count && is_memory(at->operands))
        line(lifter, "MEM16(%s) = (uint16_t)" STATUS "; %s", address_of(lifter, at->operands), lifter->comment);
    else
        line(lifter, "eax = (eax & 0xFFFF0000u) | " STATUS "; %s", lifter->comment);
}

static void lift_store_control(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "MEM16(%s) = _fpu_cw; %s", need_memory(lifter, at), lifter->comment);
}

static void lift_load_control(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "_fpu_cw = MEM16(%s); %s", need_memory(lifter, at), lifter->comment);
}

static void lift_plain(lifter_t *lifter, const instruction_t *at)
{
    static const struct {
        const char *name, *text;
    } lines[] = {
        {"fchs", "_ST(0) = -_ST(0);"},
        {"fabs", "_ST(0) = fabs(_ST(0));"},
        {"fsqrt", "_ST(0) = FP_PC(sqrt(_ST(0)));"},
        {"fptan", TOO_LARGE "{ _ST(0) = tan(_ST(0)); fp_push(1.0); _fpu_cmp = 1; }"},
        {"fpatan", "{ double _x = fp_pop(); _ST(0) = atan2(_ST(0), _x); }"},
        {"fsin", TOO_LARGE "{ _ST(0) = sin(_ST(0)); _fpu_cmp = 1; }"},
        {"fcos", TOO_LARGE "{ _ST(0) = cos(_ST(0)); _fpu_cmp = 1; }"},
        {"fld1", "fp_push(1.0);"},
        {"fldz", "fp_push(0.0);"},
        {"fldpi", "fp_push(3.14159265358979323846);"},
        {"frndint", "_ST(0) = fp_round_cw(_ST(0), _fpu_cw); /* frndint */"},
        {"fnclex", "/* fclex: no exception state modelled */"},
        {"fclex", "/* fclex: no exception state modelled */"},
        {"wait", "/* fwait */"},
        {"fwait", "/* fwait */"},
    };
    size_t i = 0;
    while (strcmp(lines[i].name, at->name->text))
        i++;
    line(lifter, "%s %s", lines[i].text, lifter->comment);
}

const rule_t x87_rules[] = {
    {"fld", lift_fld}, {"fild", lift_fild}, {"fst", lift_fst}, {"fstp", lift_fst}, {"fist", lift_fist}, {"fistp", lift_fist}, {"fadd", lift_arithmetic},
    {"fsub", lift_arithmetic}, {"fsubr", lift_arithmetic}, {"fmul", lift_arithmetic}, {"fdiv", lift_arithmetic}, {"fdivr", lift_arithmetic},
    {"faddp", lift_popping}, {"fsubp", lift_popping}, {"fsubrp", lift_popping}, {"fmulp", lift_popping}, {"fdivp", lift_popping}, {"fdivrp", lift_popping},
    {"fiadd", lift_with_integer}, {"fisub", lift_with_integer}, {"fisubr", lift_with_integer}, {"fimul", lift_with_integer}, {"fidiv", lift_with_integer},
    {"fidivr", lift_with_integer}, {"fxch", lift_fxch}, {"fcmovb", lift_fcmov}, {"fcmovnb", lift_fcmov}, {"fcmove", lift_fcmov}, {"fcmovne", lift_fcmov},
    {"fcmovbe", lift_fcmov}, {"fcmovnbe", lift_fcmov}, {"fcmovu", lift_fcmov}, {"fcmovnu", lift_fcmov}, {"fcom", lift_fcom}, {"fcomp", lift_fcom},
    {"fcompp", lift_fcom}, {"fucom", lift_fcom}, {"fucomp", lift_fcom}, {"fucompp", lift_fcom}, {"fcomi", lift_fcomi}, {"fucomi", lift_fcomi},
    {"fcompi", lift_fcomi}, {"fucompi", lift_fcomi}, {"fcomip", lift_fcomi}, {"fucomip", lift_fcomi}, {"fnstsw", lift_status}, {"fstsw", lift_status},
    {"fnstcw", lift_store_control}, {"fstcw", lift_store_control}, {"fldcw", lift_load_control}, {"fchs", lift_plain}, {"fabs", lift_plain},
    {"fsqrt", lift_plain}, {"fptan", lift_plain}, {"fpatan", lift_plain}, {"fsin", lift_plain}, {"fcos", lift_plain}, {"fld1", lift_plain},
    {"fldz", lift_plain}, {"fldpi", lift_plain}, {"frndint", lift_plain}, {"fnclex", lift_plain}, {"fclex", lift_plain}, {"wait", lift_plain},
    {"fwait", lift_plain}, {0},
};
