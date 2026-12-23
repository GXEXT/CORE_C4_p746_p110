#include "StdAfx.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <intrin.h>

#pragma intrinsic(_ReturnAddress)

// ============================================================================
// GX Async Execution Queue Spy
// Diagnostico para sub_4010F0 / ThreadSafeLibrary.h AsyncExecution
//
// Objetivo:
// - Detectar que callsite esta llenando la cola Async Execution Queue[600].
// - No usa CLog::Add para evitar recursion con CLogSocket__Send.
// - Escribe directo a GX_AsyncQueueStats.log.
// - Auto-patchea todos los CALL directos a sub_4010F0 dentro del .text del exe.
//
// Funcion original:
// IDA VA: 0x4010F0
// ImageBase normal L2Server: 0x400000
// RVA: 0x10F0
// ============================================================================

typedef USHORT (WINAPI *GX_RtlCaptureStackBackTraceFn)(
    ULONG FramesToSkip,
    ULONG FramesToCapture,
    PVOID* BackTrace,
    PULONG BackTraceHash
);

static USHORT GX_CaptureStackBackTrace(
    ULONG FramesToSkip,
    ULONG FramesToCapture,
    PVOID* BackTrace,
    PULONG BackTraceHash)
{
    static GX_RtlCaptureStackBackTraceFn fn = 0;
    static BOOL searched = FALSE;

    if (!searched)
    {
        searched = TRUE;

        HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
        if (hKernel32)
        {
            fn = (GX_RtlCaptureStackBackTraceFn)GetProcAddress(
                hKernel32,
                "RtlCaptureStackBackTrace"
            );
        }

        if (!fn)
        {
            HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
            if (hNtdll)
            {
                fn = (GX_RtlCaptureStackBackTraceFn)GetProcAddress(
                    hNtdll,
                    "RtlCaptureStackBackTrace"
                );
            }
        }
    }

    if (!fn)
        return 0;

    return fn(
        FramesToSkip,
        FramesToCapture,
        BackTrace,
        BackTraceHash
    );
}

typedef void (__fastcall *GX_AsyncCallback)(__int64, __int64);

typedef __int64 (__fastcall *GX_AsyncExecFn)(
    __int64 a1,
    __int64 a2,
    GX_AsyncCallback a3,
    __int64 a4
);

// sub_4010F0 = 0x4010F0 con ImageBase 0x400000.
#define GX_ASYNC_EXEC_RVA              0x10F0

#define GX_ASYNC_STAT_COUNT            512
#define GX_ASYNC_HIGH_MARGIN           64
#define GX_ASYNC_RISK_MARGIN           16
#define GX_ASYNC_DUMP_INTERVAL_MS      5000
#define GX_ASYNC_RISK_STACK_MS         1000

// Seguridad para auto-scan.
// Segun tus XREF deberian ser ~15 llamadas directas.
// Si aparecen muchisimas, abortamos para no parchear basura.
#define GX_ASYNC_MAX_AUTOPATCH_CALLS   64

static GX_AsyncExecFn g_GXAsyncOrig = 0;

static volatile LONG g_GXAsyncInstalled = 0;
static volatile LONG g_GXAsyncDumpLock = 0;
static volatile LONG g_GXAsyncRiskLogLock = 0;

static DWORD g_GXAsyncLastDumpTick = 0;
static DWORD g_GXAsyncLastRiskStackTick = 0;

struct GX_ASYNC_STAT
{
    volatile LONG used;       // 0 libre, -1 inicializando, 1 usado

    void* callerRet;          // direccion despues del CALL
    void* callsite;           // callerRet - 5
    void* callback;           // a3
    __int64 queue;            // a1

    volatile LONG count;
    volatile LONG highCount;
    volatile LONG riskCount;
    volatile LONG failCount;

    volatile LONG maxPending;
    volatile LONG lastPending;
    volatile LONG lastQueueSize;
};

struct GX_ASYNC_DUMP_ITEM
{
    void* callerRet;
    void* callsite;
    void* callback;
    __int64 queue;

    LONG count;
    LONG highCount;
    LONG riskCount;
    LONG failCount;

    LONG maxPending;
    LONG lastPending;
    LONG lastQueueSize;
};

static GX_ASYNC_STAT g_GXAsyncStats[GX_ASYNC_STAT_COUNT];

// ============================================================================
// Archivo directo
// ============================================================================

static void GX_AsyncFileWrite(const char* text)
{
    if (!text)
        return;

    HANDLE hFile = CreateFileA(
        "GX_AsyncQueueStats.log",
        FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        0,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        0
    );

    if (hFile == INVALID_HANDLE_VALUE)
        return;

    DWORD written = 0;
    WriteFile(hFile, text, (DWORD)strlen(text), &written, 0);
    CloseHandle(hFile);
}

