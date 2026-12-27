// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "lift.h"

#include <string.h>

typedef enum { LEFT, RIGHT, SIGNED } shift_t;

static void need(lifter_t *lifter, const instruction_t *at, int count)
{
    if (at->count != count)
        refuse(lifter, at);
}

static void put(lifter_t *lifter, const operand_t *operand, const char *value)
{
    line(lifter, "%s; %s", assign(lifter, operand, value), lifter->comment);
}

static const char *binary(lifter_t *lifter, const char *a, const char *sign, const char *b)
{
    return say(lifter, "%s %s %s", a, sign, b);
}

static void lift_mov(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    put(lifter, &at->operands[0], value_of(lifter, &at->operands[1]));
}

static void lift_movzx(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    put(lifter, &at->operands[0], say(lifter, "(uint32_t)%s", value_of(lifter, &at->operands[1])));
}

static void lift_movsx(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    put(lifter, &at->operands[0], say(lifter, "(int32_t)(int%d_t)%s", at->operands[1].size == 1 ? 8 : 16, value_of(lifter, &at->operands[1])));
}

static void lift_lea(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    put(lifter, &at->operands[0], offset_of(lifter, &at->operands[1]));
}

static void lift_xchg(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const char *a = value_of(lifter, &at->operands[0]), *b = value_of(lifter, &at->operands[1]);
    line(lifter, "{ uint32_t _tmp = %s; %s", a, lifter->comment);
    line(lifter, "  %s;", assign(lifter, &at->operands[0], b));
    line(lifter, "  %s; }", assign(lifter, &at->operands[1], "_tmp"));
}

static int stack_bits(const instruction_t *at)
{
    unsigned reg = is_register(&at->operands[0]) ? at->operands[0].base : 0;
    bool segment = reg == X86_REG_CS || reg == X86_REG_DS || reg == X86_REG_ES || reg == X86_REG_SS || reg == X86_REG_FS || reg == X86_REG_GS;
    return segment ? memchr(at->bytes, 0x66, at->size - 1u) ? 16 : 32 : bits_of(&at->operands[0]);
}

static void lift_push(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 1);
    line(lifter, "PUSH%d(esp, %s); %s", stack_bits(at) == 16 ? 16 : 32, value_of(lifter, &at->operands[0]), lifter->comment);
}

static void lift_pop(lifter_t *lifter, const instruction_t *at)
{
    const operand_t *operand = at->operands;
    need(lifter, at, 1);
    if (stack_bits(at) == 16)
        put(lifter, operand, "POP16_VAL(esp)");
    else if (is_register(operand))
        line(lifter, "%s = POP32_VAL(esp); %s", register_name(lifter, operand->base), lifter->comment);
    else
        line(lifter, "POP32(esp, %s); %s", value_of(lifter, operand), lifter->comment);
}

static void lift_push_flags(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "PUSH%d(esp, " EFLAGS "); %s", instruction_is(at, "pushf") ? 16 : 32, lifter->comment);
}

static void lift_pop_flags(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "{ uint32_t _fl = POP%d_VAL(esp); %s", instruction_is(at, "popf") ? 16 : 32, lifter->comment);
    line(lifter, "  _flag_k = FK_EFLAGS; _flag_a = _fl; _flag_b = 0;");
    line(lifter, "  _cf = _fl & 1u; _df = (_fl & 0x400u) ? -1 : 1; }");
    set_flags(lifter, NULL);
}

static void lift_add(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const char *a = value_of(lifter, &at->operands[0]), *b = value_of(lifter, &at->operands[1]);
    capture(lifter, a, b, bits_of(&at->operands[0]));
    line(lifter, "_cf = (uint32_t)((uint32_t)(_flag_a + _flag_b) < (uint32_t)_flag_a);");
    put(lifter, &at->operands[0], binary(lifter, a, "+", b));
    set_flags(lifter, "add");
}

static void lift_sub(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const char *a = value_of(lifter, &at->operands[0]), *b = value_of(lifter, &at->operands[1]);
    capture(lifter, a, b, bits_of(&at->operands[0]));
    line(lifter, "_cf = (uint32_t)CMP_B(" FLAGS ");");
    put(lifter, &at->operands[0], binary(lifter, a, "-", b));
    set_flags(lifter, "sub");
}

