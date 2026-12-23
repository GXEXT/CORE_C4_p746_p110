#include "StdAfx.h"
#include "SocketDB.h"
#include "AccountDB.h"
#include "IPAddress.h"
#include <string>
#include <vector>

CUserSocketDB g_SocketDB;

bool CUserSocketDB::IsCountedStatus(CSocketData::STATUS Status)
{
	// Mantengo la lógica original:
	// solo OFFLINE_SHOPPING no cuenta.
	return (Status != CSocketData::OFFLINE_SHOPPING);
}

UINT CUserSocketDB::ConvertIpAddressToRaw(CIPAddress ip)
{
	std::string s = ip.ToString();
	UINT ipRaw = inet_addr(s.c_str());

	if (ipRaw == INADDR_NONE)
	{
		if (s != "255.255.255.255")
			return 0;
	}

	return ipRaw;
}

UINT CUserSocketDB::ResolveIpKey(CUserSocket* pSocket, const CSocketData& Data)
{
	if (Data.ipRaw != 0)
		return Data.ipRaw;

	if (pSocket)
		return pSocket->addr.S_un.S_addr;

	return ConvertIpAddressToRaw(Data.ip);
}

void CUserSocketDB::IncrementIpCount_NoLock(UINT ipRaw)
{
	if (ipRaw == 0)
		return;

	IpCounterMap::iterator Iter = mIpCount.find(ipRaw);
	if (Iter == mIpCount.end())
	{
		mIpCount.insert(IpCounterMap::value_type(ipRaw, 1));
	}
	else
	{
		Iter->second++;
	}
}

void CUserSocketDB::DecrementIpCount_NoLock(UINT ipRaw)
{
	if (ipRaw == 0)
		return;

	IpCounterMap::iterator Iter = mIpCount.find(ipRaw);
	if (Iter != mIpCount.end())
	{
		Iter->second--;

		if (Iter->second <= 0)
		{
			mIpCount.erase(Iter);
		}
	}
}

size_t CUserSocketDB::GetSocketCount()
{
	size_t size = 0;

	Lock();
	size = mData.size();
	Unlock();

	return size;
}

int CUserSocketDB::GetIpCount(CIPAddress ip)
{
	return GetIpCount(ConvertIpAddressToRaw(ip));
}

int CUserSocketDB::GetIpCount(UINT ipRaw)
{
	int nCount = 0;

	if (ipRaw == 0)
		return 0;

	Lock();

	IpCounterMap::iterator Iter = mIpCount.find(ipRaw);
	if (Iter != mIpCount.end())
	{
		nCount = Iter->second;
	}

	Unlock();

	return nCount;
}

void CUserSocketDB::AddSocket(CUserSocket *pSocket, CSocketData Data)
{
	if (!pSocket)
		return;

	Lock();

	UserSocketMap::iterator Iter = mData.find(pSocket);
	if (Iter != mData.end())
	{
		if (IsCountedStatus(Iter->second.status))
		{
			DecrementIpCount_NoLock(Iter->second.ipRaw);
		}

		Data.ipRaw = ResolveIpKey(pSocket, Data);
		Iter->second = Data;

		if (IsCountedStatus(Iter->second.status))
		{
			IncrementIpCount_NoLock(Iter->second.ipRaw);
		}
	}
	else
	{
		Data.ipRaw = ResolveIpKey(pSocket, Data);
		mData.insert(UserSocketMap::value_type(pSocket, Data));

		if (IsCountedStatus(Data.status))
		{
			IncrementIpCount_NoLock(Data.ipRaw);
		}
	}

	Unlock();
}

void CUserSocketDB::DeleteSocket(CUserSocket *pSocket)
{
	bool bNotFound = false;

	Lock();

	UserSocketMap::iterator Iter = mData.find(pSocket);
	if (Iter != mData.end())
	{
		if (IsCountedStatus(Iter->second.status))
		{
			DecrementIpCount_NoLock(Iter->second.ipRaw);
		}

		mData.erase(Iter);
	}
	else
	{
		bNotFound = true;
	}

	Unlock();

	if (bNotFound)
	{
		g_Log.Add(CLog::Error, "[%s] Cannot find socket[%p]!", __FUNCTION__, pSocket);
	}
}

