#include "game_build.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstring>

namespace dti::game
{
bool SupportedExecutable(const wchar_t* path)
{
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"rb") || !f)
        return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char digest[32] = {};
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0;
    if (ok)
        ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    unsigned char buffer[65536];
    size_t count;
    if (ok)
        while ((count = fread(buffer, 1, sizeof(buffer), f)) > 0)
            if (BCryptHashData(hash, buffer, static_cast<ULONG>(count), 0) < 0)
            {
                ok = false;
                break;
            }
    ok = ok && !ferror(f);
    fclose(f);
    if (ok)
        ok = BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0;
    if (hash)
        BCryptDestroyHash(hash);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    char hex[65] = {};
    for (unsigned i = 0; i < 32; i++)
        sprintf_s(hex + i * 2, 3, "%02x", digest[i]);
    return ok && strcmp(hex, ExecutableSha256) == 0;
}
} // namespace dti::game
