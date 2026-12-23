#include "StdAfx.h"
#include "GX_ClientUpdaterServer.h"

#include <windows.h>
#include <wincrypt.h>
#include <vector>
#include <map>
#include <string>

#pragma comment(lib, "advapi32.lib")

int g_GXUpdaterChunksPerTimer = 32;

WCHAR* GX_UPDATER_HTTP_BASE_URL = L"https://updates.example.invalid/";


struct GXUpdaterFileInfo
{
	std::wstring fileName;
	std::wstring fullPath;
	std::wstring md5Hex;
	DWORD fileSize;
	DWORD version;
	DWORD flags;
};

struct GXUpdaterHwidKey
{
	BYTE hash[32];

	GXUpdaterHwidKey()
	{
		memset(hash, 0, sizeof(hash));
	}

	bool operator < (const GXUpdaterHwidKey& other) const
	{
		return memcmp(hash, other.hash, 32) < 0;
	}
};

struct GXUpdaterSocketState
{
	int fileIndex;

	std::vector<int> updateQueue;
	int queueIndex;
	int activeFileIndex;

	HANDLE hFile;

	DWORD requestId;
	DWORD updateId;
	DWORD offset;
	DWORD ackedOffset;
	DWORD lastAckTick;
	DWORD nextTick;
	DWORD checkTimeoutTick;
	DWORD totalUpdateBytes;

	bool waitingCheck;
	bool activeStream;
	bool beginSent;
	bool planSent;
	bool finished;
	bool pausedByPendingWrite;

	GXUpdaterHwidKey hwidKey;
	bool hasHwidKey;
	bool ownsHwidUpdate;

	GXUpdaterSocketState()
	{
		fileIndex = 0;

		queueIndex = 0;
		activeFileIndex = -1;

		hFile = INVALID_HANDLE_VALUE;

		requestId = 0;
		updateId = 0;
		offset = 0;
		nextTick = 0;
		checkTimeoutTick = 0;

		totalUpdateBytes = 0;

		waitingCheck = false;
		activeStream = false;
		beginSent = false;
		planSent = false;
		finished = false;
		pausedByPendingWrite = false;

		hasHwidKey = false;
		ownsHwidUpdate = false;
	}
};

static bool g_GXUpdaterInit = false;
static CRITICAL_SECTION g_GXUpdaterLock;

static volatile LONG g_GXUpdaterEnabled = 1;

static std::vector<GXUpdaterFileInfo> g_GXUpdaterFiles;
static std::map<CUserSocket*, GXUpdaterSocketState*> g_GXUpdaterStates;

static std::map<GXUpdaterHwidKey, CUserSocket*> g_GXUpdaterActiveHwid;

static const WCHAR* GX_UPDATER_FOLDER = L"..\\ClientUpdate\\";
static const DWORD GX_UPDATER_VERSION = 20260517;

static WCHAR GX_ToLowerW(WCHAR c)
{
	if (c >= L'A' && c <= L'Z')
		return c + 32;

	return c;
}

static void GX_BuildHttpUrl(const std::wstring& fileName, std::wstring& outUrl)
{
	outUrl = GX_UPDATER_HTTP_BASE_URL;

	for (std::wstring::size_type i = 0; i < fileName.length(); i++)
	{
		WCHAR c = fileName[i];

		if (c == L'\\')
			c = L'/';

		outUrl += c;
	}
}

static void GX_SendHttpFile(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return;

	if (st->queueIndex >= (int)st->updateQueue.size())
		return;

	int manifestIndex = st->updateQueue[st->queueIndex];

	if (manifestIndex < 0 || manifestIndex >= (int)g_GXUpdaterFiles.size())
		return;

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[manifestIndex];

	std::wstring url;
	GX_BuildHttpUrl(info.fileName, url);

	DWORD updateId = GetTickCount() ^ info.fileSize ^ ((DWORD)pSocket);

	CHAR buff[8190];

	int len = Assemble(
		buff,
		sizeof(buff),
		"cdddSdddSS",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_HTTP_FILE,
		updateId,
		info.fileName.c_str(),
		info.fileSize,
		info.version,
		info.flags,
		info.md5Hex.c_str(),
		url.c_str()
	);

	pSocket->Send("b", len, buff);
}

