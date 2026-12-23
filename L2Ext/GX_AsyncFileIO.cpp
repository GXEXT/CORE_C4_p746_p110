#include "StdAfx.h"
#include "GX_AsyncFileIO.h"

CGXAsyncFileIO g_GXAsyncFileIO;

CGXAsyncFileIO::CGXAsyncFileIO()
	: m_requested(0), m_active(0), m_stop(0), m_startState(0),
	  m_capacity(8192), m_maxWriteBytes(65536), m_slowWriteMs(50),
	  m_telemetryEnabled(TRUE), m_queue(0), m_head(0), m_tail(0), m_count(0),
	  m_queueLockInitialized(FALSE), m_event(0), m_thread(0),
	  m_telemetryFile(INVALID_HANDLE_VALUE), m_queuedTotal(0),
	  m_droppedTotal(0), m_writtenTotal(0), m_writeFailTotal(0),
	  m_slowWriteTotal(0), m_duplicateFailTotal(0), m_allocFailTotal(0),
	  m_lockBusyDropTotal(0), m_peakDepth(0), m_maxWriteMs(0),
	  m_lastStatsTick(0), m_lastReportedDropped(0), m_lastReportedWriteFail(0)
{
}

CGXAsyncFileIO::~CGXAsyncFileIO()
{
	// L2Ext lives for the lifetime of L2Server. Do not wait for the worker from
	// DllMain/loader-lock teardown. The OS will reclaim handles on process exit.
	InterlockedExchange(&m_stop, 1);
	if(m_event)
		SetEvent(m_event);
}

void CGXAsyncFileIO::Configure(LPCTSTR configFile)
{
	if(!configFile)
		return;

	LONG enabled = GetPrivateProfileInt(_T("AsyncFileIO"), _T("Enabled"), 1, configFile) ? 1 : 0;
	DWORD capacity = GetPrivateProfileInt(_T("AsyncFileIO"), _T("QueueCapacity"), 8192, configFile);
	DWORD maxWrite = GetPrivateProfileInt(_T("AsyncFileIO"), _T("MaxWriteBytes"), 65536, configFile);
	DWORD slowMs = GetPrivateProfileInt(_T("AsyncFileIO"), _T("SlowWriteMs"), 50, configFile);
	BOOL telemetry = GetPrivateProfileInt(_T("AsyncFileIO"), _T("Telemetry"), 1, configFile) ? TRUE : FALSE;

	if(capacity < 1024)
		capacity = 1024;
	if(capacity > 32768)
		capacity = 32768;
	if(maxWrite < 1024)
		maxWrite = 1024;
	if(maxWrite > 262144)
		maxWrite = 262144;
	if(slowMs < 1)
		slowMs = 1;

	m_capacity = capacity;
	m_maxWriteBytes = maxWrite;
	m_slowWriteMs = slowMs;
	m_telemetryEnabled = telemetry;
	InterlockedExchange(&m_requested, enabled);
}

bool CGXAsyncFileIO::Start()
{
	if(!IsRequested())
		return false;

	LONG state = InterlockedCompareExchange(&m_startState, 1, 0);
	if(state != 0)
		return IsActive();

	m_queue = (WRITE_ITEM**)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WRITE_ITEM*) * m_capacity);
	if(!m_queue)
	{
		InterlockedExchange(&m_startState, 2);
		return false;
	}

	InitializeCriticalSection(&m_queueLock);
	m_queueLockInitialized = TRUE;

	m_event = CreateEvent(NULL, FALSE, FALSE, NULL);
	if(!m_event)
	{
		DeleteCriticalSection(&m_queueLock);
		m_queueLockInitialized = FALSE;
		HeapFree(GetProcessHeap(), 0, m_queue);
		m_queue = 0;
		InterlockedExchange(&m_startState, 2);
		return false;
	}

	if(m_telemetryEnabled)
	{
		CreateDirectoryW(L"ExtLog", NULL);
		m_telemetryFile = CreateFileW(
			L"ExtLog\\GX_AsyncFileIO.log",
			FILE_APPEND_DATA,
			FILE_SHARE_READ | FILE_SHARE_WRITE,
			NULL,
			OPEN_ALWAYS,
			FILE_ATTRIBUTE_NORMAL,
			NULL);
	}

	InterlockedExchange(&m_stop, 0);
	m_lastStatsTick = GetTickCount();

	m_thread = CreateThread(NULL, 0, ThreadProc, this, 0, NULL);
	if(!m_thread)
	{
		InterlockedExchange(&m_active, 0);
		if(m_telemetryFile != INVALID_HANDLE_VALUE)
		{
			CloseHandle(m_telemetryFile);
			m_telemetryFile = INVALID_HANDLE_VALUE;
		}
		CloseHandle(m_event);
		m_event = 0;
		DeleteCriticalSection(&m_queueLock);
		m_queueLockInitialized = FALSE;
		HeapFree(GetProcessHeap(), 0, m_queue);
		m_queue = 0;
		InterlockedExchange(&m_startState, 2);
		return false;
	}

	SetThreadPriority(m_thread, THREAD_PRIORITY_BELOW_NORMAL);
	InterlockedExchange(&m_active, 1);
	InterlockedExchange(&m_startState, 2);
	return true;
}

