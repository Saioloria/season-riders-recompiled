#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "digest.h"
#include "disk.h"
#include "hook_list.h"
#include "json.h"
#include "translate.h"

#define BASE 0x400000u
#define CODE 0x1000u
#define CODE_PLACE 0x200u
#define CODE_SIZE 0x400u
#define DATA 0x2000u
#define DATA_PLACE 0x600u
#define DATA_SIZE 0x200u
#define FILE_SIZE (DATA_PLACE + DATA_SIZE)

#define ENTRY 0x401000u
#define LOOP 0x401040u
#define SWITCH 0x401080u
#define FLOATS 0x401100u
#define POINTED 0x401140u
#define ARMS 0x4010C0u
#define EVERY 0x401180u
#define EVERY_STEP 16u

static uint8_t file[FILE_SIZE];
static char folder[1024], exe[1100], config[1100];
static float last_part;
static int reports, failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static void put_number(size_t place, uint32_t number, int bytes)
{
    for (int i = 0; i < bytes; i++)
        file[place + (size_t)i] = (uint8_t)(number >> (8 * i));
}

static void put_code(uint32_t address, const char *code, size_t size)
{
    memcpy(file + address - BASE - CODE + CODE_PLACE, code, size);
}

static void put_target(uint32_t address, uint32_t target)
{
    put_number(address - BASE - CODE + CODE_PLACE, target - address - 4, 4);
}

static void put_section(int number, const char *name, uint32_t start, uint32_t place, uint32_t size, uint32_t traits)
{
    size_t at = 0x80 + 24 + 224 + (size_t)number * 40;
    memcpy(file + at, name, strlen(name));
    put_number(at + 8, size, 4);
    put_number(at + 12, start, 4);
    put_number(at + 16, size, 4);
    put_number(at + 20, place, 4);
    put_number(at + 36, traits, 4);
}

static void make_program(void)
{
    memcpy(file, "MZ", 2);
    put_number(0x3C, 0x80, 4);
    memcpy(file + 0x80, "PE", 2);
    put_number(0x84, 0x14C, 2);
    put_number(0x86, 2, 2);
    put_number(0x94, 224, 2);
    put_number(0x98, 0x10B, 2);
    put_number(0x98 + 16, ENTRY - BASE, 4);
    put_number(0x98 + 28, BASE, 4);
    put_number(0x98 + 92, 16, 4);
    put_section(0, ".text", CODE, CODE_PLACE, CODE_SIZE, 0x60000020);
    put_section(1, ".data", DATA, DATA_PLACE, DATA_SIZE, 0xC0000040);
    memset(file + CODE_PLACE, 0xCC, CODE_SIZE);
    put_code(ENTRY, "\xE8\0\0\0\0\x6A\x01\xE8\0\0\0\0\xE8\0\0\0\0\xC3", 18);
    put_target(ENTRY + 1, LOOP);
    put_target(ENTRY + 8, SWITCH);
    put_target(ENTRY + 13, FLOATS);
    put_code(LOOP, "\x55\x8B\xEC\x8B\x4D\x08\x33\xC0\x03\xC1\x49\x75\xFB\x5D\xC2\x04\x00", 17);
    put_code(SWITCH, "\x8B\x44\x24\x04\x83\xF8\x02\x77\x13\xFF\x24\x85\xC0\x10\x40\x00\xB8\x07\0\0\0\xC3\xB8\x08\0\0\0\xC3\x33\xC0\xC3", 31);
    put_number(ARMS - BASE - CODE + CODE_PLACE, SWITCH + 16, 4);
    put_number(ARMS - BASE - CODE + CODE_PLACE + 4, SWITCH + 22, 4);
    put_number(ARMS - BASE - CODE + CODE_PLACE + 8, SWITCH + 16, 4);
    put_code(FLOATS, "\xD9\x44\x24\x04\xD8\x4C\x24\x08\xD9\x5C\x24\x0C\xD9\x44\x24\x04\xD8\x44\x24\x08\xC3", 21);
    put_code(POINTED, "\x33\xC0\x40\xC3", 4);
    put_number(DATA_PLACE + 0x10, POINTED, 4);
}

static void save_hooks(const char *hooks)
{
    digest_t digest;
    char hash[65], text[4000];
    sha256_start(&digest);
    sha256_add(&digest, file, sizeof file);
    sha256_end(&digest, hash);
    snprintf(text, sizeof text,
        "{\"exe_sha256\": {\"cd\": \"%s\"}, \"image_base\": \"0x00400000\", \"entry_point\": \"0x00401000\", \"extra_entries\": [], "
        "\"addresses\": {\"pointer\": \"0x00402020\"}, \"hooks\": {%s}}", hash, hooks);
    expect("the files of the test can be written", disk_write(exe, (const char *)file, sizeof file) && disk_write(config, text, strlen(text)));
}

static void save_files(const char *hook)
{
    char hooks[100];
    snprintf(hooks, sizeof hooks, "\"%s\": \"0x00401140\"", hook);
    save_hooks(hooks);
}

