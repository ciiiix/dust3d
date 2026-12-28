#include "crash_handler.h"
#include <QtGlobal>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdarg>
#include <cwchar>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>
#include <signal.h>
#include <exception>

namespace {

bool g_writingReport = false;
HANDLE g_logHandle = INVALID_HANDLE_VALUE;

void buildReportPath(wchar_t* buffer, size_t count, const wchar_t* fileName)
{
    if (nullptr == buffer || 0 == count)
        return;
    buffer[0] = L'\0';
    wchar_t exePath[MAX_PATH] = { 0 };
    DWORD length = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (0 == length || length >= MAX_PATH)
        return;
    wchar_t* slash = wcsrchr(exePath, L'\\');
    if (nullptr != slash)
        *(slash + 1) = L'\0';
    else
        exePath[0] = L'\0';
    _snwprintf(buffer, count - 1, L"%s%s", exePath, fileName);
    buffer[count - 1] = L'\0';
}

void writeText(const char* text)
{
    if (INVALID_HANDLE_VALUE == g_logHandle || nullptr == text)
        return;
    DWORD written = 0;
    WriteFile(g_logHandle, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
}

void writeFormat(const char* format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    _vsnprintf(buffer, sizeof(buffer) - 2, format, args);
    va_end(args);
    buffer[sizeof(buffer) - 2] = '\0';
    writeText(buffer);
}

void wideToUtf8(const wchar_t* wide, char* out, int outSize)
{
    if (nullptr == out || outSize <= 0)
        return;
    out[0] = '\0';
    if (nullptr == wide)
        return;
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, outSize, nullptr, nullptr);
    out[outSize - 1] = '\0';
}

const char* exceptionCodeName(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
        return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_BREAKPOINT:
        return "EXCEPTION_BREAKPOINT";
    case EXCEPTION_DATATYPE_MISALIGNMENT:
        return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_ILLEGAL_INSTRUCTION:
        return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_PRIV_INSTRUCTION:
        return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_STACK_OVERFLOW:
        return "EXCEPTION_STACK_OVERFLOW";
    case EXCEPTION_IN_PAGE_ERROR:
        return "EXCEPTION_IN_PAGE_ERROR";
    case 0x40000015:
        return "STATUS_FATAL_APP_EXIT";
    case 0xE06D7363:
        return "CPP_EXCEPTION";
    default:
        return "UNKNOWN";
    }
}

// Symbols first (when a matching .pdb sits next to the executable), then the
// module and its offset, which is enough to map a frame back with the pdb.
void writeAddress(DWORD64 address, int index)
{
    if (0 == address) {
        writeFormat("  #%02d 0x00000000\n", index);
        return;
    }

    char symbolBuffer[sizeof(SYMBOL_INFO) + 512];
    std::memset(symbolBuffer, 0, sizeof(symbolBuffer));
    SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(symbolBuffer);
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = 500;
    DWORD64 displacement = 0;
    if (SymFromAddr(GetCurrentProcess(), address, &displacement, symbol) && symbol->Name[0]) {
        IMAGEHLP_LINE64 line;
        std::memset(&line, 0, sizeof(line));
        line.SizeOfStruct = sizeof(line);
        DWORD lineDisplacement = 0;
        if (SymGetLineFromAddr64(GetCurrentProcess(), address, &lineDisplacement, &line) && nullptr != line.FileName) {
            writeFormat("  #%02d %s+0x%llx (%s:%lu)\n", index, symbol->Name,
                static_cast<unsigned long long>(displacement), line.FileName, line.LineNumber);
        } else {
            writeFormat("  #%02d %s+0x%llx\n", index, symbol->Name,
                static_cast<unsigned long long>(displacement));
        }
        return;
    }

    IMAGEHLP_MODULE64 module;
    std::memset(&module, 0, sizeof(module));
    module.SizeOfStruct = sizeof(module);
    if (SymGetModuleInfo64(GetCurrentProcess(), address, &module) && module.ModuleName[0]) {
        writeFormat("  #%02d %s+0x%llx\n", index, module.ModuleName,
            static_cast<unsigned long long>(address - module.BaseOfImage));
        return;
    }
    writeFormat("  #%02d 0x%08llx\n", index, static_cast<unsigned long long>(address));
}

