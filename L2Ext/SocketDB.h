#pragma once

#include <map>
#include <vector>

class CUserSocket;
class CIPAddress;
class CMacAddress;

class CSocketData
{
public:
	enum STATUS
	{
		IDLE = 0,
		CHAR_SELECTION_SCREEN = 1,
		IN_WORLD = 2,
		LEAVING_WORLD = 3,
		OFFLINE_SHOPPING = 4
	};

	CIPAddress ip;
	CMacAddress mac;
	UINT ipRaw;
	STATUS status;

	CSocketData() : ipRaw(0), status(IDLE)
	{
	}
};

class CUserSocketDB : private CThreadSafe
{
public:
	typedef std::map<CUserSocket*, CSocketData> UserSocketMap;
	typedef std::map<UINT, LONG> IpCounterMap;

	size_t GetSocketCount();

	int GetIpCount(CIPAddress ip);
	int GetIpCount(UINT ipRaw);

	void AddSocket(CUserSocket *pSocket, CSocketData Data);
	void DeleteSocket(CUserSocket *pSocket);
	void SetStatus(CUserSocket *pSocket, CSocketData::STATUS Status);
	CSocketData::STATUS GetStatus(CUserSocket *pSocket);

	int GetIPnHWIDCount(UINT ip, LPBYTE lpHwid);
	int GetHWIDCount(LPBYTE lpHwid);

	void PrintAccountData(CIPAddress Ip, CMacAddress Mac);
	void CloseSockets(CIPAddress Ip);

private:
	UserSocketMap mData;
	IpCounterMap mIpCount;

private:
	bool IsCountedStatus(CSocketData::STATUS Status);
	UINT ResolveIpKey(CUserSocket* pSocket, const CSocketData& Data);
	UINT ConvertIpAddressToRaw(CIPAddress ip);

	void IncrementIpCount_NoLock(UINT ipRaw);
	void DecrementIpCount_NoLock(UINT ipRaw);
};

extern CUserSocketDB g_SocketDB;