static void follow(float part, void *data)
{
    expect("the progress only grows", part >= last_part && part <= 1.0f && data == &reports);
    last_part = part;
    reports++;
}

static bool run(const char *form, char *error, size_t size)
{
    translate_t job = {.exe = exe, .config = config, .engine = "engine-test", .form = form, .folder = folder, .progress = follow, .data = &reports};
    last_part = 0.0f;
    return translate(&job, error, size);
}

static char *read_output(const char *name)
{
    char path[1200];
    snprintf(path, sizeof path, "%s/src/%s", folder, name);
    char *text = disk_read(path, NULL);
    if (!text) {
        printf("missing: %s\n", path);
        exit(1);
    }
    return text;
}

static void expect_lines(const char *name, const char *const *lines)
{
    char *text = read_output(name);
    const char *at = text;
    for (; *lines && at; lines++) {
        const char *found = strstr(at, *lines);
        if (!found)
            printf("%s has no line, or not in this order: %s\n", name, *lines);
        at = found;
    }
    expect(name, at != NULL);
    free(text);
}

static void test_translation(void)
{
    static const char *const code[] = {
        "void sub_00401000(void) {\n    int _fpu_cmp = 0;\n",
        "    RECOMP_ENTER(0x00401000u);\n",
        "L_00401000:\n    RECOMP_CALL(sub_00401040); /* 0x00401000: call 0x401040 */\n    RECOMP_FLAGS_IN();\n    PUSH32(esp, 1); /* 0x00401005: push 1 */\n",
        "    RECOMP_FLAGS_OUT(); esp += 4; { RECOMP_REGS_OUT(); return; } /* 0x00401011: ret  */\n    RECOMP_REGS_OUT();\n}\n\n",
        "void sub_00401040(void) {\n",
        "    ecx = MEM32(ebp + 0x8); /* 0x00401043: mov ecx, dword ptr [ebp + 8] */\n",
        "    eax = 0; /* 0x00401046: xor eax, eax */\n    _cf = 0;\n    _flag_k = FK_TEST;\nL_00401048:\n",
        "    eax = eax + ecx; /* 0x00401048: add eax, ecx */\n    _flag_k = FK_ADD;\n",
        "    RECOMP_BACKEDGE();\n    if (/* dec result */ CMP_NE(_flag_a, _flag_b)) goto L_00401048; /* 0x0040104B: jne 0x401048 */\nL_0040104D:\n",
        "    RECOMP_FLAGS_OUT(); esp += 8; { RECOMP_REGS_OUT(); return; } /* 0x0040104E: ret 4 */\n",
        "void sub_00401080(void) {\n",
        "    if (CMP_A(_flag_a, _flag_b)) goto L_0040109C; /* 0x00401087: ja 0x40109c */\n",
        "    { _itail_tgt = (uint32_t)(MEM32(eax * 4 + 0x4010C0)); goto _ljump; }\nL_00401090:\n    eax = 7; /* 0x00401090: mov eax, 7 */\n",
        "  _ljump:\n    switch (_itail_tgt) {\n      case 0x00401090u: goto L_00401090;\n      case 0x00401096u: goto L_00401096;\n      default: RECOMP_ITAIL(_itail_tgt);",
        "void sub_00401090(void) { g_alias_entry = 0x00401090u; sub_00401080(); }\n",
        "void sub_00401100(void) {\n",
        "    _ST(0) = (_ST(0) * (double)*(float*)ADDR(esp + 0x8)); /* 0x00401104: fmul dword ptr [esp + 8] */\n",
        "    { float _v = (float)fp_pop(); *(float*)ADDR(esp + 0xC) = _v; }",
        "    _ST(0) = FP_PC(_ST(0) + (double)*(float*)ADDR(esp + 0x8)); /* 0x00401110: fadd dword ptr [esp + 8] */\n",
        "void lifted_animate_body(void) {\n",
        "    eax = eax + 1; /* 0x00401142: inc eax */\n",
        NULL,
    };
    static const char *const functions[] = {"void sub_00401000(void);\nvoid sub_00401040(void);\nvoid sub_00401080(void);\n",
        "void sub_00401100(void);\nvoid sub_00401140(void);\nvoid lifted_animate_body(void);\n", NULL};
    static const char *const dispatch[] = {"    { 0x00401140u, sub_00401140 },\n};\n", "recomp_dispatch_count = 7;", NULL};
    static const char *const hooks[] = {"const recomp_func_t lifted_animate = lifted_animate_body;\nconst uint32_t address_animate = 0x00401140;\n",
        "void sub_00401140(void) { hook_animate(); }\n", "const recomp_func_t lifted_action_value = 0;\nconst uint32_t address_action_value = 0;\n", NULL};
    static const char *const engine[] = {".engine = \"test\",", ".form = \"cd\",", ".exe_name = \"PXStudioEngine.exe\",", ".image_base = 0x00400000,",
        ".entry_point = 0x00401000,", ".fullscreen = 0,", ".pointer = 0x00402020,", NULL};
    char error[300];
    save_files("animate");
    expect("the made-up program can be translated", run("cd", error, sizeof error));
    expect("the end is reported", last_part == 1.0f && reports > 1);
    if (*error)
        printf("%s\n", error);
    expect_lines("recomp_0000.c", code);
    expect_lines("recomp_funcs.h", functions);
    expect_lines("recomp_dispatch.c", dispatch);
    expect_lines("hooks.c", hooks);
    expect_lines("engine_info.c", engine);
}

