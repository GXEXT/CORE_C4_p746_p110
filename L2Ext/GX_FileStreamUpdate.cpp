#include "StdAfx.h"
#include "GX_FileStreamUpdate.h"

#include <windows.h>
#include <wincrypt.h>
#include <map>
#include <string>

#pragma comment(lib, "advapi32.lib")

struct GXFileStreamSession
{
	CUserSocket* pSocket;
	HANDLE hFile;

	std::wstring clientFileName;
	std::wstring serverFilePath;
	std::wstring md5Hex;

	DWORD updateId;
	DWORD fileSize;
	DWORD offset;
	DWORD version;
	DWORD flags;
	DWORD nextSendTick;

	BOOL beginSent;
	BOOL finished;
};

static CRITICAL_SECTION g_GXFileStreamLock;
static volatile LONG g_GXFileStreamInit = 0;
static std::map<CUserSocket*, GXFileStreamSession*> g_GXFileStreamSessions;

static WCHAR GX_ToLowerW(WCHAR ch)
{
	if (ch >= L'A' && ch <= L'Z')
		return ch + 32;

	return ch;
}

static void GX_ToLowerString(std::wstring& value)
{
	for (size_t n = 0; n < value.length(); n++)
		value[n] = GX_ToLowerW(value[n]);
}

static bool GX_IsSafeClientFileName(const WCHAR* fileName)
{
	if (!fileName || !fileName[0])
		return false;

	std::wstring name = fileName;

	if (name.length() >= 128)
		return false;

	if (name.find(L"..") != std::wstring::npos)
		return false;

	if (name.find(L"\\") != std::wstring::npos)
		return false;

	if (name.find(L"/") != std::wstring::npos)
		return false;

	if (name.find(L":") != std::wstring::npos)
		return false;

	if (name.find(L"*") != std::wstring::npos)
		return false;

	if (name.find(L"?") != std::wstring::npos)
		return false;

	if (name.find(L"\"") != std::wstring::npos)
		return false;

	if (name.find(L"<") != std::wstring::npos)
		return false;

	if (name.find(L">") != std::wstring::npos)
		return false;

	if (name.find(L"|") != std::wstring::npos)
		return false;

	GX_ToLowerString(name);

	if (name.length() >= 4)
	{
		const WCHAR* ext = name.c_str() + name.length() - 4;

		if (!wcscmp(ext, L".dat"))
			return true;

		if (!wcscmp(ext, L".dll"))
			return true;
	}

	return false;
}

void GX_FileStreamUpdate_Init()
{
	if (InterlockedCompareExchange(&g_GXFileStreamInit, 1, 0) == 0)
	{
		InitializeCriticalSection(&g_GXFileStreamLock);
	}
}

static bool GX_GetFileSize32(const WCHAR* path, DWORD& outSize)
{
	outSize = 0;

	HANDLE hFile = CreateFileW(
		path,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL
	);

	if (hFile == INVALID_HANDLE_VALUE)
		return false;

	DWORD high = 0;
	DWORD low = GetFileSize(hFile, &high);

	CloseHandle(hFile);

	if (low == INVALID_FILE_SIZE || high != 0 || low == 0)
		return false;

	outSize = low;
	return true;
}

static bool GX_CalcFileMD5Hex(const WCHAR* path, std::wstring& outHex)
{
	outHex.clear();

	HANDLE hFile = CreateFileW(
		path,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL
	);

	if (hFile == INVALID_HANDLE_VALUE)
		return false;

	HCRYPTPROV hProv = 0;
	HCRYPTHASH hHash = 0;

	if (!CryptAcquireContextW(&hProv, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT))
	{
		CloseHandle(hFile);
		return false;
	}

	if (!CryptCreateHash(hProv, CALG_MD5, 0, 0, &hHash))
	{
		CryptReleaseContext(hProv, 0);
		CloseHandle(hFile);
		return false;
	}

	BYTE buffer[32768];
	DWORD readed = 0;
	BOOL ok = TRUE;

	while (ReadFile(hFile, buffer, sizeof(buffer), &readed, NULL) && readed > 0)
	{
		if (!CryptHashData(hHash, buffer, readed, 0))
		{
			ok = FALSE;
			break;
		}
	}

	BYTE hash[16];
	DWORD hashLen = sizeof(hash);

	if (ok)
	{
		if (!CryptGetHashParam(hHash, HP_HASHVAL, hash, &hashLen, 0))
			ok = FALSE;
	}

	CryptDestroyHash(hHash);
	CryptReleaseContext(hProv, 0);
	CloseHandle(hFile);

	if (!ok || hashLen != 16)
		return false;

	static const WCHAR* hex = L"0123456789abcdef";

	WCHAR md5Text[33];
	memset(md5Text, 0, sizeof(md5Text));

	for (int i = 0; i < 16; i++)
	{
		md5Text[i * 2] = hex[(hash[i] >> 4) & 0xF];
		md5Text[(i * 2) + 1] = hex[hash[i] & 0xF];
	}

	outHex = md5Text;
	return true;
}

static void GX_FileStreamSendBegin(GXFileStreamSession* s)
{
	if (!s || !s->pSocket)
		return;

	s->pSocket->Send(
		"cdddSdddS",
		0x87,
		GX_PACKET_CLIENT_FILE_STREAM_UPDATE,
		GX_FILE_STREAM_BEGIN,
		s->updateId,
		s->clientFileName.c_str(),
		s->fileSize,
		s->version,
		s->flags,
		s->md5Hex.c_str()
	);
}