static bool GX_GetSocketHwidKey(CUserSocket* pSocket, GXUpdaterHwidKey& outKey)
{
	if (!pSocket || !pSocket->pED)
		return false;

	memcpy(outKey.hash, pSocket->pED->longHWID.hash, 32);

	BYTE zero[32];
	memset(zero, 0, sizeof(zero));

	if (!memcmp(outKey.hash, zero, 32))
		return false;

	return true;
}

static bool GX_UpdaterCanSendByPendingWrite(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return false;

	int pending = pSocket->pendingWrite;

	if (st->pausedByPendingWrite)
	{
		if (pending > GX_UPDATER_PENDING_WRITE_RESUME_BYTES)
			return false;

		st->pausedByPendingWrite = false;

		//g_Log.Add(CLog::Blue, "[GXUpdater] Resume by pendingWrite Account[%S] pending[%d]", pSocket->accountName, pending);

		return true;
	}

	if (pending >= GX_UPDATER_PENDING_WRITE_PAUSE_BYTES)
	{
		st->pausedByPendingWrite = true;

		//g_Log.Add(CLog::Error, "[GXUpdater] Pause by pendingWrite Account[%S] pending[%d]",	pSocket->accountName,pending);

		return false;
	}

	return true;
}

static void GX_ToLowerString(std::wstring& s)
{
	for (std::wstring::size_type i = 0; i < s.length(); i++)
		s[i] = GX_ToLowerW(s[i]);
}

static bool GX_IsSafeRelativePath(const std::wstring& path)
{
	if (path.empty())
		return false;

	if (path.length() >= 240)
		return false;

	if (path[0] == L'\\' || path[0] == L'/')
		return false;

	if (path.find(L":") != std::wstring::npos) return false;
	if (path.find(L"*") != std::wstring::npos) return false;
	if (path.find(L"?") != std::wstring::npos) return false;
	if (path.find(L"\"") != std::wstring::npos) return false;
	if (path.find(L"<") != std::wstring::npos) return false;
	if (path.find(L">") != std::wstring::npos) return false;
	if (path.find(L"|") != std::wstring::npos) return false;

	std::wstring tmp = path;

	for (std::wstring::size_type i = 0; i < tmp.length(); i++)
	{
		if (tmp[i] == L'/')
			tmp[i] = L'\\';
	}

	if (tmp.find(L"\\\\") != std::wstring::npos)
		return false;

	size_t start = 0;

	while (start < tmp.length())
	{
		size_t pos = tmp.find(L'\\', start);
		std::wstring part;

		if (pos == std::wstring::npos)
			part = tmp.substr(start);
		else
			part = tmp.substr(start, pos - start);

		if (part.empty())
			return false;

		if (part == L"." || part == L"..")
			return false;

		start = (pos == std::wstring::npos) ? tmp.length() : pos + 1;
	}

	std::wstring lower = tmp;
	GX_ToLowerString(lower);

	if (lower.length() >= 4)
	{
		const WCHAR* ext = lower.c_str() + lower.length() - 4;

		//if (!wcscmp(ext, L".exe")) return false;
		if (!wcscmp(ext, L".bat")) return false;
		if (!wcscmp(ext, L".cmd")) return false;
		if (!wcscmp(ext, L".com")) return false;
		if (!wcscmp(ext, L".scr")) return false;
		if (!wcscmp(ext, L".pif")) return false;
		if (!wcscmp(ext, L".sys")) return false;
	}

	return true;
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

	WCHAR text[33];
	memset(text, 0, sizeof(text));

	for (int i = 0; i < 16; i++)
	{
		text[i * 2] = hex[(hash[i] >> 4) & 0xF];
		text[(i * 2) + 1] = hex[hash[i] & 0xF];
	}

	outHex = text;
	return true;
}