static void GX_AsyncFilePrintf(const char* fmt, ...)
{
    char buffer[2048];

    va_list va;
    va_start(va, fmt);

#if _MSC_VER >= 1400
    vsprintf_s(buffer, sizeof(buffer), fmt, va);
#else
    _vsnprintf(buffer, sizeof(buffer) - 1, fmt, va);
    buffer[sizeof(buffer) - 1] = 0;
#endif

    va_end(va);

    GX_AsyncFileWrite(buffer);
}

static void GX_AsyncWriteHeader(const char* title)
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    GX_AsyncFilePrintf(
        "\r\n========== %s %04d-%02d-%02d %02d:%02d:%02d.%03d ==========\r\n",
        title,
        st.wYear,
        st.wMonth,
        st.wDay,
        st.wHour,
        st.wMinute,
        st.wSecond,
        st.wMilliseconds
    );
}

// ============================================================================
// Helpers
// ============================================================================

static void GX_AsyncSetMax(volatile LONG* dst, LONG value)
{
    LONG oldValue = 0;

    for (;;)
    {
        oldValue = *dst;

        if (value <= oldValue)
            return;

        if (InterlockedCompareExchange(dst, value, oldValue) == oldValue)
            return;
    }
}

static int GX_AsyncHash(void* callerRet, void* callback, __int64 queue)
{
    UINT_PTR x = (UINT_PTR)callerRet;

    x ^= ((UINT_PTR)callback >> 4);
    x ^= ((UINT_PTR)queue >> 6);
    x ^= (x >> 16);
    x ^= (x >> 7);

    return (int)(x % GX_ASYNC_STAT_COUNT);
}

static GX_ASYNC_STAT* GX_AsyncStatAdd(
    void* callerRet,
    void* callback,
    __int64 queue,
    LONG pending,
    LONG queueSize)
{
    if (!callerRet)
        return 0;

    void* callsite = (void*)((UINT_PTR)callerRet - 5);

    int h = GX_AsyncHash(callerRet, callback, queue);

    for (int i = 0; i < 32; i++)
    {
        int idx = (h + i) % GX_ASYNC_STAT_COUNT;
        GX_ASYNC_STAT* s = &g_GXAsyncStats[idx];

        if (s->used == 1)
        {
            if (s->callerRet == callerRet && s->callback == callback && s->queue == queue)
            {
                InterlockedIncrement(&s->count);

                if (queueSize > 0 && pending >= queueSize - GX_ASYNC_HIGH_MARGIN)
                    InterlockedIncrement(&s->highCount);

                if (queueSize > 0 && pending >= queueSize - GX_ASYNC_RISK_MARGIN)
                    InterlockedIncrement(&s->riskCount);

                InterlockedExchange(&s->lastPending, pending);
                InterlockedExchange(&s->lastQueueSize, queueSize);
                GX_AsyncSetMax(&s->maxPending, pending);

                return s;
            }
        }
        else if (s->used == 0)
        {
            if (InterlockedCompareExchange(&s->used, -1, 0) == 0)
            {
                s->callerRet = callerRet;
                s->callsite = callsite;
                s->callback = callback;
                s->queue = queue;

                s->count = 1;
                s->highCount = 0;
                s->riskCount = 0;
                s->failCount = 0;

                s->maxPending = pending;
                s->lastPending = pending;
                s->lastQueueSize = queueSize;

                InterlockedExchange(&s->used, 1);
                return s;
            }
        }
    }

    return 0;
}

static int __cdecl GX_AsyncDumpCompare(const void* a, const void* b)
{
    const GX_ASYNC_DUMP_ITEM* A = (const GX_ASYNC_DUMP_ITEM*)a;
    const GX_ASYNC_DUMP_ITEM* B = (const GX_ASYNC_DUMP_ITEM*)b;

    if (A->failCount != B->failCount)
        return (B->failCount - A->failCount);

    if (A->riskCount != B->riskCount)
        return (B->riskCount - A->riskCount);

    if (A->highCount != B->highCount)
        return (B->highCount - A->highCount);

    if (A->maxPending != B->maxPending)
        return (B->maxPending - A->maxPending);

    return (B->count - A->count);
}

// ============================================================================
// Dump de stats cada 5 segundos
// ============================================================================

