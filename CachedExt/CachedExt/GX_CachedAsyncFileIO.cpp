#include "GX_CachedAsyncFileIO.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <intrin.h>

#pragma intrinsic(_ReturnAddress)

typedef BOOL (WINAPI *GX_WRITEFILE)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);

struct GX_ASYNC_WRITE
{
    HANDLE hFile;
    DWORD bytes;
    DWORD enqueueTick;
    const char* source;
    BYTE data[1];
};

static volatile LONG g_enabled = 1;
static volatile LONG g_runtimeReady = 0;
static volatile LONG g_startState = 0;
static volatile LONG g_queued = 0;
static volatile LONG g_dropped = 0;
static volatile LONG g_writeFail = 0;
static volatile LONG g_slowWrites = 0;
static volatile LONG g_peak = 0;
static volatile LONG g_maxWriteMs = 0;
static volatile LONG g_totalWritten = 0;

static DWORD g_capacity = 8192;
static DWORD g_maxWriteBytes = 65536;
static DWORD g_slowWriteMs = 50;
static BOOL g_telemetry = TRUE;

static CRITICAL_SECTION g_queueLock;
static GX_ASYNC_WRITE** g_queue = 0;
static DWORD g_head = 0;
static DWORD g_tail = 0;
static DWORD g_count = 0;
static HANDLE g_event = 0;
static HANDLE g_thread = 0;
static HANDLE g_telemetryFile = INVALID_HANDLE_VALUE;
static GX_WRITEFILE g_originalCachedWriteFile = 0;

// VC++ 2005 compatibility: some projects target an old _WIN32_WINNT and
// windows.h therefore does not declare TryEnterCriticalSection. Resolve it
// dynamically so we keep the enqueue path fail-open/non-blocking without
// changing the project-wide Windows target macros.
typedef BOOL (WINAPI *GX_TRYENTERCRITICALSECTION)(LPCRITICAL_SECTION);

static BOOL GX_TryEnterCriticalSectionCompat(LPCRITICAL_SECTION cs)
{
    static GX_TRYENTERCRITICALSECTION fn = 0;
    static volatile LONG resolved = 0;

    if(InterlockedCompareExchange(&resolved, 1, 0) == 0)
    {
        HMODULE hKernel = GetModuleHandleW(L"kernel32.dll");
        if(hKernel)
            fn = (GX_TRYENTERCRITICALSECTION)GetProcAddress(hKernel, "TryEnterCriticalSection");
        InterlockedExchange(&resolved, 2);
    }
    else
    {
        while(resolved == 1)
            Sleep(0);
    }

    if(fn)
        return fn(cs);

    // Extremely old Windows fallback. The queue lock is held only for a few
    // memory operations and never across WriteFile(), so this cannot inherit
    // a disk stall from the async writer.
    EnterCriticalSection(cs);
    return TRUE;
}

static void GX_UpdateMax(volatile LONG* target, LONG value)
{
    LONG oldValue = *target;
    while(value > oldValue)
    {
        LONG prev = InterlockedCompareExchange(target, value, oldValue);
        if(prev == oldValue)
            return;
        oldValue = prev;
    }
}