static void GX_NormalizeRelativePath(std::wstring& path)
{
	for (std::wstring::size_type i = 0; i < path.length(); i++)
	{
		if (path[i] == L'/')
			path[i] = L'\\';
	}
}

static void GX_LoadManifestRecursive(const std::wstring& baseFolder, const std::wstring& relativeFolder)
{
	std::wstring searchPath = baseFolder + relativeFolder + L"*.*";

	WIN32_FIND_DATAW fd;
	memset(&fd, 0, sizeof(fd));

	HANDLE hFind = FindFirstFileW(searchPath.c_str(), &fd);

	if (hFind == INVALID_HANDLE_VALUE)
		return;

	do
	{
		if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
			continue;

		std::wstring relativePath = relativeFolder + fd.cFileName;
		std::wstring fullPath = baseFolder + relativePath;

		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			GX_LoadManifestRecursive(baseFolder, relativePath + L"\\");
			continue;
		}

		GX_NormalizeRelativePath(relativePath);

		if (!GX_IsSafeRelativePath(relativePath))
			continue;

		DWORD fileSize = 0;

		if (!GX_GetFileSize32(fullPath.c_str(), fileSize))
			continue;

		std::wstring md5Hex;

		if (!GX_CalcFileMD5Hex(fullPath.c_str(), md5Hex))
			continue;

		GXUpdaterFileInfo info;
		info.fileName = relativePath;
		info.fullPath = fullPath;
		info.fileSize = fileSize;
		info.md5Hex = md5Hex;
		info.version = GX_UPDATER_VERSION;
		info.flags = GX_UPDATER_FLAG_REQUIRE_RESTART;

		g_GXUpdaterFiles.push_back(info);

		g_Log.Add(CLog::Blue, "[GXUpdater] Loaded File[%S] Size[%d] MD5[%S]",info.fileName.c_str(),info.fileSize,info.md5Hex.c_str());

	} while (FindNextFileW(hFind, &fd));

	FindClose(hFind);
}

static void GX_LoadManifest()
{
	g_GXUpdaterFiles.clear();

	std::wstring baseFolder = GX_UPDATER_FOLDER;

	if (baseFolder.empty())
		return;

	WCHAR last = baseFolder[baseFolder.length() - 1];

	if (last != L'\\' && last != L'/')
		baseFolder += L"\\";

	DWORD attr = GetFileAttributesW(baseFolder.c_str());

	if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
	{
		g_Log.Add(CLog::Error, "[GXUpdater] Folder not found [%S]", baseFolder.c_str());
		return;
	}

	GX_LoadManifestRecursive(baseFolder, L"");

	g_Log.Add(CLog::Blue, "[GXUpdater] Manifest Files[%d]", g_GXUpdaterFiles.size());
}

void GX_ClientUpdaterServer_Init()
{
	if (!g_GXUpdaterInit)
	{
		g_GXUpdaterInit = true;
		InitializeCriticalSection(&g_GXUpdaterLock);
		GX_LoadManifest();
	}
}

static GXUpdaterSocketState* GX_GetStateNoLock(CUserSocket* pSocket)
{
	std::map<CUserSocket*, GXUpdaterSocketState*>::iterator it = g_GXUpdaterStates.find(pSocket);

	if (it != g_GXUpdaterStates.end())
		return it->second;

	GXUpdaterSocketState* st = new GXUpdaterSocketState;
	st->nextTick = GetTickCount() + 5000;

	g_GXUpdaterStates[pSocket] = st;
	return st;
}

static void GX_CloseStateFile(GXUpdaterSocketState* st)
{
	if (!st)
		return;

	if (st->hFile != INVALID_HANDLE_VALUE)
	{
		CloseHandle(st->hFile);
		st->hFile = INVALID_HANDLE_VALUE;
	}
}