static void GX_AsyncDumpStats()
{
    if (InterlockedCompareExchange(&g_GXAsyncDumpLock, 1, 0) != 0)
        return;

    GX_ASYNC_DUMP_ITEM items[GX_ASYNC_STAT_COUNT];
    int itemCount = 0;

    ZeroMemory(items, sizeof(items));

    for (int i = 0; i < GX_ASYNC_STAT_COUNT; i++)
    {
        GX_ASYNC_STAT* s = &g_GXAsyncStats[i];

        if (s->used != 1)
            continue;

        LONG count = InterlockedExchange(&s->count, 0);
        LONG high = InterlockedExchange(&s->highCount, 0);
        LONG risk = InterlockedExchange(&s->riskCount, 0);
        LONG fail = InterlockedExchange(&s->failCount, 0);
        LONG maxPending = InterlockedExchange(&s->maxPending, 0);

        if (count <= 0 && high <= 0 && risk <= 0 && fail <= 0)
            continue;

        GX_ASYNC_DUMP_ITEM* it = &items[itemCount++];

        it->callerRet = s->callerRet;
        it->callsite = s->callsite;
        it->callback = s->callback;
        it->queue = s->queue;

        it->count = count;
        it->highCount = high;
        it->riskCount = risk;
        it->failCount = fail;

        it->maxPending = maxPending;
        it->lastPending = s->lastPending;
        it->lastQueueSize = s->lastQueueSize;

        if (itemCount >= GX_ASYNC_STAT_COUNT)
            break;
    }

    if (itemCount > 1)
        qsort(items, itemCount, sizeof(GX_ASYNC_DUMP_ITEM), GX_AsyncDumpCompare);

    GX_AsyncWriteHeader("GX Async Queue Stats");

    GX_AsyncFileWrite(
        "Orden: fail desc, risk desc, high desc, maxPending desc, count desc\r\n"
        "callsite = direccion exacta del CALL sub_4010F0. Buscar en IDA con G.\r\n"
        "ret      = direccion despues del CALL.\r\n"
        "cb       = callback encolado.\r\n\r\n"
    );

    for (int i = 0; i < itemCount; i++)
    {
        GX_ASYNC_DUMP_ITEM* it = &items[i];

        GX_AsyncFilePrintf(
            "[GXAsyncQ] q=%p callsite=%p ret=%p cb=%p "
            "count=%ld high=%ld risk=%ld fail=%ld "
            "maxPending=%ld last=%ld/%ld\r\n",
            (void*)it->queue,
            it->callsite,
            it->callerRet,
            it->callback,
            it->count,
            it->highCount,
            it->riskCount,
            it->failCount,
            it->maxPending,
            it->lastPending,
            it->lastQueueSize
        );
    }

    GX_AsyncFileWrite("========== END GX Async Queue Stats ==========\r\n");

    InterlockedExchange(&g_GXAsyncDumpLock, 0);
}

// ============================================================================
// Snapshot de stack cuando la cola esta al limite
// ============================================================================

static void GX_AsyncRiskStackLog(
    void* callerRet,
    void* callback,
    __int64 queue,
    LONG pending,
    LONG queueSize)
{
    DWORD now = GetTickCount();

    if (now - g_GXAsyncLastRiskStackTick < GX_ASYNC_RISK_STACK_MS)
        return;

    if (InterlockedCompareExchange(&g_GXAsyncRiskLogLock, 1, 0) != 0)
        return;

    now = GetTickCount();

    if (now - g_GXAsyncLastRiskStackTick >= GX_ASYNC_RISK_STACK_MS)
    {
        g_GXAsyncLastRiskStackTick = now;

        void* stack[24];
        USHORT frames = GX_CaptureStackBackTrace(0, 24, stack, 0);

        GX_AsyncWriteHeader("GX Async Queue RISK STACK");

        GX_AsyncFilePrintf(
            "[GXAsyncRisk] q=%p pending=%ld/%ld callsite=%p ret=%p cb=%p frames=%hu\r\n",
            (void*)queue,
            pending,
            queueSize,
            (void*)((UINT_PTR)callerRet - 5),
            callerRet,
            callback,
            frames
        );

        for (USHORT i = 0; i < frames; i++)
        {
            GX_AsyncFilePrintf("  stack[%02hu]=%p\r\n", i, stack[i]);
        }

        GX_AsyncFileWrite("========== END GX Async Queue RISK STACK ==========\r\n");
    }

    InterlockedExchange(&g_GXAsyncRiskLogLock, 0);
}

// ============================================================================
// Wrapper del sub_4010F0
// ============================================================================