static void lift_step(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 1);
    const char *a = value_of(lifter, &at->operands[0]);
    bool up = instruction_is(at, "inc");
    capture(lifter, a, "1", bits_of(&at->operands[0]));
    put(lifter, &at->operands[0], binary(lifter, a, up ? "+" : "-", "1"));
    set_flags(lifter, up ? "inc" : "dec");
}

static void lift_neg(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 1);
    const char *a = value_of(lifter, &at->operands[0]);
    capture(lifter, "0", a, bits_of(&at->operands[0]));
    line(lifter, "_cf = (%s) != 0;", a);
    put(lifter, &at->operands[0], say(lifter, "(uint32_t)(0u - (uint32_t)%s)", a));
    set_flags(lifter, "sub");
}

static void lift_not(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 1);
    put(lifter, &at->operands[0], say(lifter, "~%s", value_of(lifter, &at->operands[0])));
}

static void multiply_eax(lifter_t *lifter, const instruction_t *at)
{
    const char *a = value_of(lifter, &at->operands[0]), *comment = lifter->comment;
    bool plain = instruction_is(at, "mul");
    int size = at->operands[0].size;
    if (size == 1 && plain) {
        line(lifter, "{ uint32_t _r = (uint32_t)LO8(eax) * (uint8_t)(%s); %s", a, comment);
        line(lifter, "  SET_LO16(eax, _r); uint32_t _ov = (_r >> 8) != 0;");
    } else if (size == 1) {
        line(lifter, "{ int32_t _r = (int32_t)(int8_t)LO8(eax) * (int8_t)(%s); %s", a, comment);
        line(lifter, "  SET_LO16(eax, (uint16_t)_r); uint32_t _ov = _r != (int8_t)_r;");
    } else if (size == 2 && plain) {
        line(lifter, "{ uint32_t _r = (uint32_t)LO16(eax) * (uint16_t)(%s); %s", a, comment);
        line(lifter, "  SET_LO16(eax, _r); SET_LO16(edx, _r >> 16); uint32_t _ov = (_r >> 16) != 0;");
    } else if (size == 2) {
        line(lifter, "{ int32_t _r = (int32_t)(int16_t)LO16(eax) * (int16_t)(%s); %s", a, comment);
        line(lifter, "  SET_LO16(eax, (uint16_t)_r); SET_LO16(edx, (uint16_t)(_r >> 16)); uint32_t _ov = _r != (int16_t)_r;");
    } else if (plain) {
        line(lifter, "{ uint64_t _r = (uint64_t)eax * (uint32_t)(%s); %s", a, comment);
        line(lifter, "  eax = (uint32_t)_r; edx = (uint32_t)(_r >> 32); uint32_t _ov = edx != 0;");
    } else {
        line(lifter, "{ int64_t _r = (int64_t)(int32_t)eax * (int32_t)(%s); %s", a, comment);
        line(lifter, "  eax = (uint32_t)_r; edx = (uint32_t)(_r >> 32); uint32_t _ov = _r != (int32_t)_r;");
    }
    line(lifter, "  _flag_k = FK_EFLAGS; _flag_a = _ov ? 0x801u : 0u; _flag_b = 0; _cf = _ov; }");
    set_flags(lifter, NULL);
}

static void lift_mul(lifter_t *lifter, const instruction_t *at)
{
    if (at->count == 1) {
        multiply_eax(lifter, at);
        return;
    }
    if (instruction_is(at, "mul") || (at->count != 2 && at->count != 3))
        refuse(lifter, at);
    const char *a = value_of(lifter, &at->operands[at->count - 2]), *b = value_of(lifter, &at->operands[at->count - 1]);
    put(lifter, &at->operands[0], say(lifter, "(uint32_t)((uint32_t)%s * (uint32_t)%s)", a, b));
}

