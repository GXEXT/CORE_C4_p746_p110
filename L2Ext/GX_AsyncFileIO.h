#pragma once

// GX asynchronous file writer.
// Goal: never let hot L2Server/L2Ext threads wait on physical disk writes.
// Producers only copy the buffer, duplicate the file handle and enqueue it.
// A dedicated worker performs WriteFile(). If the queue is saturated, the
// log entry is dropped (fail-open for gameplay).

enum GX_ASYNC_FILE_SOURCE
{
	GXAFS_NATIVE_SYSTEM = 1,
	GXAFS_NATIVE_ERROR = 2,
	GXAFS_NATIVE_IN = 3,
	GXAFS_NATIVE_DB = 4,
	GXAFS_NATIVE_AUDIT = 5,
	GXAFS_NATIVE_CHAT = 6,
	GXAFS_EXT_LOG = 10,
	GXAFS_FIREWALL = 11
};

class CGXAsyncFileIO
{
public:
	CGXAsyncFileIO();
	~CGXAsyncFileIO();

	// Safe to call during DLL initialization. This only reads configuration;
	// it does NOT create a worker thread.
	void Configure(LPCTSTR configFile);

	// Call after L2Server has left DLL_PROCESS_ATTACH (PostLoad/FirstLoad).
	bool Start();

	bool IsRequested() const;
	bool IsActive() const;

	// Non-blocking with respect to disk. On contention/full queue/failure the
	// record is dropped and false is returned. Never falls back to synchronous
	// disk I/O while async mode is active.
	bool Enqueue(HANDLE hFile, LPCVOID buffer, DWORD bytes, DWORD source);

	LONG GetQueuedCount() const;
	LONG GetDroppedCount() const;
	LONG GetWrittenCount() const;
	LONG GetWriteFailCount() const;
	LONG GetSlowWriteCount() const;
	LONG GetPeakDepth() const;
	LONG GetMaxWriteMs() const;

private:
	struct WRITE_ITEM
	{
		HANDLE hFile;
		DWORD bytes;
		DWORD source;
		BYTE data[1];
	};

	static DWORD WINAPI ThreadProc(LPVOID param);
	void Run();
	WRITE_ITEM* Pop();
	void FreeItem(WRITE_ITEM* item);
	void WriteTelemetry(const char* format, ...);
	void WritePeriodicStats();
	const char* SourceName(DWORD source) const;

	volatile LONG m_requested;
	volatile LONG m_active;
	volatile LONG m_stop;
	volatile LONG m_startState;

	DWORD m_capacity;
	DWORD m_maxWriteBytes;
	DWORD m_slowWriteMs;
	BOOL m_telemetryEnabled;

	WRITE_ITEM** m_queue;
	LONG m_head;
	LONG m_tail;
	volatile LONG m_count;
	CRITICAL_SECTION m_queueLock;
	BOOL m_queueLockInitialized;

	HANDLE m_event;
	HANDLE m_thread;
	HANDLE m_telemetryFile;

	volatile LONG m_queuedTotal;
	volatile LONG m_droppedTotal;
	volatile LONG m_writtenTotal;
	volatile LONG m_writeFailTotal;
	volatile LONG m_slowWriteTotal;
	volatile LONG m_duplicateFailTotal;
	volatile LONG m_allocFailTotal;
	volatile LONG m_lockBusyDropTotal;
	volatile LONG m_peakDepth;
	volatile LONG m_maxWriteMs;

	DWORD m_lastStatsTick;
	LONG m_lastReportedDropped;
	LONG m_lastReportedWriteFail;
};

extern CGXAsyncFileIO g_GXAsyncFileIO;
