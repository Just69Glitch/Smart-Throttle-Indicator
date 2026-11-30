#pragma once
namespace dti
{
void OpenLog();
void CloseLog();
void SetVerbose(bool enabled);
void Log(const char* fmt, ...);
void DebugLog(const char* fmt, ...);
} // namespace dti
