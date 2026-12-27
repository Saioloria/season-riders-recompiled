#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "compile.h"
#include "digest.h"
#include "files.h"
#include "inflate.h"
#include "source.h"

static int failures;
static const char *folder, *config;

static void expect(const char *what, bool ok)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static void put_file(const char *name, const void *data, size_t size)
{
    char *path = files_path("%s/%s", folder, name);
    files_make_parent(path);
    SDL_SaveFile(path, data, size);
    SDL_free(path);
}

static void test_digests(void)
{
    digest_t digest;
    uint8_t sum[16];
    char text[65];
    static const uint8_t known[16] = {0x90, 0x01, 0x50, 0x98, 0x3c, 0xd2, 0x4f, 0xb0, 0xd6, 0x96, 0x3f, 0x7d, 0x28, 0xe1, 0x7f, 0x72};
    static char many[1000];
    sha256_start(&digest);
    sha256_add(&digest, "abc", 3);
    sha256_end(&digest, text);
    expect("SHA-256 of a known text", !strcmp(text, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    memset(many, 'a', sizeof many);
    sha256_start(&digest);
    for (int i = 0; i < 1000; i++)
        sha256_add(&digest, many, sizeof many);
    sha256_end(&digest, text);
    expect("SHA-256 of a million letters", !strcmp(text, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    md5_start(&digest);
    md5_add(&digest, "abc", 3);
    md5_end(&digest, sum);
    expect("MD5 of a known text", !memcmp(sum, known, 16));
    expect("CRC-32 of a known text", crc32_add(0, (const uint8_t *)"123456789", 9) == 0xCBF43926u);
}

static void test_inflate(void)
{
    static const uint8_t stored[] = {1, 3, 0, 0xFC, 0xFF, 'h', 'a', 'y'}, repeated[] = {0xCB, 0x48, 0xAC, 0xCC, 0x20, 0x17, 0x01, 0x00};
    static const uint8_t own_codes[] = {0x75, 0x51, 0x5B, 0x0A, 0xC0, 0x20, 0x0C, 0xBB, 0x8A, 0x57, 0xCB, 0x98, 0xE0, 0x7E, 0x14, 0xEA, 0x60, 0xD7, 0x1F, 0x56, 0x5B, 0xB3, 0xC2, 0x10, 0x8B, 0x6D, 0x93, 0xF4, 0xA1, 0x5C, 0x67, 0x96, 0x84, 0x54, 0x9A, 0xF4, 0x9C, 0x7A, 0x6D, 0xCF, 0x7A, 0x1E, 0x90, 0x4A, 0xE6, 0x2E, 0x2B, 0x24, 0x4A, 0x20, 0x4C, 0x84, 0x9B, 0x96, 0x33, 0x54, 0x74, 0x78, 0xF2, 0x57, 0x8B, 0xED, 0x00, 0x82, 0x45, 0x37, 0xD3, 0xDD, 0x99, 0x05, 0x87, 0x57, 0xE9, 0x19, 0x51, 0xE9, 0xF9, 0x0C, 0xEC, 0x38, 0x20, 0x48, 0x6F, 0x13, 0xC6, 0x25, 0xA4, 0xBB, 0x96, 0x03, 0x93, 0xA9, 0xA4, 0x1A, 0x4F, 0x7E, 0xB6, 0x41, 0xBB, 0xF3, 0xC5, 0x84, 0xF1, 0x16, 0xDB, 0x8A, 0x84, 0x26, 0x1C, 0x8C, 0x4F, 0xBB, 0xA0, 0xB9, 0xC2, 0x7E, 0xE8, 0x77, 0xBC, 0x7B, 0xE8, 0x09, 0x85, 0x4D, 0x89, 0xBF, 0xD6, 0x62, 0x16, 0x7D, 0x01};
    uint8_t output[600];
    size_t size;
    expect("a stored block", inflate_block(stored, sizeof stored, output, sizeof output, &size) && size == 3 && !memcmp(output, "hay", 3));
    expect("a repeated text", inflate_block(repeated, sizeof repeated, output, sizeof output, &size) && size == 60 && !memcmp(output + 54, "hayhay", 6));
    expect("a block with codes of its own", inflate_block(own_codes, sizeof own_codes, output, sizeof output, &size) && size == 552 && crc32_add(0, output, size) == 2802205316u);
    expect("a cut stream is noticed", !inflate_block(repeated, 3, output, sizeof output, &size));
    expect("too little room is noticed", !inflate_block(repeated, sizeof repeated, output, 4, &size));
    static const uint8_t wrong[] = {7, 7, 7, 7};
    expect("nonsense is noticed", !inflate_block(wrong, sizeof wrong, output, sizeof output, &size));
}

static const char *fail_reading(const char *name)
{
    static problem_t problem;
    known_t known;
    int count = 0;
    char *source = files_path("%s/%s", folder, name), *orig = files_path("%s/orig", folder);
    source_t job = {source, orig, config, NULL, NULL};
    problem = (problem_t){0};
    bool read = source_unpack(&job, &known, &problem);
    char **left = SDL_GlobDirectory(orig, "*", 0, &count);
    expect("a failed disc leaves nothing behind", !read && !count);
    SDL_free(left);
    SDL_free(source);
    SDL_free(orig);
    return problem.reason;
}

static void test_sources(void)
{
    static const uint8_t empty_zip[22] = {'P', 'K', 5, 6};
    put_file("empty/readme.txt", "x", 1);
    put_file("broken.zip", "nothing useful", 14);
    put_file("broken.iso", "nothing useful", 14);
    put_file("empty.zip", empty_zip, sizeof empty_zip);
    put_file("text.txt", "x", 1);
    put_file("strange/data.csa", "x", 1);
    put_file("strange/PXStudioEngine.exe", "something else", 14);
    put_file("half/data1.hdr", "ISc(", 4);
    expect("nothing there", !strcmp(fail_reading("missing.iso"), "nothing"));
    expect("a folder without a game", !strcmp(fail_reading("empty"), "nothing"));
    expect("a ZIP without a game", !strcmp(fail_reading("empty.zip"), "nothing"));
    expect("another kind of file", !strcmp(fail_reading("text.txt"), "nothing"));
    expect("a broken ZIP", !strcmp(fail_reading("broken.zip"), "broken"));
    expect("a broken image", !strcmp(fail_reading("broken.iso"), "broken"));
    expect("half an installer", !strcmp(fail_reading("half"), "broken"));
    expect("an unknown game", !strcmp(fail_reading("strange"), "unknown"));
}

static void test_code(void)
{
    uint8_t program[128] = {'M', 'Z', [100] = 7};
    char *host = files_path("%s/game.exe", folder), *code = files_path("%s/" COMPILE_OUTPUT, folder), key[16];
    SDL_RemovePath(code);
    put_file("game.exe", program, sizeof program);
    uint32_t stamp = files_stamp(host);
    SDL_snprintf(key, sizeof key, "%08x", (unsigned)stamp);
    put_file("code.key", key, 8);
    expect("without code it is not current", !compile_is_current(folder, host));
    put_file(COMPILE_OUTPUT, "x", 1);
    expect("code for this program", compile_is_current(folder, host));
    program[100] = 8;
    put_file("game.exe", program, sizeof program);
    expect("another program has another stamp", files_stamp(host) != stamp);
    expect("code for another program", !compile_is_current(folder, host));
    SDL_free(host);
    SDL_free(code);
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return 2;
    folder = argv[1];
    config = argv[2];
    test_digests();
    test_inflate();
    test_sources();
    test_code();
    printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