void GX_ClientUpdaterServer_Cleanup(CUserSocket* pSocket)
{
	if (!pSocket)
		return;

	GX_ClientUpdaterServer_Init();

	EnterCriticalSection(&g_GXUpdaterLock);

	std::map<CUserSocket*, GXUpdaterSocketState*>::iterator it = g_GXUpdaterStates.find(pSocket);

	if (it != g_GXUpdaterStates.end())
	{
		GXUpdaterSocketState* st = it->second;

		if (st)
		{
			if (st->ownsHwidUpdate && st->hasHwidKey)
			{
				std::map<GXUpdaterHwidKey, CUserSocket*>::iterator itHwid = g_GXUpdaterActiveHwid.find(st->hwidKey);

				if (itHwid != g_GXUpdaterActiveHwid.end() && itHwid->second == pSocket)
					g_GXUpdaterActiveHwid.erase(itHwid);
			}

			GX_CloseStateFile(st);
			delete st;
		}

		g_GXUpdaterStates.erase(it);
	}

	LeaveCriticalSection(&g_GXUpdaterLock);
}

static void GX_SendCheck(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return;

	if (st->fileIndex >= (int)g_GXUpdaterFiles.size())
		return;

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[st->fileIndex];

	st->requestId = GetTickCount() ^ info.fileSize ^ ((DWORD)pSocket);
	st->waitingCheck = true;
	st->checkTimeoutTick = GetTickCount() + GX_UPDATER_CHECK_TIMEOUT_MS;

	CHAR buff[8190];
	int len = Assemble(
		buff,
		8190,
		"cdddS",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_CHECK,
		st->requestId,
		info.fileName.c_str()
	);

	pSocket->Send("b", len, buff);

	//g_Log.Add(CLog::Blue, "[GXUpdater] Check Account[%S] File[%S]",	pSocket->accountName, info.fileName.c_str());
}

static void GX_OnAck(CUserSocket* pSocket, DWORD updateId, DWORD ackOffset)
{
	if (!pSocket)
		return;

	GX_ClientUpdaterServer_Init();

	EnterCriticalSection(&g_GXUpdaterLock);

	std::map<CUserSocket*, GXUpdaterSocketState*>::iterator it = g_GXUpdaterStates.find(pSocket);

	if (it == g_GXUpdaterStates.end())
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	GXUpdaterSocketState* st = it->second;

	if (!st || !st->activeStream)
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	if (st->updateId != updateId)
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	if (st->activeFileIndex < 0 || st->activeFileIndex >= (int)g_GXUpdaterFiles.size())
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[st->activeFileIndex];

	if (ackOffset > info.fileSize)
		ackOffset = info.fileSize;

	if (ackOffset > st->ackedOffset)
	{
		st->ackedOffset = ackOffset;
		st->lastAckTick = GetTickCount();
	}

	LeaveCriticalSection(&g_GXUpdaterLock);
}

static bool GX_OpenCurrentFileNoLock(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return false;

	if (st->queueIndex >= (int)st->updateQueue.size())
		return false;

	int manifestIndex = st->updateQueue[st->queueIndex];

	if (manifestIndex < 0 || manifestIndex >= (int)g_GXUpdaterFiles.size())
		return false;

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[manifestIndex];

	GX_CloseStateFile(st);

	st->hFile = CreateFileW(
		info.fullPath.c_str(),
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL
	);

	if (st->hFile == INVALID_HANDLE_VALUE)
		return false;

	st->activeFileIndex = manifestIndex;
	st->updateId = GetTickCount() ^ info.fileSize ^ ((DWORD)pSocket);
	st->offset = 0;
	st->ackedOffset = 0;
	st->lastAckTick = GetTickCount();
	st->beginSent = false;
	st->activeStream = true;
	st->waitingCheck = false;
	st->nextTick = GetTickCount();

	//g_Log.Add(CLog::Blue, "[GXUpdater] Start Update Account[%S] File[%S] Size[%d]", pSocket->accountName, info.fileName.c_str(), info.fileSize);

	return true;
}