static bool GX_FileStreamSendChunk(GXFileStreamSession* s)
{
	if (!s || !s->pSocket || s->hFile == INVALID_HANDLE_VALUE)
		return false;

	if (s->offset >= s->fileSize)
		return false;

	BYTE buffer[GX_FILE_STREAM_CHUNK_SIZE];

	DWORD remaining = s->fileSize - s->offset;
	DWORD toRead = GX_FILE_STREAM_CHUNK_SIZE;

	if (remaining < toRead)
		toRead = remaining;

	SetFilePointer(s->hFile, s->offset, NULL, FILE_BEGIN);

	DWORD readed = 0;

	if (!ReadFile(s->hFile, buffer, toRead, &readed, NULL))
		return false;

	if (readed == 0)
		return false;

	/*
		Formato:
		c      = 0x87
		d      = packet custom 26
		d      = command CHUNK
		d      = updateId
		d      = offset
		d      = chunkSize
		b      = binary data, usa chunkSize + buffer
	*/
	s->pSocket->Send(
		"cdddddb",
		0x87,
		GX_PACKET_CLIENT_FILE_STREAM_UPDATE,
		GX_FILE_STREAM_CHUNK,
		s->updateId,
		s->offset,
		readed,
		readed,
		buffer
	);

	s->offset += readed;
	return true;
}

static void GX_FileStreamSendEnd(GXFileStreamSession* s)
{
	if (!s || !s->pSocket)
		return;

	s->pSocket->Send(
		"cddd",
		0x87,
		GX_PACKET_CLIENT_FILE_STREAM_UPDATE,
		GX_FILE_STREAM_END,
		s->updateId
	);
}

static void GX_FileStreamSendAbort(GXFileStreamSession* s)
{
	if (!s || !s->pSocket)
		return;

	s->pSocket->Send(
		"cddd",
		0x87,
		GX_PACKET_CLIENT_FILE_STREAM_UPDATE,
		GX_FILE_STREAM_ABORT,
		s->updateId
	);
}

static void GX_DeleteSessionNoLock(CUserSocket* pSocket)
{
	std::map<CUserSocket*, GXFileStreamSession*>::iterator it = g_GXFileStreamSessions.find(pSocket);

	if (it == g_GXFileStreamSessions.end())
		return;

	GXFileStreamSession* s = it->second;

	g_GXFileStreamSessions.erase(it);

	if (s)
	{
		if (s->hFile != INVALID_HANDLE_VALUE)
			CloseHandle(s->hFile);

		delete s;
	}
}

void GX_FileStreamUpdate_Cleanup(CUserSocket* pSocket)
{
	if (!pSocket)
		return;

	GX_FileStreamUpdate_Init();

	EnterCriticalSection(&g_GXFileStreamLock);
	GX_DeleteSessionNoLock(pSocket);
	LeaveCriticalSection(&g_GXFileStreamLock);
}

bool GX_FileStreamUpdate_Start(
	CUserSocket* pSocket,
	const WCHAR* clientFileName,
	const WCHAR* serverFilePath,
	UINT version,
	UINT flags
)
{
	if (!pSocket || !clientFileName || !serverFilePath)
		return false;

	if (!GX_IsSafeClientFileName(clientFileName))
		return false;

	GX_FileStreamUpdate_Init();

	DWORD fileSize = 0;

	if (!GX_GetFileSize32(serverFilePath, fileSize))
		return false;

	std::wstring md5Hex;

	if (!GX_CalcFileMD5Hex(serverFilePath, md5Hex))
		return false;

	HANDLE hFile = CreateFileW(
		serverFilePath,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL
	);

	if (hFile == INVALID_HANDLE_VALUE)
		return false;

	GXFileStreamSession* s = new GXFileStreamSession;

	if (!s)
	{
		CloseHandle(hFile);
		return false;
	}

	memset(s, 0, sizeof(GXFileStreamSession));

	s->pSocket = pSocket;
	s->hFile = hFile;
	s->clientFileName = clientFileName;
	s->serverFilePath = serverFilePath;
	s->md5Hex = md5Hex;
	s->updateId = GetTickCount() ^ fileSize ^ ((DWORD)pSocket);
	s->fileSize = fileSize;
	s->offset = 0;
	s->version = version;
	s->flags = flags;
	s->nextSendTick = GetTickCount();
	s->beginSent = FALSE;
	s->finished = FALSE;

	EnterCriticalSection(&g_GXFileStreamLock);

	GX_DeleteSessionNoLock(pSocket);
	g_GXFileStreamSessions[pSocket] = s;

	LeaveCriticalSection(&g_GXFileStreamLock);

	return true;
}

void GX_FileStreamUpdate_Timer(CUserSocket* pSocket)
{
	if (!pSocket)
		return;

	GX_FileStreamUpdate_Init();

	GXFileStreamSession* s = NULL;

	EnterCriticalSection(&g_GXFileStreamLock);

	std::map<CUserSocket*, GXFileStreamSession*>::iterator it = g_GXFileStreamSessions.find(pSocket);

	if (it != g_GXFileStreamSessions.end())
		s = it->second;

	LeaveCriticalSection(&g_GXFileStreamLock);

	if (!s || s->finished)
		return;

	DWORD tick = GetTickCount();

	if (tick < s->nextSendTick)
		return;

	s->nextSendTick = tick + GX_FILE_STREAM_SEND_INTERVAL;

	if (!s->beginSent)
	{
		GX_FileStreamSendBegin(s);
		s->beginSent = TRUE;
		return;
	}

	if (s->offset < s->fileSize)
	{
		if (!GX_FileStreamSendChunk(s))
		{
			GX_FileStreamSendAbort(s);
			GX_FileStreamUpdate_Cleanup(pSocket);
		}

		return;
	}

	GX_FileStreamSendEnd(s);
	GX_FileStreamUpdate_Cleanup(pSocket);
}