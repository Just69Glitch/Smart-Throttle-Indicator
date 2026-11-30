#include "log.h"
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <string>
#include <share.h>
#include <atomic>
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace dti
{
static std::mutex logMutex;
static FILE* file = nullptr;
static std::atomic<bool> verbose{false};
void SetVerbose(bool enabled)
{
    verbose.store(enabled, std::memory_order_relaxed);
}
void OpenLog()
{
    std::lock_guard<std::mutex> lock(logMutex);
    if (file)
        return;
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH);
    std::wstring p(path);
    auto at = p.find_last_of(L"\\/");
    p = p.substr(0, at + 1) + L"double_throttle_indicator.log";
    file = _wfsopen(p.c_str(), L"w", _SH_DENYNO);
}
static void Write(const char* fmt, va_list args)
{
    std::lock_guard<std::mutex> lock(logMutex);
    if (!file)
        return;
    fprintf(file, "[%llu] ", GetTickCount64());
    vfprintf(file, fmt, args);
    fputc('\n', file);
    fflush(file);
}
void Log(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    Write(fmt, args);
    va_end(args);
}
void DebugLog(const char* fmt, ...)
{
    if (!verbose.load(std::memory_order_relaxed))
        return;
    va_list args;
    va_start(args, fmt);
    Write(fmt, args);
    va_end(args);
}
void CloseLog()
{
    std::lock_guard<std::mutex> lock(logMutex);
    if (file)
    {
        fclose(file);
        file = nullptr;
    }
}
} // namespace dti
