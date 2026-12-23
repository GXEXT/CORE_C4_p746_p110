#pragma once

#include <map>
#include <set>
#include <winsock2.h>

class CIPAddress;

// Lista de IPs permanentes (safe/block) trabajando en UINT raw.
class CIpRawSet: private CThreadSafe
{
public:
	typedef std::set<UINT> DataMap;

	BOOL Contain(UINT ipRaw);
	BOOL Contain(CIPAddress ip);

	void AddIp(UINT ipRaw);
	void AddIp(CIPAddress ip);
	BOOL AddIp(const char* lpIp);

	void DeleteIp(UINT ipRaw);
	void DeleteIp(CIPAddress ip);

	void Clear();

private:
	UINT ConvertIpAddressToRaw(CIPAddress ip);

	DataMap mData;
};

// Bans temporales por IP, guardando expireTick en GetTickCount().
class CTimedIpRawBanList : private CThreadSafe
{
public:
	typedef std::map<UINT, DWORD> DataMap;

	BOOL Contain(UINT ipRaw);
	BOOL Contain(CIPAddress ip);

	// Devuelve TRUE si el ban era nuevo o estaba expirado.
	BOOL AddIp(UINT ipRaw, DWORD banSeconds);
	BOOL AddIp(CIPAddress ip, DWORD banSeconds);

	void DeleteIp(UINT ipRaw);
	void DeleteIp(CIPAddress ip);

	void Clear();
	void PurgeExpired();

private:
	UINT ConvertIpAddressToRaw(CIPAddress ip);

	DataMap mData;
};

extern CIpRawSet g_SafeIpList;
extern CIpRawSet g_IpBlocker;
extern CTimedIpRawBanList g_BannedIpList;