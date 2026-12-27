#include "hash.h"

#include <stdio.h>

#ifdef _MSC_VER
#include <windows.h>
#include <bcrypt.h>

bool hash_file(const char *path, uint8_t digest[32])
{
    FILE *file = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    static uint8_t buffer[1 << 16];
    if (fopen_s(&file, path, "rb"))
        return false;
    bool ok = BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, NULL, 0, NULL, 0, 0) >= 0;
    size_t size;
    while (ok && (size = fread(buffer, 1, sizeof buffer, file)) > 0)
        ok = BCryptHashData(hash, buffer, (ULONG)size, 0) >= 0;
    ok = ok && !ferror(file) && BCryptFinishHash(hash, digest, 32, 0) >= 0;
    if (hash)
        BCryptDestroyHash(hash);
    fclose(file);
    return ok;
}
#else
#include <stdlib.h>
#include <string.h>

#include "digest.h"
#include "system.h"

bool hash_file(const char *path, uint8_t digest[32])
{
    FILE *file = fopen(path, "rb");
    uint8_t buffer[1 << 14];
    char text[65];
    digest_t sum;
    size_t size;
    if (!file)
        return false;
    sha256_start(&sum);
    while ((size = fread(buffer, 1, sizeof buffer, file)) > 0)
        sha256_add(&sum, buffer, size);
    bool ok = !ferror(file);
    fclose(file);
    sha256_end(&sum, text);
    for (int i = 0; i < 32; i++) {
        const char pair[] = {text[i * 2], text[i * 2 + 1], 0};
        digest[i] = (uint8_t)strtoul(pair, NULL, 16);
    }
    return ok;
}
#endif