void writeStackTrace(CONTEXT* context)
{
    if (nullptr == context) {
        void* frames[64];
        USHORT count = CaptureStackBackTrace(0, 64, frames, nullptr);
        for (USHORT i = 0; i < count; ++i)
            writeAddress(reinterpret_cast<DWORD64>(frames[i]), i);
        return;
    }

    STACKFRAME64 frame;
    std::memset(&frame, 0, sizeof(frame));
    DWORD machineType = IMAGE_FILE_MACHINE_I386;
#if defined(_M_X64) || defined(__x86_64__)
    machineType = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = context->Rip;
    frame.AddrFrame.Offset = context->Rbp;
    frame.AddrStack.Offset = context->Rsp;
#elif defined(_M_ARM64)
    machineType = IMAGE_FILE_MACHINE_ARM64;
    frame.AddrPC.Offset = context->Pc;
    frame.AddrFrame.Offset = context->Fp;
    frame.AddrStack.Offset = context->Sp;
#else
    frame.AddrPC.Offset = context->Eip;
    frame.AddrFrame.Offset = context->Ebp;
    frame.AddrStack.Offset = context->Esp;
#endif
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Mode = AddrModeFlat;

    HANDLE process = GetCurrentProcess();
    HANDLE thread = GetCurrentThread();
    for (int i = 0; i < 64; ++i) {
        if (!StackWalk64(machineType, process, thread, &frame, context, nullptr,
                SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
            break;
        if (0 == frame.AddrPC.Offset)
            break;
        writeAddress(frame.AddrPC.Offset, i);
        if (frame.AddrReturn.Offset == frame.AddrPC.Offset)
            break;
    }
}

void writeModules()
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (INVALID_HANDLE_VALUE == snapshot)
        return;
    MODULEENTRY32W moduleEntry;
    std::memset(&moduleEntry, 0, sizeof(moduleEntry));
    moduleEntry.dwSize = sizeof(moduleEntry);
    if (Module32FirstW(snapshot, &moduleEntry)) {
        do {
            char moduleName[512];
            wideToUtf8(moduleEntry.szModule, moduleName, sizeof(moduleName));
            writeFormat("  0x%08llx %s\n",
                static_cast<unsigned long long>(reinterpret_cast<DWORD64>(moduleEntry.modBaseAddr)), moduleName);
        } while (Module32NextW(snapshot, &moduleEntry));
    }
    CloseHandle(snapshot);
}

void writeMinidump(EXCEPTION_POINTERS* exceptionInfo)
{
    wchar_t dumpPath[MAX_PATH];
    buildReportPath(dumpPath, MAX_PATH, L"crash.dmp");
    if (L'\0' == dumpPath[0])
        return;
    HANDLE dumpFile = CreateFileW(dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (INVALID_HANDLE_VALUE == dumpFile)
        return;
    MINIDUMP_EXCEPTION_INFORMATION dumpInfo;
    dumpInfo.ThreadId = GetCurrentThreadId();
    dumpInfo.ExceptionPointers = exceptionInfo;
    dumpInfo.ClientPointers = FALSE;
    MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dumpFile,
        MiniDumpNormal, nullptr != exceptionInfo ? &dumpInfo : nullptr, nullptr, nullptr);
    CloseHandle(dumpFile);
}

void writeCrashReport(EXCEPTION_POINTERS* exceptionInfo, const char* reason)
{
    if (g_writingReport)
        return;
    g_writingReport = true;

    wchar_t logPath[MAX_PATH];
    buildReportPath(logPath, MAX_PATH, L"crash.log");
    if (L'\0' == logPath[0])
        return;

    g_logHandle = CreateFileW(logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL, nullptr);
    if (INVALID_HANDLE_VALUE == g_logHandle)
        return;

    const DWORD bytesWritten = 0;
    (void)bytesWritten;

    SYSTEMTIME now;
    GetLocalTime(&now);

    writeText("==================== Dust3D crash report ====================\n");
    writeFormat("time: %04u-%02u-%02u %02u:%02u:%02u\n", now.wYear, now.wMonth, now.wDay,
        now.wHour, now.wMinute, now.wSecond);
    writeFormat("reason: %s\n", reason);

    DWORD code = 0;
    DWORD64 faultAddress = 0;
    CONTEXT* context = nullptr;
    if (nullptr != exceptionInfo) {
        if (nullptr != exceptionInfo->ExceptionRecord) {
            code = exceptionInfo->ExceptionRecord->ExceptionCode;
            faultAddress = reinterpret_cast<DWORD64>(exceptionInfo->ExceptionRecord->ExceptionAddress);
            if (EXCEPTION_ACCESS_VIOLATION == code && exceptionInfo->ExceptionRecord->NumberParameters >= 2) {
                const ULONG_PTR accessType = exceptionInfo->ExceptionRecord->ExceptionInformation[0];
                const DWORD64 accessAddress = static_cast<DWORD64>(exceptionInfo->ExceptionRecord->ExceptionInformation[1]);
                writeFormat("access violation: %s 0x%08llx\n",
                    0 == accessType ? "read" : (1 == accessType ? "write" : "execute"),
                    static_cast<unsigned long long>(accessAddress));
            }
        }
        context = exceptionInfo->ContextRecord;
    }
    writeFormat("exception: 0x%08lx (%s)\n", static_cast<unsigned long>(code), exceptionCodeName(code));
    writeFormat("fault address: 0x%08llx\n", static_cast<unsigned long long>(faultAddress));
    if (0 != faultAddress)
        writeAddress(faultAddress, 0);

    writeText("stack:\n");
    writeStackTrace(context);
    writeText("modules:\n");
    writeModules();
    writeText("=============================================================\n");

    CloseHandle(g_logHandle);
    g_logHandle = INVALID_HANDLE_VALUE;

    writeMinidump(exceptionInfo);
}

LONG WINAPI onUnhandledException(EXCEPTION_POINTERS* exceptionInfo)
{
    writeCrashReport(exceptionInfo, "unhandled exception");
    return EXCEPTION_EXECUTE_HANDLER;
}

void onTerminate()
{
    writeCrashReport(nullptr, "std::terminate");
    _exit(3);
}

void onAbortSignal(int)
{
    writeCrashReport(nullptr, "SIGABRT");
    signal(SIGABRT, SIG_DFL);
    raise(SIGABRT);
}

} // namespace

void installCrashHandler()
{
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    SymInitializeW(GetCurrentProcess(), nullptr, TRUE);
    SetUnhandledExceptionFilter(onUnhandledException);
    std::set_terminate(onTerminate);
    signal(SIGABRT, onAbortSignal);
}

#else

void installCrashHandler()
{
}

#endif