static void divide_narrow(lifter_t *lifter, const instruction_t *at, const char *by)
{
    const char *comment = lifter->comment;
    bool plain = instruction_is(at, "div");
    if (at->operands[0].size == 1 && plain) {
        line(lifter, "{ uint32_t _n = LO16(eax), _d = (uint8_t)(%s); %s", by, comment);
        line(lifter, "  SET_LO16(eax, _d ? ((_n %% _d) << 8) | ((_n / _d) & 0xFFu) : 0u); }");
    } else if (at->operands[0].size == 1) {
        line(lifter, "{ int32_t _n = (int16_t)LO16(eax), _d = (int8_t)(%s); %s", by, comment);
        line(lifter, "  SET_LO16(eax, _d ? (((uint32_t)(_n %% _d) & 0xFFu) << 8) | ((uint32_t)(_n / _d) & 0xFFu) : 0u); }");
    } else if (plain) {
        line(lifter, "{ uint32_t _n = (LO16(edx) << 16) | LO16(eax), _d = (uint16_t)(%s); %s", by, comment);
        line(lifter, "  SET_LO16(eax, _d ? _n / _d : 0u); SET_LO16(edx, _d ? _n %% _d : 0u); }");
    } else {
        line(lifter, "{ int32_t _n = (int32_t)((LO16(edx) << 16) | LO16(eax)), _d = (int16_t)(%s); %s", by, comment);
        line(lifter, "  int _ok = _d && !(_d == -1 && _n == INT32_MIN);");
        line(lifter, "  SET_LO16(eax, _ok ? (uint32_t)(_n / _d) : 0u); SET_LO16(edx, _ok ? (uint32_t)(_n %% _d) : 0u); }");
    }
}

static void lift_div(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 1);
    const char *by = value_of(lifter, &at->operands[0]);
    if (at->operands[0].size == 1 || at->operands[0].size == 2) {
        divide_narrow(lifter, at, by);
        return;
    }
    if (instruction_is(at, "div")) {
        line(lifter, "{ uint64_t _dividend = ((uint64_t)edx << 32) | eax; uint32_t _dv = (uint32_t)%s; %s", by, lifter->comment);
        line(lifter, "  if (_dv) { eax = (uint32_t)(_dividend / _dv); edx = (uint32_t)(_dividend %% _dv); }");
    } else {
        line(lifter, "{ int64_t _dividend = (int64_t)(((uint64_t)edx << 32) | eax); int32_t _dv = (int32_t)%s; %s", by, lifter->comment);
        line(lifter, "  if (_dv && !(_dv == -1 && _dividend == INT64_MIN)) { eax = (uint32_t)((int32_t)(_dividend / _dv)); edx = (uint32_t)((int32_t)(_dividend %% _dv)); }");
    }
    line(lifter, "  else { eax = 0; edx = 0; } }");
}

static void lift_logic(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const operand_t *to = &at->operands[0];
    const char *a = value_of(lifter, to), *b = value_of(lifter, &at->operands[1]);
    if (instruction_is(at, "and")) {
        capture(lifter, a, b, bits_of(to));
        put(lifter, to, binary(lifter, a, "&", b));
        set_flags(lifter, "and");
    } else if (instruction_is(at, "xor") && same_register(at)) {
        capture(lifter, "0", "0", bits_of(to));
        put(lifter, to, "0");
        set_flags(lifter, "xor");
    } else {
        bool exclusive = instruction_is(at, "xor");
        const char *result = binary(lifter, a, exclusive ? "^" : "|", b), *held = say(lifter, "(%s)", result);
        capture(lifter, held, held, bits_of(to));
        put(lifter, to, result);
        set_flags(lifter, exclusive ? "xor" : "or");
    }
    line(lifter, "_cf = 0;");
}

static const char *shift_count(lifter_t *lifter, const operand_t *operand, int *count)
{
    *count = is_number(operand) ? (int)(operand->value & 31) : -1;
    return *count >= 0 ? say(lifter, "%du", *count) : say(lifter, "((%s) & 31)", value_of(lifter, operand));
}

