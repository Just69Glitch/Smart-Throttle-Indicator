#include <windows.h>
#include <dbghelp.h>
static LONG WINAPI CrashInfo(EXCEPTION_POINTERS* e)
{
    printf("EXCEPTION code=%08lx rip=%p\n", e->ExceptionRecord->ExceptionCode,
           reinterpret_cast<void*>(e->ContextRecord->Rip));
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    CONTEXT context = *e->ContextRecord;
    STACKFRAME64 f = {};
    f.AddrPC.Offset = context.Rip;
    f.AddrPC.Mode = AddrModeFlat;
    f.AddrStack.Offset = context.Rsp;
    f.AddrStack.Mode = AddrModeFlat;
    f.AddrFrame.Offset = context.Rbp;
    f.AddrFrame.Mode = AddrModeFlat;
    for (int n = 0; n < 12; n++)
    {
        char storage[sizeof(SYMBOL_INFO) + 256] = {};
        auto s = reinterpret_cast<SYMBOL_INFO*>(storage);
        s->SizeOfStruct = sizeof(SYMBOL_INFO);
        s->MaxNameLen = 255;
        DWORD64 delta = 0;
        if (SymFromAddr(GetCurrentProcess(), f.AddrPC.Offset, &delta, s))
            printf("  %s + 0x%llx\n", s->Name, delta);
        else
            printf("  0x%llx\n", f.AddrPC.Offset);
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, GetCurrentProcess(), GetCurrentThread(), &f, &context,
                         nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
            break;
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