static void GX_TelemetryRaw(const char* text)
{
    if(!g_telemetry || !text)
        return;

    if(g_telemetryFile == INVALID_HANDLE_VALUE)
    {
        CreateDirectoryW(L"ExtLog", 0);
        g_telemetryFile = CreateFileW(L"ExtLog\\GX_CachedAsyncFileIO.log", GENERIC_WRITE,
            FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
        if(g_telemetryFile != INVALID_HANDLE_VALUE)
            SetFilePointer(g_telemetryFile, 0, 0, FILE_END);
    }

    if(g_telemetryFile != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile(g_telemetryFile, text, (DWORD)strlen(text), &written, 0);
    }
}

static void GX_Telemetry(const char* format, ...)
{
    if(!g_telemetry)
        return;

    char msg[1024];
    char finalMsg[1200];
    SYSTEMTIME st;
    va_list va;
    ZeroMemory(msg, sizeof(msg));
    ZeroMemory(finalMsg, sizeof(finalMsg));

    va_start(va, format);
    _vsnprintf_s(msg, sizeof(msg), _TRUNCATE, format, va);
    va_end(va);

    GetLocalTime(&st);
    _snprintf_s(finalMsg, sizeof(finalMsg), _TRUNCATE,
        "[%04u-%02u-%02u %02u:%02u:%02u.%03u] %s\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, msg);
    GX_TelemetryRaw(finalMsg);
}

static GX_ASYNC_WRITE* GX_Pop()
{
    GX_ASYNC_WRITE* item = 0;
    EnterCriticalSection(&g_queueLock);
    if(g_count > 0)
    {
        item = g_queue[g_head];
        g_queue[g_head] = 0;
        g_head++;
        if(g_head >= g_capacity) g_head = 0;
        g_count--;
        InterlockedExchange(&g_queued, (LONG)g_count);
    }
    LeaveCriticalSection(&g_queueLock);
    return item;
}

static DWORD WINAPI GX_Worker(LPVOID)
{
    GX_Telemetry("started capacity=%lu max_write=%lu slow_ms=%lu", g_capacity, g_maxWriteBytes, g_slowWriteMs);
    for(;;)
    {
        WaitForSingleObject(g_event, INFINITE);
        for(;;)
        {
            GX_ASYNC_WRITE* item = GX_Pop();
            if(!item) break;

            DWORD written = 0;
            DWORD begin = GetTickCount();
            BOOL ok = WriteFile(item->hFile, item->data, item->bytes, &written, 0);
            DWORD elapsed = GetTickCount() - begin;

            if(!ok || written != item->bytes)
                InterlockedIncrement(&g_writeFail);
            else
                InterlockedIncrement(&g_totalWritten);

            if(elapsed >= g_slowWriteMs)
            {
                InterlockedIncrement(&g_slowWrites);
                GX_UpdateMax(&g_maxWriteMs, (LONG)elapsed);
                GX_Telemetry("SLOW source=%s bytes=%lu elapsed_ms=%lu queued=%ld dropped=%ld write_fail=%ld max_ms=%ld",
                    item->source ? item->source : "unknown", item->bytes, elapsed,
                    g_queued, g_dropped, g_writeFail, g_maxWriteMs);
            }

            CloseHandle(item->hFile);
            HeapFree(GetProcessHeap(), 0, item);
        }
    }
}

static BOOL GX_EnsureStarted()
{
    if(g_startState == 2) return TRUE;

    if(InterlockedCompareExchange(&g_startState, 1, 0) == 0)
    {
        g_queue = (GX_ASYNC_WRITE**)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
            sizeof(GX_ASYNC_WRITE*) * g_capacity);
        if(!g_queue)
        {
            InterlockedExchange(&g_startState, 0);
            return FALSE;
        }

        InitializeCriticalSection(&g_queueLock);
        g_event = CreateEventW(0, FALSE, FALSE, 0);
        if(!g_event)
        {
            DeleteCriticalSection(&g_queueLock);
            HeapFree(GetProcessHeap(), 0, g_queue);
            g_queue = 0;
            InterlockedExchange(&g_startState, 0);
            return FALSE;
        }

        g_thread = CreateThread(0, 0, GX_Worker, 0, 0, 0);
        if(!g_thread)
        {
            CloseHandle(g_event);
            g_event = 0;
            DeleteCriticalSection(&g_queueLock);
            HeapFree(GetProcessHeap(), 0, g_queue);
            g_queue = 0;
            InterlockedExchange(&g_startState, 0);
            return FALSE;
        }

        SetThreadPriority(g_thread, THREAD_PRIORITY_BELOW_NORMAL);
        InterlockedExchange(&g_startState, 2);
        return TRUE;
    }

    return (g_startState == 2);
}

void GXAsyncFileIO_ConfigureFromIni(const WCHAR* iniFile)
{
    if(!iniFile) return;

    g_enabled = GetPrivateProfileIntW(L"AsyncFileIO", L"Enabled", 1, iniFile) ? 1 : 0;
    g_capacity = GetPrivateProfileIntW(L"AsyncFileIO", L"QueueCapacity", 8192, iniFile);
    g_maxWriteBytes = GetPrivateProfileIntW(L"AsyncFileIO", L"MaxWriteBytes", 65536, iniFile);
    g_slowWriteMs = GetPrivateProfileIntW(L"AsyncFileIO", L"SlowWriteMs", 50, iniFile);
    g_telemetry = GetPrivateProfileIntW(L"AsyncFileIO", L"Telemetry", 1, iniFile) ? TRUE : FALSE;

    if(g_capacity < 256) g_capacity = 256;
    if(g_capacity > 65536) g_capacity = 65536;
    if(g_maxWriteBytes < 4096) g_maxWriteBytes = 4096;
    if(g_maxWriteBytes > 1024 * 1024) g_maxWriteBytes = 1024 * 1024;
    if(g_slowWriteMs < 1) g_slowWriteMs = 1;
}

void GXAsyncFileIO_SetRuntimeReady()
{
    InterlockedExchange(&g_runtimeReady, 1);
}

BOOL GXAsyncFileIO_ShouldIntercept()
{
    return (g_enabled && g_runtimeReady) ? TRUE : FALSE;
}

BOOL GXAsyncFileIO_Enqueue(HANDLE hFile, const void* buffer, DWORD bytes, const char* source)
{
    if(!GXAsyncFileIO_ShouldIntercept()) return FALSE;

    if(hFile == INVALID_HANDLE_VALUE || !buffer || bytes == 0 || bytes > g_maxWriteBytes)
    {
        InterlockedIncrement(&g_dropped);
        return FALSE;
    }

    if(!GX_EnsureStarted())
    {
        InterlockedIncrement(&g_dropped);
        return FALSE;
    }

    HANDLE dupHandle = INVALID_HANDLE_VALUE;
    if(!DuplicateHandle(GetCurrentProcess(), hFile, GetCurrentProcess(), &dupHandle,
        0, FALSE, DUPLICATE_SAME_ACCESS))
    {
        InterlockedIncrement(&g_dropped);
        return FALSE;
    }

    SIZE_T allocSize = sizeof(GX_ASYNC_WRITE) + bytes;
    GX_ASYNC_WRITE* item = (GX_ASYNC_WRITE*)HeapAlloc(GetProcessHeap(), 0, allocSize);
    if(!item)
    {
        CloseHandle(dupHandle);
        InterlockedIncrement(&g_dropped);
        return FALSE;
    }

    item->hFile = dupHandle;
    item->bytes = bytes;
    item->enqueueTick = GetTickCount();
    item->source = source;
    memcpy(item->data, buffer, bytes);

    if(!GX_TryEnterCriticalSectionCompat(&g_queueLock))
    {
        CloseHandle(dupHandle);
        HeapFree(GetProcessHeap(), 0, item);
        InterlockedIncrement(&g_dropped);
        return FALSE;
    }

    if(g_count >= g_capacity)
    {
        LeaveCriticalSection(&g_queueLock);
        CloseHandle(dupHandle);
        HeapFree(GetProcessHeap(), 0, item);
        InterlockedIncrement(&g_dropped);
        return FALSE;
    }

    g_queue[g_tail] = item;
    g_tail++;
    if(g_tail >= g_capacity) g_tail = 0;
    g_count++;
    InterlockedExchange(&g_queued, (LONG)g_count);
    GX_UpdateMax(&g_peak, (LONG)g_count);
    LeaveCriticalSection(&g_queueLock);

    SetEvent(g_event);
    return TRUE;
}

static BOOL GX_IsNativeCLogCaller(void* returnAddress)
{
    BYTE* base = (BYTE*)GetModuleHandleW(0);
    BYTE* caller = (BYTE*)returnAddress;
    if(!base || !caller || caller < base) return FALSE;

    DWORD rva = (DWORD)(caller - base);
    return (rva >= 0x000464B0 && rva < 0x00047090) ? TRUE : FALSE;
}

static BOOL WINAPI GX_CachedWriteFileHook(HANDLE hFile, LPCVOID lpBuffer,
    DWORD nNumberOfBytesToWrite, LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped)
{
    void* caller = _ReturnAddress();
    if(GX_IsNativeCLogCaller(caller) && lpOverlapped == 0 && GXAsyncFileIO_ShouldIntercept())
    {
        GXAsyncFileIO_Enqueue(hFile, lpBuffer, nNumberOfBytesToWrite, "native-clog");
        if(lpNumberOfBytesWritten) *lpNumberOfBytesWritten = nNumberOfBytesToWrite;
        return TRUE;
    }

    if(g_originalCachedWriteFile)
        return g_originalCachedWriteFile(hFile, lpBuffer, nNumberOfBytesToWrite,
            lpNumberOfBytesWritten, lpOverlapped);

    return WriteFile(hFile, lpBuffer, nNumberOfBytesToWrite,
        lpNumberOfBytesWritten, lpOverlapped);
}

BOOL GXAsyncFileIO_InstallCachedWriteHook()
{
    BYTE* base = (BYTE*)GetModuleHandleW(0);
    if(!base) return FALSE;

    PIMAGE_DOS_HEADER dos = (PIMAGE_DOS_HEADER)base;
    if(dos->e_magic != IMAGE_DOS_SIGNATURE) return FALSE;

    PIMAGE_NT_HEADERS nt = (PIMAGE_NT_HEADERS)(base + dos->e_lfanew);
    if(nt->Signature != IMAGE_NT_SIGNATURE) return FALSE;

    DWORD importRva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if(!importRva) return FALSE;

    PIMAGE_IMPORT_DESCRIPTOR desc = (PIMAGE_IMPORT_DESCRIPTOR)(base + importRva);
    for(; desc->Name; ++desc)
    {
        PIMAGE_THUNK_DATA names = desc->OriginalFirstThunk ?
            (PIMAGE_THUNK_DATA)(base + desc->OriginalFirstThunk) : 0;
        PIMAGE_THUNK_DATA funcs = (PIMAGE_THUNK_DATA)(base + desc->FirstThunk);
        if(!names || !funcs) continue;

        for(; names->u1.AddressOfData; ++names, ++funcs)
        {
            if(IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            PIMAGE_IMPORT_BY_NAME ibn = (PIMAGE_IMPORT_BY_NAME)(base + names->u1.AddressOfData);
            if(strcmp((const char*)ibn->Name, "WriteFile") == 0)
            {
                DWORD oldProtect = 0;
                if(!VirtualProtect(&funcs->u1.Function, sizeof(funcs->u1.Function), PAGE_EXECUTE_READWRITE, &oldProtect))
                    return FALSE;

                g_originalCachedWriteFile = (GX_WRITEFILE)(ULONG_PTR)funcs->u1.Function;
                funcs->u1.Function = (ULONG_PTR)GX_CachedWriteFileHook;

                DWORD dummy = 0;
                VirtualProtect(&funcs->u1.Function, sizeof(funcs->u1.Function), oldProtect, &dummy);
                FlushInstructionCache(GetCurrentProcess(), &funcs->u1.Function, sizeof(funcs->u1.Function));
                return TRUE;
            }
        }
    }
    return FALSE;
}