static const char *shifted_out(lifter_t *lifter, const char *a, const char *count, int known, int width, shift_t kind)
{
    if (!known)
        return "_cf";
    if (known > 0) {
        if (known > width && kind != SIGNED)
            return "0u";
        int by = kind == LEFT ? width - known : known <= width ? known - 1 : width - 1;
        return say(lifter, "(((%s) >> %d) & 1u)", a, by);
    }
    if (kind == LEFT)
        return say(lifter, "((%s) <= %d ? (((%s) >> (%d - (%s))) & 1u) : 0u)", count, width, a, width, count);
    if (kind == RIGHT)
        return say(lifter, "((%s) <= %d ? (((%s) >> ((%s) - 1)) & 1u) : 0u)", count, width, a, count);
    return say(lifter, "((%s) <= %d ? (((%s) >> ((%s) - 1)) & 1u) : (((%s) >> %d) & 1u))", count, width, a, count, a, width - 1);
}

static void shift_flags(lifter_t *lifter, const char *result, const char *count, int width)
{
    if (width < 32)
        result = say(lifter, "((uint32_t)(%s) << %d)", result, 32 - width);
    line(lifter, "if (%s) { _flag_a = recomp_flags_pack(%s, _cf, 0, 0); _flag_b = 0; _flag_k = FK_EFLAGS; }", count, result);
    set_flags(lifter, NULL);
}

static void lift_shift(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const operand_t *to = &at->operands[0];
    int known, width = bits_of(to);
    const char *a = value_of(lifter, to), *count = shift_count(lifter, &at->operands[1], &known);
    shift_t kind = instruction_is(at, "shr") ? RIGHT : instruction_is(at, "sar") ? SIGNED : LEFT;
    line(lifter, "if (%s) _cf = %s; %s", count, shifted_out(lifter, a, count, known, width, kind), lifter->comment);
    if (kind == SIGNED) {
        const char *source = width == 32 ? a : say(lifter, "(int32_t)(int%d_t)(%s)", width, a);
        const char *result = say(lifter, "(uint32_t)((int32_t)%s >> %s)", source, count);
        shift_flags(lifter, say(lifter, "(%s)", result), count, width);
        line(lifter, "%s;", assign(lifter, to, result));
        return;
    }
    const char *result = binary(lifter, a, kind == LEFT ? "<<" : ">>", count);
    shift_flags(lifter, say(lifter, "(%s)", result), count, width);
    put(lifter, to, result);
}

static void lift_double_shift(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 3);
    const operand_t *to = &at->operands[0];
    int known, width = bits_of(to);
    bool left = instruction_is(at, "shld");
    const char *a = value_of(lifter, to), *from = value_of(lifter, &at->operands[1]), *count = shift_count(lifter, &at->operands[2], &known);
    const char *live = known < 0 ? say(lifter, "(%s) && (%s) < %d", count, count, width) : "1";
    if (!known || known >= width) {
        line(lifter, "/* %s by %s: undefined, dst held */ %s", at->name->text, count, lifter->comment);
        set_flags(lifter, NULL);
        return;
    }
    const char *result = say(lifter, "((%s) ? (((%s) %s (%s)) | ((uint32_t)(%s) %s (%d - (%s)))) : (%s))", live, a, left ? "<<" : ">>", count, from,
        left ? ">>" : "<<", width, count, a);
    line(lifter, "if (%s) _cf = %s; %s", live, shifted_out(lifter, a, count, known, width, left ? LEFT : RIGHT), lifter->comment);
    shift_flags(lifter, result, live, width);
    line(lifter, "%s;", assign(lifter, to, result));
}