static void test_again(void)
{
    char error[300], stale[1200];
    char *before = read_output("recomp_0000.c");
    snprintf(stale, sizeof stale, "%s/src/recomp_0001.c", folder);
    expect("a file of an older translation can be written", disk_write(stale, "old", 3));
    expect("a second translation in the same process works", run("cd", error, sizeof error));
    char *after = read_output("recomp_0000.c"), *old = disk_read(stale, NULL);
    expect("and gives the same", !strcmp(before, after));
    expect("and removes what is left of an older one", !old);
    free(before);
    free(after);
    free(old);
}

static void test_every_hook(void)
{
    static const char *const names[] = {
#define NAME(name) #name,
        HOOK_LIST(NAME)
    };
    char hooks[3000] = "", error[300], own[sizeof folder];
    uint32_t address = EVERY;
    snprintf(own, sizeof own, "%s", folder);
    snprintf(folder, sizeof folder, "%s/hooks", own);
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++, address += EVERY_STEP) {
        size_t used = strlen(hooks);
        put_code(address, "\x33\xC0\x40\xC3", 4);
        put_number(DATA_PLACE + 0x40 + i * 4, address, 4);
        snprintf(hooks + used, sizeof hooks - used, "%s\"%s\": \"0x%08x\"", i ? ", " : "", names[i], (unsigned)address);
    }
    save_hooks(hooks);
    bool right = disk_make_folder(folder) && run("cd", error, sizeof error);
    if (!right)
        printf("the message is: %s\n", error);
    expect("a program with every hook can be translated", right);
    snprintf(folder, sizeof folder, "%s", own);
}

static void expect_error(const char *what, const char *form, const char *part)
{
    char error[300];
    bool right = !run(form, error, sizeof error) && strstr(error, part);
    if (!right)
        printf("the message is: %s\n", error);
    expect(what, right);
}

static void test_errors(void)
{
    char tiny[8];
    expect_error("a form without a known hash is refused", "patched", "not the known one");
    save_files("dance");
    expect_error("an unknown hook is refused", "cd", "unknown hook in the config: dance");
    put_code(LOOP + 6, "\x0F\x31", 2);
    save_files("animate");
    expect_error("an instruction without a translation is named", "cd", "0x00401046: unknown instruction rdtsc");
    expect("a short buffer for the message is enough", !run("cd", tiny, sizeof tiny) && strlen(tiny) < sizeof tiny);
    put_code(POINTED, "\xC3", 1);
    file[0x80] = 0;
    save_files("animate");
    expect_error("a file that is no program is refused", "cd", "not a 32-bit Windows program");
    expect("the program of the test can be removed", disk_remove(exe));
    expect_error("a missing program is named", "cd", "cannot read");
}

static void test_json(void)
{
    static const char text[] = "\xEF\xBB\xBF{\"a\": \"0x00557FFF\", \"b\": [1, 22, -3], \"c\": {\"\\u00e4\\n\": \"\\ud83d\\ude00\\\"\"}, \"d\": true, \"e\": []}";
    char path[1100];
    snprintf(path, sizeof path, "%s/test.json", folder);
    expect("the text of the test can be written", disk_write(path, text, sizeof text - 1));
    json_t *json = json_read(path);
    const json_t *list = json_first(json_find(json, "b")), *inner = json_first(json_find(json, "c"));
    expect("a text can be a number", json_number(json_find(json, "a"), 0) == 0x557FFF && !strcmp(json_text(json_find(json, "a"), ""), "0x00557FFF"));
    expect("a list keeps its order", json_number(list, 0) == 1 && json_number(json_next(list), 0) == 22 && json_number(json_next(json_next(list)), 7) == 7);
    expect("escaped letters", inner && !strcmp(json_name(inner), "\xC3\xA4\n") && !strcmp(json_text(inner, ""), "\xF0\x9F\x98\x80\""));
    expect("what is missing gives the other value", json_number(json_find(json, "x"), 5) == 5 && !json_first(json_find(json, "e")) && !strcmp(json_text(NULL, "no"), "no"));
    json_free(json);
    expect("a broken file is refused", disk_write(path, "{\"a\": 1", 7) && !json_read(path) && disk_write(path, "{\"a\": 1} 2", 10) && !json_read(path));
    json_free(NULL);
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    snprintf(folder, sizeof folder, "%s/\xC3\xA4rger", argv[1]);
    snprintf(exe, sizeof exe, "%s/test.exe", folder);
    snprintf(config, sizeof config, "%s/config.json", folder);
    if (!disk_make_folder(folder))
        return 2;
    make_program();
    test_json();
    test_translation();
    test_again();
    test_every_hook();
    test_errors();
    if (!failures)
        printf("the translator is right\n");
    return failures != 0;
}