__int64 __fastcall GX_AsyncExecSpy(
    __int64 a1,
    __int64 a2,
    GX_AsyncCallback a3,
    __int64 a4)
{
    void* callerRet = _ReturnAddress();

    LONG pending = 0;
    LONG queueSize = 0;

    if (a1)
    {
        // Segun ASM:
        // [a1+0x08] pendingCount
        // [a1+0x14] queueSize
        pending = *(LONG*)(a1 + 0x08);
        queueSize = *(LONG*)(a1 + 0x14);
    }

    GX_ASYNC_STAT* stat = GX_AsyncStatAdd(
        callerRet,
        (void*)a3,
        a1,
        pending,
        queueSize
    );

    if (queueSize > 0 && pending >= queueSize - GX_ASYNC_RISK_MARGIN)
    {
        GX_AsyncRiskStackLog(
            callerRet,
            (void*)a3,
            a1,
            pending,
            queueSize
        );
    }

    DWORD now = GetTickCount();

    if (now - g_GXAsyncLastDumpTick >= GX_ASYNC_DUMP_INTERVAL_MS)
    {
        g_GXAsyncLastDumpTick = now;
        GX_AsyncDumpStats();
    }

    __int64 result = 0;

    if (g_GXAsyncOrig)
    {
        result = g_GXAsyncOrig(a1, a2, a3, a4);
    }
    else
    {
        // No deberia pasar nunca.
        result = 0xFFFFFFFFi64;
    }

    if (result == 0xFFFFFFFFi64)
    {
        if (stat)
            InterlockedIncrement(&stat->failCount);
    }

    return result;
}

// ============================================================================
// PE scan / patch CALL rel32
// ============================================================================

static BOOL GX_IsRel32Reachable(void* srcCall, void* dstFunc)
{
    INT_PTR diff = (INT_PTR)((BYTE*)dstFunc - ((BYTE*)srcCall + 5));

    if (diff < (INT_PTR)0xFFFFFFFF80000000i64)
        return FALSE;

    if (diff > (INT_PTR)0x000000007FFFFFFFi64)
        return FALSE;

    return TRUE;
}

static BOOL GX_WriteCallRel32(void* callAddr, void* newFunc)
{
    BYTE* p = (BYTE*)callAddr;

    if (!p || !newFunc)
        return FALSE;

    if (p[0] != 0xE8)
        return FALSE;

    if (!GX_IsRel32Reachable(callAddr, newFunc))
    {
        GX_AsyncFilePrintf(
            "[GXAsyncInstall] ERROR: newFunc too far for rel32 call. call=%p newFunc=%p\r\n",
            callAddr,
            newFunc
        );
        return FALSE;
    }

    DWORD oldProtect = 0;

    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &oldProtect))
        return FALSE;

    INT_PTR diff = (INT_PTR)((BYTE*)newFunc - (p + 5));
    LONG rel = (LONG)diff;

    p[0] = 0xE8;
    *(LONG*)(p + 1) = rel;

    DWORD temp = 0;
    VirtualProtect(p, 5, oldProtect, &temp);
    FlushInstructionCache(GetCurrentProcess(), p, 5);

    return TRUE;
}

static int GX_CountDirectCallsToTarget(BYTE* start, DWORD size, BYTE* target)
{
    int count = 0;

    if (!start || !target || size < 5)
        return 0;

    BYTE* end = start + size - 5;

    for (BYTE* p = start; p <= end; p++)
    {
        if (p[0] != 0xE8)
            continue;

        LONG rel = *(LONG*)(p + 1);
        BYTE* callTarget = p + 5 + rel;

        if (callTarget == target)
            count++;
    }

    return count;
}

static int GX_PatchDirectCallsToTarget(BYTE* start, DWORD size, BYTE* target, void* newFunc)
{
    int patched = 0;
    int failed = 0;

    if (!start || !target || !newFunc || size < 5)
        return 0;

    BYTE* end = start + size - 5;

    for (BYTE* p = start; p <= end; p++)
    {
        if (p[0] != 0xE8)
            continue;

        LONG rel = *(LONG*)(p + 1);
        BYTE* callTarget = p + 5 + rel;

        if (callTarget != target)
            continue;

        if (GX_WriteCallRel32(p, newFunc))
        {
            patched++;

            GX_AsyncFilePrintf(
                "[GXAsyncInstall] patched callsite=%p oldTarget=%p newTarget=%p\r\n",
                p,
                target,
                newFunc
            );
        }
        else
        {
            failed++;

            GX_AsyncFilePrintf(
                "[GXAsyncInstall] FAILED callsite=%p oldTarget=%p newTarget=%p\r\n",
                p,
                target,
                newFunc
            );
        }
    }

    GX_AsyncFilePrintf(
        "[GXAsyncInstall] patch result patched=%d failed=%d\r\n",
        patched,
        failed
    );

    return patched;
}