static void lift_rotate(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const operand_t *to = &at->operands[0];
    int width = bits_of(to);
    bool carry = at->name->text[1] == 'c', left = at->name->text[2] == 'l';
    const char *a = value_of(lifter, to), *count = value_of(lifter, &at->operands[1]), *step;
    const char *mask = width == 32 ? "0xFFFFFFFFu" : say(lifter, "%du", (1 << width) - 1);
    if (left)
        step = say(lifter, "uint32_t _rb = (_rv >> %d) & 1u; _rv = ((_rv << 1) | %s) & %s; _cf = _rb;", width - 1, carry ? "_cf" : "_rb", mask);
    else
        step = say(lifter, "uint32_t _rb = _rv & 1u; _rv = ((_rv >> 1) | (%s << %d)) & %s; _cf = _rb;", carry ? "_cf" : "_rb", width - 1, mask);
    line(lifter, "{ uint32_t _rv = (%s) & %s, _rn = ((%s) & 31) %% %du; for (uint32_t _i=0;_i<_rn;_i++){ %s } "
        "if (_rn) { _flag_a = recomp_eflags_setcf(_flag_k, _flag_a, _flag_b, _cf, _df); _flag_b = 0; _flag_k = FK_EFLAGS; } %s; } %s",
        a, mask, count, carry ? width + 1 : width, step, assign(lifter, to, "_rv"), lifter->comment);
    set_flags(lifter, NULL);
}

static void lift_compare(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const char *a = value_of(lifter, &at->operands[0]), *b = value_of(lifter, &at->operands[1]);
    bool test = instruction_is(at, "test");
    line(lifter, "/* %s %s, %s */ %s", test ? "test" : "cmp", a, b, lifter->comment);
    capture(lifter, a, b, bits_of(&at->operands[0]));
    line(lifter, test ? "_cf = 0;" : "_cf = (uint32_t)CMP_B(" FLAGS ");");
    set_flags(lifter, test ? "test" : "cmp");
}

static void lift_bit(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const char *name = at->name->text, *place = NULL, *a, *number, *offset = value_of(lifter, &at->operands[1]);
    if (is_memory(&at->operands[0]) && is_register(&at->operands[1])) {
        place = say(lifter, "((%s) + (uint32_t)(((int32_t)(%s) >> 5) * 4))", address_of(lifter, &at->operands[0]), offset);
        a = say(lifter, "MEM32(%s)", place);
    } else
        a = value_of(lifter, &at->operands[0]);
    number = say(lifter, "((%s) & 31)", offset);
    line(lifter, "/* %s %s, %s */ %s", name, a, number, lifter->comment);
    capture(lifter, a, number, 32);
    line(lifter, "_cf = (_flag_a >> _flag_b) & 1u;");
    set_flags(lifter, "bt");
    if (!name[2])
        return;
    const char *value = say(lifter, "_flag_a %s (1u << _flag_b)", name[2] == 's' ? "|" : name[2] == 'r' ? "& ~" : "^");
    if (place)
        line(lifter, "MEM32(%s) = %s; %s", place, value, lifter->comment);
    else
        put(lifter, &at->operands[0], value);
}

static void lift_set(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 1);
    put(lifter, &at->operands[0], say(lifter, "(%s) ? 1 : 0", condition(lifter, at, at->name->text + 3)));
}

static void lift_adc(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    line(lifter, "{ uint32_t _aa = %s, _ab = %s, _ac = " CARRY "; %s", value_of(lifter, &at->operands[0]), value_of(lifter, &at->operands[1]), lifter->comment);
    line(lifter, "  %s;", assign(lifter, &at->operands[0], "_aa + _ab + _ac"));
    line(lifter, "  _flag_a = recomp_flags_adc(_aa, _ab, _ac); _flag_b = 0;");
    line(lifter, "  _flag_k = FK_EFLAGS; _cf = _flag_a & 1u; }");
    set_flags(lifter, NULL);
}

static void lift_sbb(lifter_t *lifter, const instruction_t *at)
{
    need(lifter, at, 2);
    const char *carry = CARRY, *value = "_sa - _sb - _sc";
    if (same_register(at)) {
        value = "_sc ? 0xFFFFFFFFu : 0";
        if (lifter->flags && (!strcmp(lifter->flags, "cmp") || !strcmp(lifter->flags, "sub")))
            carry = "(uint32_t)CMP_B(" FLAGS ")";
    }
    line(lifter, "{ uint32_t _sa = %s, _sb = %s, _sc = %s; %s", value_of(lifter, &at->operands[0]), value_of(lifter, &at->operands[1]), carry, lifter->comment);
    line(lifter, "  %s;", assign(lifter, &at->operands[0], value));
    line(lifter, "  _flag_a = recomp_flags_sbb(_sa, _sb, _sc); _flag_b = 0;");
    line(lifter, "  _flag_k = FK_EFLAGS; _cf = _flag_a & 1u; }");
    set_flags(lifter, NULL);
}