static void GX_SendBegin(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return;

	if (st->activeFileIndex < 0 || st->activeFileIndex >= (int)g_GXUpdaterFiles.size())
		return;

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[st->activeFileIndex];

	CHAR buff[8190];
	int len = Assemble(
		buff,
		8190,
		"cdddSdddS",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_BEGIN,
		st->updateId,
		info.fileName.c_str(),
		info.fileSize,
		info.version,
		info.flags,
		info.md5Hex.c_str()
	);

	pSocket->Send("b", len, buff);
}

static bool GX_SendChunk(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return false;

	if (st->activeFileIndex < 0 || st->activeFileIndex >= (int)g_GXUpdaterFiles.size())
		return false;

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[st->activeFileIndex];

	if (st->offset >= info.fileSize)
		return false;

	BYTE data[GX_UPDATER_CHUNK_SIZE];

	DWORD remaining = info.fileSize - st->offset;
	DWORD toRead = GX_UPDATER_CHUNK_SIZE;

	if (remaining < toRead)
		toRead = remaining;

	SetFilePointer(st->hFile, st->offset, NULL, FILE_BEGIN);

	DWORD readed = 0;

	if (!ReadFile(st->hFile, data, toRead, &readed, NULL))
		return false;

	if (readed == 0)
		return false;

	CHAR buff[8190];
	int len = Assemble(
		buff,
		8190,
		"cdddddb",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_CHUNK,
		st->updateId,
		st->offset,
		readed,
		readed,
		data
	);

	pSocket->Send("b", len, buff);

	st->offset += readed;
	return true;
}

static void GX_SendEnd(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	CHAR buff[128];
	int len = Assemble(
		buff,
		sizeof(buff),
		"cddd",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_END,
		st->updateId
	);

	pSocket->Send("b", len, buff);
}

static void GX_SendAbort(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	CHAR buff[128];
	int len = Assemble(
		buff,
		sizeof(buff),
		"cddd",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_ABORT,
		st->updateId
	);

	pSocket->Send("b", len, buff);
}