bool CGXAsyncFileIO::IsRequested() const
{
	return (InterlockedCompareExchange((volatile LONG*)&m_requested, 0, 0) != 0);
}

bool CGXAsyncFileIO::IsActive() const
{
	return (InterlockedCompareExchange((volatile LONG*)&m_active, 0, 0) != 0);
}

bool CGXAsyncFileIO::Enqueue(HANDLE hFile, LPCVOID buffer, DWORD bytes, DWORD source)
{
	if(!IsActive())
		return false;
	if(!buffer || !bytes || hFile == NULL || hFile == INVALID_HANDLE_VALUE)
	{
		InterlockedIncrement(&m_droppedTotal);
		return false;
	}
	if(bytes > m_maxWriteBytes)
	{
		InterlockedIncrement(&m_droppedTotal);
		return false;
	}

	HANDLE duplicated = INVALID_HANDLE_VALUE;
	if(!DuplicateHandle(GetCurrentProcess(), hFile, GetCurrentProcess(), &duplicated, 0, FALSE, DUPLICATE_SAME_ACCESS))
	{
		InterlockedIncrement(&m_duplicateFailTotal);
		InterlockedIncrement(&m_droppedTotal);
		return false;
	}

	SIZE_T allocSize = (sizeof(WRITE_ITEM) - 1) + bytes;
	WRITE_ITEM* item = (WRITE_ITEM*)HeapAlloc(GetProcessHeap(), 0, allocSize);
	if(!item)
	{
		CloseHandle(duplicated);
		InterlockedIncrement(&m_allocFailTotal);
		InterlockedIncrement(&m_droppedTotal);
		return false;
	}

	item->hFile = duplicated;
	item->bytes = bytes;
	item->source = source;
	memcpy(item->data, buffer, bytes);

	// Producer must never wait behind another producer/consumer. If the queue
	// metadata lock is momentarily busy, drop the log line instead of blocking
	// a gameplay/IO thread.
	if(!TryEnterCriticalSection(&m_queueLock))
	{
		FreeItem(item);
		InterlockedIncrement(&m_lockBusyDropTotal);
		InterlockedIncrement(&m_droppedTotal);
		return false;
	}

	if(m_count >= (LONG)m_capacity)
	{
		LeaveCriticalSection(&m_queueLock);
		FreeItem(item);
		InterlockedIncrement(&m_droppedTotal);
		return false;
	}

	m_queue[m_tail] = item;
	m_tail++;
	if(m_tail >= (LONG)m_capacity)
		m_tail = 0;
	LONG depth = ++m_count;
	InterlockedIncrement(&m_queuedTotal);
	if(depth > m_peakDepth)
		InterlockedExchange(&m_peakDepth, depth);
	LeaveCriticalSection(&m_queueLock);

	SetEvent(m_event);
	return true;
}

CGXAsyncFileIO::WRITE_ITEM* CGXAsyncFileIO::Pop()
{
	WRITE_ITEM* item = 0;
	EnterCriticalSection(&m_queueLock);
	if(m_count > 0)
	{
		item = m_queue[m_head];
		m_queue[m_head] = 0;
		m_head++;
		if(m_head >= (LONG)m_capacity)
			m_head = 0;
		--m_count;
	}
	LeaveCriticalSection(&m_queueLock);
	return item;
}

void CGXAsyncFileIO::FreeItem(WRITE_ITEM* item)
{
	if(!item)
		return;
	if(item->hFile != NULL && item->hFile != INVALID_HANDLE_VALUE)
		CloseHandle(item->hFile);
	HeapFree(GetProcessHeap(), 0, item);
}

DWORD WINAPI CGXAsyncFileIO::ThreadProc(LPVOID param)
{
	CGXAsyncFileIO* self = (CGXAsyncFileIO*)param;
	if(self)
		self->Run();
	return 0;
}