static void lift_call(lifter_t *lifter, const instruction_t *at)
{
    uint32_t target;
    if (instruction_number(at, &target)) {
        const program_t *program = lifter->program;
        if (!target || (target >= program->imports.start && target < program->imports.end))
            refuse(lifter, at);
        if (in_code_range(program, target) && lifter->lifted[target - program->code.start])
            line(lifter, "RECOMP_CALL(sub_%08X); %s", target, lifter->comment);
        else
            line(lifter, "RECOMP_ICALL(0x%08Xu); %s /* not lifted */", target, lifter->comment);
    } else if (at->size == 2 && !memcmp(at->bytes - 5, "\xBA\x00\x03\xFE\x7F\xFF\x12", 7))
        refuse(lifter, at);
    else if (at->count && is_memory(at->operands))
        line(lifter, "RECOMP_ICALL(MEM32(%s)); %s", address_of(lifter, at->operands), lifter->comment);
    else if (at->count && is_register(at->operands))
        line(lifter, "RECOMP_ICALL(%s); %s", value_of(lifter, at->operands), lifter->comment);
    else
        refuse(lifter, at);
    line(lifter, "RECOMP_FLAGS_IN();");
    set_flags(lifter, NULL);
}

static void lift_ret(lifter_t *lifter, const instruction_t *at)
{
    if (lifter->pushed && !at->count)
        line(lifter, "{ uint32_t _rt = MEM32(esp); esp += 4; RECOMP_FLAGS_OUT(); if (_rt != RECOMP_RETADDR) RECOMP_RET_JUMP(_rt); %s } /* push; ret: a jump */ %s",
            lifter->leave, lifter->comment);
    else
        line(lifter, "RECOMP_FLAGS_OUT(); esp += %d; %s %s", 4 + (at->count ? (int)at->operands[0].value : 0), lifter->leave, lifter->comment);
}

static void lift_jmp(lifter_t *lifter, const instruction_t *at)
{
    uint32_t target;
    if (!at->count || (instruction_number(at, &target) && !target))
        refuse(lifter, at);
    if (instruction_number(at, &target))
        line(lifter, "%s %s", go(lifter, target), lifter->comment);
    else if (is_memory(at->operands))
        jump_far(lifter, say(lifter, "MEM32(%s)", address_of(lifter, at->operands)));
    else
        jump_far(lifter, value_of(lifter, at->operands));
}

static void lift_branch(lifter_t *lifter, const instruction_t *at)
{
    uint32_t target;
    const char *name = at->name->text;
    if (!instruction_number(at, &target) || !target)
        refuse(lifter, at);
    const char *when = !strcmp(name, "jecxz") ? "ecx == 0" : !strcmp(name, "jcxz") ? "LO16(ecx) == 0" : !strcmp(name, "loop") ? "--ecx != 0" : condition(lifter, at, name + 1);
    line(lifter, "if (%s) %s %s", when, go(lifter, target), lifter->comment);
}

static void lift_flags_from_ah(lifter_t *lifter, const instruction_t *at)
{
    (void)at;
    line(lifter, "_flag_a = (eax >> 8) & 0xD5u; _flag_b = 0; _cf = _flag_a & 1u; _flag_k = FK_EFLAGS; %s", lifter->comment);
    set_flags(lifter, "eflags");
    lifter->written++;
}

static void lift_break(lifter_t *lifter, const instruction_t *at)
{
    (void)at;
    line(lifter, "/* int3 breakpoint */ %s %s", lifter->leave, lifter->comment);
}

static void lift_port(lifter_t *lifter, const instruction_t *at)
{
    line(lifter, "/* %s: no port I/O under Win32 */ %s", at->name->last, lifter->comment);
}