static BOOL GX_IsCodeSection(PIMAGE_SECTION_HEADER sec)
{
    if (!sec)
        return FALSE;

    if (sec->Characteristics & IMAGE_SCN_CNT_CODE)
        return TRUE;

    if (sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)
        return TRUE;

    return FALSE;
}

static int GX_AutoPatchAsyncExec()
{
    HMODULE hExe = GetModuleHandleW(NULL);

    if (!hExe)
        return 0;

    BYTE* base = (BYTE*)hExe;

    PIMAGE_DOS_HEADER dos = (PIMAGE_DOS_HEADER)base;

    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        return 0;

    PIMAGE_NT_HEADERS64 nt = (PIMAGE_NT_HEADERS64)(base + dos->e_lfanew);

    if (nt->Signature != IMAGE_NT_SIGNATURE)
        return 0;

    BYTE* asyncOriginal = base + GX_ASYNC_EXEC_RVA;
    g_GXAsyncOrig = (GX_AsyncExecFn)asyncOriginal;

    GX_AsyncWriteHeader("GX Async Queue Spy Install");

    GX_AsyncFilePrintf(
        "[GXAsyncInstall] exeBase=%p asyncOriginal=%p asyncRva=0x%X spy=%p\r\n",
        base,
        asyncOriginal,
        GX_ASYNC_EXEC_RVA,
        GX_AsyncExecSpy
    );

    PIMAGE_SECTION_HEADER sec = IMAGE_FIRST_SECTION(nt);

    int totalFound = 0;

    for (UINT i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        if (!GX_IsCodeSection(&sec[i]))
            continue;

        BYTE* sectionStart = base + sec[i].VirtualAddress;
        DWORD sectionSize = sec[i].Misc.VirtualSize;

        int found = GX_CountDirectCallsToTarget(sectionStart, sectionSize, asyncOriginal);
        totalFound += found;

        GX_AsyncFilePrintf(
            "[GXAsyncInstall] section[%u] VA=%p size=0x%X foundCalls=%d\r\n",
            i,
            sectionStart,
            sectionSize,
            found
        );
    }

    GX_AsyncFilePrintf("[GXAsyncInstall] total direct calls found=%d\r\n", totalFound);

    if (totalFound <= 0)
    {
        GX_AsyncFileWrite("[GXAsyncInstall] ERROR: no calls found. Nothing patched.\r\n");
        return 0;
    }

    if (totalFound > GX_ASYNC_MAX_AUTOPATCH_CALLS)
    {
        GX_AsyncFilePrintf(
            "[GXAsyncInstall] ERROR: too many calls found=%d max=%d. Abort for safety.\r\n",
            totalFound,
            GX_ASYNC_MAX_AUTOPATCH_CALLS
        );
        return 0;
    }

    int totalPatched = 0;

    for (UINT i = 0; i < nt->FileHeader.NumberOfSections; i++)
    {
        if (!GX_IsCodeSection(&sec[i]))
            continue;

        BYTE* sectionStart = base + sec[i].VirtualAddress;
        DWORD sectionSize = sec[i].Misc.VirtualSize;

        totalPatched += GX_PatchDirectCallsToTarget(
            sectionStart,
            sectionSize,
            asyncOriginal,
            (void*)GX_AsyncExecSpy
        );
    }

    GX_AsyncFilePrintf("[GXAsyncInstall] total patched=%d\r\n", totalPatched);
    GX_AsyncFileWrite("========== END GX Async Queue Spy Install ==========\r\n");

    return totalPatched;
}

// ============================================================================
// Funcion publica para llamar desde Init()
// ============================================================================

void GX_InstallAsyncExecSpy()
{
    if (InterlockedCompareExchange(&g_GXAsyncInstalled, 1, 0) != 0)
        return;

    int patched = GX_AutoPatchAsyncExec();

    if (patched <= 0)
    {
        InterlockedExchange(&g_GXAsyncInstalled, 0);

        GX_AsyncWriteHeader("GX Async Queue Spy Install Failed");
        GX_AsyncFileWrite(
            "[GXAsyncInstall] No se pudo instalar el spy.\r\n"
            "Revisar si GX_ASYNC_EXEC_RVA corresponde realmente a sub_4010F0.\r\n"
            "Para tu dump actual deberia ser RVA 0x10F0.\r\n"
            "========== END GX Async Queue Spy Install Failed ==========\r\n"
        );
    }
}