void CGXAsyncFileIO::Run()
{
	WriteTelemetry("started capacity=%lu max_write=%lu slow_ms=%lu", m_capacity, m_maxWriteBytes, m_slowWriteMs);

	while(InterlockedCompareExchange(&m_stop, 0, 0) == 0)
	{
		WaitForSingleObject(m_event, 1000);

		WRITE_ITEM* item = 0;
		while((item = Pop()) != 0)
		{
			DWORD written = 0;
			DWORD begin = GetTickCount();
			BOOL ok = WriteFile(item->hFile, item->data, item->bytes, &written, NULL);
			DWORD elapsed = GetTickCount() - begin;

			if(ok && written == item->bytes)
			{
				InterlockedIncrement(&m_writtenTotal);
			}
			else
			{
				InterlockedIncrement(&m_writeFailTotal);
			}

			if((LONG)elapsed > m_maxWriteMs)
				InterlockedExchange(&m_maxWriteMs, (LONG)elapsed);

			if(elapsed >= m_slowWriteMs)
			{
				InterlockedIncrement(&m_slowWriteTotal);
				WriteTelemetry("SLOW source=%s bytes=%lu elapsed_ms=%lu queue_after=%ld ok=%d written=%lu",
					SourceName(item->source), item->bytes, elapsed, GetQueuedCount(), ok ? 1 : 0, written);
			}

			FreeItem(item);
		}

		WritePeriodicStats();
	}

	// Best effort drain. This is normally only reached outside process teardown.
	WRITE_ITEM* item = 0;
	while((item = Pop()) != 0)
	{
		DWORD written = 0;
		WriteFile(item->hFile, item->data, item->bytes, &written, NULL);
		FreeItem(item);
	}

	WriteTelemetry("stopped queued=%ld written=%ld dropped=%ld write_fail=%ld slow=%ld peak=%ld max_ms=%ld",
		m_queuedTotal, m_writtenTotal, m_droppedTotal, m_writeFailTotal, m_slowWriteTotal, m_peakDepth, m_maxWriteMs);
}

void CGXAsyncFileIO::WritePeriodicStats()
{
	DWORD now = GetTickCount();
	if((now - m_lastStatsTick) < 30000)
		return;
	m_lastStatsTick = now;

	LONG dropped = InterlockedCompareExchange(&m_droppedTotal, 0, 0);
	LONG writeFail = InterlockedCompareExchange(&m_writeFailTotal, 0, 0);
	if(dropped != m_lastReportedDropped || writeFail != m_lastReportedWriteFail)
	{
		WriteTelemetry("stats queued=%ld written=%ld dropped=%ld write_fail=%ld slow=%ld depth=%ld peak=%ld max_ms=%ld dup_fail=%ld alloc_fail=%ld lock_busy_drop=%ld",
			InterlockedCompareExchange(&m_queuedTotal, 0, 0),
			InterlockedCompareExchange(&m_writtenTotal, 0, 0),
			dropped,
			writeFail,
			InterlockedCompareExchange(&m_slowWriteTotal, 0, 0),
			GetQueuedCount(),
			InterlockedCompareExchange(&m_peakDepth, 0, 0),
			InterlockedCompareExchange(&m_maxWriteMs, 0, 0),
			InterlockedCompareExchange(&m_duplicateFailTotal, 0, 0),
			InterlockedCompareExchange(&m_allocFailTotal, 0, 0),
			InterlockedCompareExchange(&m_lockBusyDropTotal, 0, 0));
		m_lastReportedDropped = dropped;
		m_lastReportedWriteFail = writeFail;
	}
}

void CGXAsyncFileIO::WriteTelemetry(const char* format, ...)
{
	if(!m_telemetryEnabled || m_telemetryFile == INVALID_HANDLE_VALUE || !format)
		return;

	char body[1024];
	char line[1200];
	body[0] = 0;
	line[0] = 0;

	va_list va;
	va_start(va, format);
	_vsnprintf_s(body, sizeof(body), _TRUNCATE, format, va);
	va_end(va);

	SYSTEMTIME st;
	GetLocalTime(&st);
	_snprintf_s(line, sizeof(line), _TRUNCATE,
		"[%04u-%02u-%02u %02u:%02u:%02u.%03u] %s\r\n",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, body);

	DWORD written = 0;
	WriteFile(m_telemetryFile, line, (DWORD)strlen(line), &written, NULL);
}

const char* CGXAsyncFileIO::SourceName(DWORD source) const
{
	switch(source)
	{
	case GXAFS_NATIVE_SYSTEM: return "native-system";
	case GXAFS_NATIVE_ERROR: return "native-error";
	case GXAFS_NATIVE_IN: return "native-in";
	case GXAFS_NATIVE_DB: return "native-db";
	case GXAFS_NATIVE_AUDIT: return "native-audit";
	case GXAFS_NATIVE_CHAT: return "native-chat";
	case GXAFS_EXT_LOG: return "ext";
	case GXAFS_FIREWALL: return "firewall";
	default: return "unknown";
	}
}

LONG CGXAsyncFileIO::GetQueuedCount() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_count, 0, 0);
}

LONG CGXAsyncFileIO::GetDroppedCount() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_droppedTotal, 0, 0);
}

LONG CGXAsyncFileIO::GetWrittenCount() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_writtenTotal, 0, 0);
}

LONG CGXAsyncFileIO::GetWriteFailCount() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_writeFailTotal, 0, 0);
}

LONG CGXAsyncFileIO::GetSlowWriteCount() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_slowWriteTotal, 0, 0);
}

LONG CGXAsyncFileIO::GetPeakDepth() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_peakDepth, 0, 0);
}

LONG CGXAsyncFileIO::GetMaxWriteMs() const
{
	return InterlockedCompareExchange((volatile LONG*)&m_maxWriteMs, 0, 0);
}