static void lift_simple(lifter_t *lifter, const instruction_t *at)
{
    static const struct {
        const char *name, *text;
    } lines[] = {
        {"nop", "/* nop */"},
        {"cdq", "edx = TEST_S(eax, eax) ? 0xFFFFFFFFu : 0;"},
        {"cwde", "eax = (uint32_t)(int32_t)(int16_t)LO16(eax);"},
        {"cwd", "edx = ((int16_t)LO16(eax) < 0) ? 0xFFFFu : 0;"},
        {"cbw", "SET_LO16(eax, (uint16_t)(int16_t)(int8_t)LO8(eax));"},
        {"cld", "_df = 1;"},
        {"std", "_df = -1;"},
        {"leave", "esp = ebp; ebp = POP32_VAL(esp);"},
        {"cpuid", "CPUID(eax, ebx, ecx, edx);"},
        {"pushal", "PUSHAD();"},
        {"popal", "POPAD();"},
    };
    size_t i = 0;
    while (strcmp(lines[i].name, at->name->last))
        i++;
    line(lifter, "%s %s", lines[i].text, lifter->comment);
}

const rule_t integer_rules[] = {
    {"mov", lift_mov}, {"movzx", lift_movzx}, {"movsx", lift_movsx}, {"lea", lift_lea}, {"xchg", lift_xchg}, {"push", lift_push}, {"pop", lift_pop},
    {"pushfd", lift_push_flags}, {"pushf", lift_push_flags}, {"popfd", lift_pop_flags}, {"popf", lift_pop_flags}, {"add", lift_add}, {"sub", lift_sub},
    {"inc", lift_step}, {"dec", lift_step}, {"neg", lift_neg}, {"not", lift_not}, {"mul", lift_mul}, {"imul", lift_mul}, {"div", lift_div},
    {"idiv", lift_div}, {"and", lift_logic}, {"or", lift_logic}, {"xor", lift_logic}, {"shl", lift_shift}, {"sal", lift_shift}, {"shr", lift_shift},
    {"sar", lift_shift}, {"shld", lift_double_shift}, {"shrd", lift_double_shift}, {"rol", lift_rotate}, {"ror", lift_rotate}, {"rcl", lift_rotate},
    {"rcr", lift_rotate}, {"cmp", lift_compare}, {"test", lift_compare}, {"bt", lift_bit}, {"bts", lift_bit}, {"btr", lift_bit}, {"btc", lift_bit},
    {"sete", lift_set}, {"setne", lift_set}, {"seta", lift_set}, {"setae", lift_set}, {"setb", lift_set}, {"setbe", lift_set}, {"setg", lift_set},
    {"setge", lift_set}, {"setl", lift_set}, {"setle", lift_set}, {"sets", lift_set}, {"setns", lift_set}, {"seto", lift_set}, {"setno", lift_set},
    {"setp", lift_set}, {"setnp", lift_set}, {"adc", lift_adc}, {"sbb", lift_sbb}, {"call", lift_call}, {"ret", lift_ret}, {"retn", lift_ret},
    {"jmp", lift_jmp}, {"je", lift_branch}, {"jne", lift_branch}, {"ja", lift_branch}, {"jae", lift_branch}, {"jb", lift_branch}, {"jbe", lift_branch},
    {"jg", lift_branch}, {"jge", lift_branch}, {"jl", lift_branch}, {"jle", lift_branch}, {"js", lift_branch}, {"jns", lift_branch}, {"jo", lift_branch},
    {"jno", lift_branch}, {"jp", lift_branch}, {"jnp", lift_branch}, {"jecxz", lift_branch}, {"jcxz", lift_branch}, {"loop", lift_branch},
    {"sahf", lift_flags_from_ah}, {"int3", lift_break}, {"in", lift_port}, {"out", lift_port}, {"outsb", lift_port}, {"outsd", lift_port},
    {"nop", lift_simple}, {"cdq", lift_simple}, {"cwde", lift_simple}, {"cwd", lift_simple}, {"cbw", lift_simple}, {"cld", lift_simple},
    {"std", lift_simple}, {"leave", lift_simple}, {"cpuid", lift_simple}, {"pushal", lift_simple}, {"popal", lift_simple}, {0},
};