static void GX_OnCheckReply(
	CUserSocket* pSocket,
	DWORD requestId,
	const WCHAR* fileName,
	DWORD clientSize,
	const WCHAR* clientMd5
)
{
	if (!pSocket || !fileName)
		return;

	GX_ClientUpdaterServer_Init();

	EnterCriticalSection(&g_GXUpdaterLock);

	std::map<CUserSocket*, GXUpdaterSocketState*>::iterator it = g_GXUpdaterStates.find(pSocket);

	if (it == g_GXUpdaterStates.end())
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	GXUpdaterSocketState* st = it->second;

	if (!st || !st->waitingCheck || requestId != st->requestId)
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	if (st->fileIndex >= (int)g_GXUpdaterFiles.size())
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	const GXUpdaterFileInfo& info = g_GXUpdaterFiles[st->fileIndex];

	std::wstring replyFile = fileName;
	std::wstring replyMd5 = clientMd5 ? clientMd5 : L"";

	std::wstring expectedFile = info.fileName;
	std::wstring expectedMd5 = info.md5Hex;

	GX_ToLowerString(replyFile);
	GX_ToLowerString(replyMd5);
	GX_ToLowerString(expectedFile);
	GX_ToLowerString(expectedMd5);

	st->waitingCheck = false;
	st->checkTimeoutTick = 0;

	if (replyFile == expectedFile && clientSize == info.fileSize && replyMd5 == expectedMd5)
	{
		//g_Log.Add(CLog::Blue, "[GXUpdater] OK Account[%S] File[%S]", pSocket->accountName, info.fileName.c_str());

		st->fileIndex++;
		st->nextTick = GetTickCount() + 300;

		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	/*
		No coincide: NO enviamos todavía.
		Solo agregamos este archivo a la cola de actualización.
	*/
	//g_Log.Add(CLog::Error, "[GXUpdater] Need Update Account[%S] File[%S] ClientSize[%d] ServerSize[%d] ClientMD5[%S] ServerMD5[%S]", pSocket->accountName, info.fileName.c_str(), clientSize, info.fileSize, replyMd5.c_str(), info.md5Hex.c_str());

	GXUpdaterHwidKey hwidKey;

	if (GX_GetSocketHwidKey(pSocket, hwidKey))
	{
		st->hwidKey = hwidKey;
		st->hasHwidKey = true;

		std::map<GXUpdaterHwidKey, CUserSocket*>::iterator itHwid = g_GXUpdaterActiveHwid.find(hwidKey);

		if (itHwid != g_GXUpdaterActiveHwid.end() && itHwid->second != pSocket)
		{
			g_GXUpdaterActiveHwid.erase(itHwid);
		}

		g_GXUpdaterActiveHwid[hwidKey] = pSocket;
		st->ownsHwidUpdate = true;
	}

	st->updateQueue.push_back(st->fileIndex);
	st->totalUpdateBytes += info.fileSize;

	st->fileIndex++;
	st->nextTick = GetTickCount() + 300;

	LeaveCriticalSection(&g_GXUpdaterLock);
	return;
}



static void GX_ClearAllUpdaterStatesNoLock(BOOL sendAbort)
{
	std::map<CUserSocket*, GXUpdaterSocketState*>::iterator it = g_GXUpdaterStates.begin();

	while (it != g_GXUpdaterStates.end())
	{
		CUserSocket* pSocket = it->first;
		GXUpdaterSocketState* st = it->second;

		if (st)
		{
			if (sendAbort && st->activeStream && pSocket)
			{
				GX_SendAbort(pSocket, st);
			}

			if (st->ownsHwidUpdate && st->hasHwidKey)
			{
				std::map<GXUpdaterHwidKey, CUserSocket*>::iterator itHwid = g_GXUpdaterActiveHwid.find(st->hwidKey);

				if (itHwid != g_GXUpdaterActiveHwid.end() && itHwid->second == pSocket)
					g_GXUpdaterActiveHwid.erase(itHwid);
			}

			GX_CloseStateFile(st);
			delete st;
		}

		++it;
	}

	g_GXUpdaterStates.clear();
	g_GXUpdaterActiveHwid.clear();
}

BOOL GX_ClientUpdaterServer_IsEnabled()
{
	return (InterlockedCompareExchange(&g_GXUpdaterEnabled, 0, 0) != 0);
}

void GX_ClientUpdaterServer_SetEnabled(BOOL enabled)
{
	GX_ClientUpdaterServer_Init();

	EnterCriticalSection(&g_GXUpdaterLock);

	if (enabled)
	{
		InterlockedExchange(&g_GXUpdaterEnabled, 1);

		/*
			Al reactivar, reseteamos estados para que todos vuelvan a chequear
			contra el manifest actual.
		*/
		GX_ClearAllUpdaterStatesNoLock(FALSE);
		GX_LoadManifest();

		g_Log.Add(CLog::Blue, "[GXUpdater] Enabled.");
	}
	else
	{
		InterlockedExchange(&g_GXUpdaterEnabled, 0);

		/*
			Si había clientes recibiendo archivos, enviamos ABORT para que
			el cliente cierre y borre el .gxdownload.
		*/
		GX_ClearAllUpdaterStatesNoLock(TRUE);

		g_Log.Add(CLog::Error, "[GXUpdater] Disabled.");
	}

	LeaveCriticalSection(&g_GXUpdaterLock);
}

void GX_ClientUpdaterServer_Reload()
{
	if (!g_GXUpdaterInit)
	{
		GX_ClientUpdaterServer_Init();
		return;
	}

	EnterCriticalSection(&g_GXUpdaterLock);

	g_Log.Add(CLog::Blue, "[GXUpdater] Reload requested.");

	/*
		Si algún cliente estaba recibiendo un archivo, le mandamos ABORT.
		Así el cliente cierra su archivo temporal .gxdownload.
	*/
	GX_ClearAllUpdaterStatesNoLock(TRUE);

	/*
		Esto vuelve a leer ../ClientUpdate/
		y recalcula size + MD5 de todos los archivos.
	*/
	GX_LoadManifest();

	LeaveCriticalSection(&g_GXUpdaterLock);

	g_Log.Add(CLog::Blue, "[GXUpdater] Reload finished.");
}

static void GX_SendPlan(CUserSocket* pSocket, GXUpdaterSocketState* st)
{
	if (!pSocket || !st)
		return;

	CHAR buff[256];

	int len = Assemble(
		buff,
		sizeof(buff),
		"cdddd",
		0x87,
		GX_PACKET_CLIENT_UPDATER,
		GX_UPDATER_PLAN,
		(DWORD)st->updateQueue.size(),
		st->totalUpdateBytes
	);

	pSocket->Send("b", len, buff);

	//g_Log.Add(CLog::Blue, "[GXUpdater] Plan Account[%S] Files[%d] TotalBytes[%d]", pSocket->accountName,st->updateQueue.size(), st->totalUpdateBytes);
}


void GX_ClientUpdaterServer_Timer(CUserSocket* pSocket)
{
	if (!pSocket)
		return;

	GX_ClientUpdaterServer_Init();

	if (!GX_ClientUpdaterServer_IsEnabled())
		return;

	if (g_GXUpdaterFiles.empty())
		return;

	EnterCriticalSection(&g_GXUpdaterLock);

	GXUpdaterSocketState* st = GX_GetStateNoLock(pSocket);

	if (!st || st->finished)
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	DWORD tick = GetTickCount();

	if (tick < st->nextTick)
	{
		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	/*
		1) Primero chequeamos MD5 de todos los archivos del manifest.
	*/
	if (!st->activeStream && !st->waitingCheck && st->fileIndex < (int)g_GXUpdaterFiles.size())
	{
		GX_SendCheck(pSocket, st);
		st->nextTick = tick + 1000;

		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	/*
		2) Esperando respuesta MD5.
	*/
	if (st->waitingCheck)
	{
		if (tick > st->checkTimeoutTick)
		{
			//g_Log.Add(CLog::Error, "[GXUpdater] Check timeout Account[%S] FileIndex[%d]", pSocket->accountName, st->fileIndex);

			st->waitingCheck = false;
			st->fileIndex++;
			st->nextTick = tick + 1000;
		}

		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	/*
		3) Ya terminó de chequear todos los archivos.
		   Si no hay nada para actualizar, termina.
	*/
	if (!st->activeStream && st->fileIndex >= (int)g_GXUpdaterFiles.size())
	{
		if (st->updateQueue.empty())
		{
			//g_Log.Add(CLog::Blue, "[GXUpdater] Client already updated Account[%S]", pSocket->accountName);

			st->finished = true;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		/*
			4) Manda PLAN una sola vez con total global.
		*/
		if (!st->planSent)
		{
			GX_SendPlan(pSocket, st);
			st->planSent = true;
			st->queueIndex = 0;
			st->nextTick = tick + 500;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		/*
			5) Si todavía quedan archivos en la cola, abre el siguiente.
		*/
		if (st->queueIndex < (int)st->updateQueue.size())
		{
			GX_SendHttpFile(pSocket, st);

			st->queueIndex++;
			st->nextTick = tick + 100;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		/*
			6) Terminó toda la cola.
		*/
		//g_Log.Add(CLog::Blue, "[GXUpdater] All updates sent Account[%S]", pSocket->accountName);

		if (st->ownsHwidUpdate && st->hasHwidKey)
		{
			std::map<GXUpdaterHwidKey, CUserSocket*>::iterator itHwid = g_GXUpdaterActiveHwid.find(st->hwidKey);

			if (itHwid != g_GXUpdaterActiveHwid.end() && itHwid->second == pSocket)
				g_GXUpdaterActiveHwid.erase(itHwid);

			st->ownsHwidUpdate = false;
		}

		st->finished = true;

		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	/*
		7) Streaming activo.
	*/
	if (st->activeStream)
	{
		st->nextTick = tick + GX_UPDATER_SEND_INTERVAL_MS;

		if (st->activeFileIndex < 0 || st->activeFileIndex >= (int)g_GXUpdaterFiles.size())
		{
			GX_CloseStateFile(st);
			st->activeStream = false;
			st->beginSent = false;
			st->activeFileIndex = -1;
			st->queueIndex++;
			st->nextTick = tick + 1000;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		if (!GX_UpdaterCanSendByPendingWrite(pSocket, st))
		{
			st->nextTick = tick + 1000;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		const GXUpdaterFileInfo& info = g_GXUpdaterFiles[st->activeFileIndex];

		if (!st->beginSent)
		{
			GX_SendBegin(pSocket, st);
			st->beginSent = true;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		if (st->offset < info.fileSize)
		{
			int sentCount = 0;

			while (st->offset < info.fileSize && sentCount < g_GXUpdaterChunksPerTimer)
			{
				if (!GX_UpdaterCanSendByPendingWrite(pSocket, st))
					break;

				DWORD inFlight = 0;

				if (st->offset >= st->ackedOffset)
					inFlight = st->offset - st->ackedOffset;

				/*
					Si el cliente no está procesando paquetes, no va a mandar ACK.
					Entonces frenamos acá y no llenamos pending write.
				*/
				if (inFlight >= GX_UPDATER_MAX_IN_FLIGHT_BYTES)
					break;

				if (!GX_SendChunk(pSocket, st))
				{
					GX_SendAbort(pSocket, st);
					GX_CloseStateFile(st);

					st->activeStream = false;
					st->beginSent = false;
					st->activeFileIndex = -1;
					st->queueIndex++;
					st->nextTick = tick + 1000;

					LeaveCriticalSection(&g_GXUpdaterLock);
					return;
				}

				sentCount++;
			}

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		if (st->ackedOffset < info.fileSize)
		{
			st->nextTick = tick + GX_UPDATER_SEND_INTERVAL_MS;

			LeaveCriticalSection(&g_GXUpdaterLock);
			return;
		}

		GX_SendEnd(pSocket, st);

		//g_Log.Add(CLog::Blue, "[GXUpdater] Finished Send Account[%S] File[%S]",	pSocket->accountName, info.fileName.c_str());

		GX_CloseStateFile(st);

		st->activeStream = false;
		st->beginSent = false;
		st->activeFileIndex = -1;
		st->queueIndex++;
		st->nextTick = tick + 1000;

		LeaveCriticalSection(&g_GXUpdaterLock);
		return;
	}

	LeaveCriticalSection(&g_GXUpdaterLock);
}

bool CPHClientUpdaterPacket(CUserSocket* pSocket, const unsigned char* packet)
{
	guard;

	if (!GX_ClientUpdaterServer_IsEnabled())
	{
		unguard;
		return false;
	}

	UINT command = 0;
	packet = Disassemble(packet, "d", &command);

	if (command == GX_UPDATER_CHECK_REPLY)
	{
		UINT requestId = 0;
		UINT clientSize = 0;

		WCHAR fileName[260] = { 0 };
		WCHAR clientMd5[64] = { 0 };

		Disassemble(
			packet,
			"dSdS",
			&requestId,
			sizeof(fileName),
			fileName,
			&clientSize,
			sizeof(clientMd5),
			clientMd5
		);

		GX_OnCheckReply(
			pSocket,
			requestId,
			fileName,
			clientSize,
			clientMd5
		);
	}
	else if (command == GX_UPDATER_ACK)
{
	UINT updateId = 0;
	UINT ackOffset = 0;

	Disassemble(
		packet,
		"dd",
		&updateId,
		&ackOffset
	);

	GX_OnAck(
		pSocket,
		updateId,
		ackOffset
	);
}

	unguard;
	return false;
}