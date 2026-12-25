#include "hash.h"

#include <stdio.h>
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