void CUserSocketDB::SetStatus(CUserSocket *pSocket, CSocketData::STATUS Status)
{
	Lock();

	UserSocketMap::iterator Iter = mData.find(pSocket);
	if (Iter != mData.end())
	{
		if (Iter->second.status != Status)
		{
			bool bOldCounted = IsCountedStatus(Iter->second.status);
			bool bNewCounted = IsCountedStatus(Status);

			if (bOldCounted && !bNewCounted)
			{
				DecrementIpCount_NoLock(Iter->second.ipRaw);
			}
			else if (!bOldCounted && bNewCounted)
			{
				IncrementIpCount_NoLock(Iter->second.ipRaw);
			}

			Iter->second.status = Status;
		}
	}

	Unlock();
}

CSocketData::STATUS CUserSocketDB::GetStatus(CUserSocket *pSocket)
{
	CSocketData::STATUS Status = CSocketData::IDLE;

	Lock();

	UserSocketMap::iterator Iter = mData.find(pSocket);
	if (Iter != mData.end())
	{
		Status = Iter->second.status;
	}

	Unlock();

	return Status;
}

int CUserSocketDB::GetIPnHWIDCount(UINT ip, LPBYTE lpHwid)
{
	guard;

	int nCount = 0;

	Lock();

	for (UserSocketMap::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
	{
		CUserSocket *pSocket = Iter->first;
		if (!pSocket)
			continue;

		__try
		{
			if (pSocket->addr.S_un.S_addr != ip)
				continue;

			if (Iter->second.status == CSocketData::OFFLINE_SHOPPING)
				continue;

			if (pSocket->state == 2)
				continue;

			if (!pSocket->pED)
				continue;

			if (memcmp(lpHwid, pSocket->pED->longHWID.hash, 32) != 0)
				continue;

			if (g_AccountDB.IsAdditionalBox(pSocket->accountId))
				continue;

			nCount++;
		}
		__except(EXCEPTION_EXECUTE_HANDLER)
		{
		}
	}

	Unlock();

	unguard;
	return nCount;
}

int CUserSocketDB::GetHWIDCount(LPBYTE lpHwid)
{
	guard;

	int nCount = 0;

	Lock();

	for (UserSocketMap::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
	{
		CUserSocket *pSocket = Iter->first;
		if (!pSocket)
			continue;

		__try
		{
			if (pSocket->socketStatus == 2)
				continue;

			if (Iter->second.status == CSocketData::OFFLINE_SHOPPING)
				continue;

			if (pSocket->state == 2)
				continue;

			if (!pSocket->pED)
				continue;

			if (memcmp(lpHwid, pSocket->pED->longHWID.hash, 32) != 0)
				continue;

			if (g_AccountDB.IsAdditionalBox(pSocket->accountId))
				continue;

			nCount++;
		}
		__except(EXCEPTION_EXECUTE_HANDLER)
		{
		}
	}

	Unlock();

	unguard;
	return nCount;
}

void CUserSocketDB::PrintAccountData(CIPAddress Ip, CMacAddress Mac)
{
	struct PrintEntry
	{
		SOCKET s;
		int accountId;
	};

	std::vector<PrintEntry> DataToPrint;

	Lock();

	for (UserSocketMap::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
	{
		if (Iter->second.ip == Ip && Iter->second.mac == Mac)
		{
			if (Iter->second.status != CSocketData::OFFLINE_SHOPPING &&
				Iter->second.status != CSocketData::LEAVING_WORLD)
			{
				PrintEntry e;
				e.s = Iter->first->s;
				e.accountId = Iter->first->accountId;
				DataToPrint.push_back(e);
			}
		}
	}

	Unlock();

	std::string ipStr = Ip.ToString();
	std::string macStr = Mac.ToString();

	for (size_t n = 0; n < DataToPrint.size(); n++)
	{
		g_Log.Add(CLog::Error, "IP: %s MAC: %s SOCKET: %d AccountId: %d",
			ipStr.c_str(),
			macStr.c_str(),
			DataToPrint[n].s,
			DataToPrint[n].accountId);
	}
}

void CUserSocketDB::CloseSockets(CIPAddress Ip)
{
	std::vector<CUserSocket*> ToClose;

	Lock();

	for (UserSocketMap::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
	{
		if (Iter->second.ip == Ip)
		{
			CUserSocket *pSocket = Iter->first;
			if (pSocket)
			{
				Iter->second.status = CSocketData::LEAVING_WORLD;
				ToClose.push_back(pSocket);
			}
		}
	}

	Unlock();

	for (size_t n = 0; n < ToClose.size(); n++)
	{
		ToClose[n]->Close(L"CUserSocketDB::CloseSockets");
	}
}