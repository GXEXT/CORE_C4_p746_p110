#include "StdAfx.h"
#include "IpRawFilter.h"
#include "IPAddress.h"
#include <string>

CIpRawSet g_SafeIpList;
CIpRawSet g_IpBlocker;
CTimedIpRawBanList g_BannedIpList;

UINT CIpRawSet::ConvertIpAddressToRaw(CIPAddress ip)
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

BOOL CIpRawSet::Contain(UINT ipRaw)
{
	BOOL found = FALSE;

	if (ipRaw == 0)
		return FALSE;

	Lock();

	DataMap::iterator Iter = mData.find(ipRaw);
	found = (Iter != mData.end());

	Unlock();

	return found;
}

BOOL CIpRawSet::Contain(CIPAddress ip)
{
	return Contain(ConvertIpAddressToRaw(ip));
}

void CIpRawSet::AddIp(UINT ipRaw)
{
	if (ipRaw == 0)
		return;

	Lock();
	mData.insert(ipRaw);
	Unlock();
}

void CIpRawSet::AddIp(CIPAddress ip)
{
	AddIp(ConvertIpAddressToRaw(ip));
}

BOOL CIpRawSet::AddIp(const char* lpIp)
{
	if (!lpIp || !lpIp[0])
		return FALSE;

	UINT ipRaw = inet_addr(lpIp);

	if (ipRaw == INADDR_NONE)
	{
		if (strcmp(lpIp, "255.255.255.255") != 0)
			return FALSE;
	}

	AddIp(ipRaw);
	return TRUE;
}

void CIpRawSet::DeleteIp(UINT ipRaw)
{
	if (ipRaw == 0)
		return;

	Lock();

	DataMap::iterator Iter = mData.find(ipRaw);
	if (Iter != mData.end())
	{
		mData.erase(Iter);
	}

	Unlock();
}

void CIpRawSet::DeleteIp(CIPAddress ip)
{
	DeleteIp(ConvertIpAddressToRaw(ip));
}

void CIpRawSet::Clear()
{
	Lock();
	mData.clear();
	Unlock();
}

UINT CTimedIpRawBanList::ConvertIpAddressToRaw(CIPAddress ip)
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

BOOL CTimedIpRawBanList::Contain(UINT ipRaw)
{
	BOOL found = FALSE;

	if (ipRaw == 0)
		return FALSE;

	DWORD now = GetTickCount();

	Lock();

	DataMap::iterator Iter = mData.find(ipRaw);
	if (Iter != mData.end())
	{
		if ((LONG)(Iter->second - now) > 0)
		{
			found = TRUE;
		}
		else
		{
			mData.erase(Iter);
		}
	}

	Unlock();

	return found;
}

BOOL CTimedIpRawBanList::Contain(CIPAddress ip)
{
	return Contain(ConvertIpAddressToRaw(ip));
}

BOOL CTimedIpRawBanList::AddIp(UINT ipRaw, DWORD banSeconds)
{
	if (ipRaw == 0)
		return FALSE;

	DWORD now = GetTickCount();
	DWORD expireTick = now + (banSeconds > 0 ? banSeconds : 1) * 1000;
	BOOL bNewBan = FALSE;

	Lock();

	DataMap::iterator Iter = mData.find(ipRaw);
	if (Iter == mData.end())
	{
		mData.insert(DataMap::value_type(ipRaw, expireTick));
		bNewBan = TRUE;
	}
	else
	{
		BOOL bWasActive = ((LONG)(Iter->second - now) > 0);

		if (!bWasActive)
		{
			Iter->second = expireTick;
			bNewBan = TRUE;
		}
		else
		{
			if ((LONG)(expireTick - Iter->second) > 0)
			{
				Iter->second = expireTick;
			}
		}
	}

	Unlock();

	return bNewBan;
}

BOOL CTimedIpRawBanList::AddIp(CIPAddress ip, DWORD banSeconds)
{
	return AddIp(ConvertIpAddressToRaw(ip), banSeconds);
}

void CTimedIpRawBanList::DeleteIp(UINT ipRaw)
{
	if (ipRaw == 0)
		return;

	Lock();

	DataMap::iterator Iter = mData.find(ipRaw);
	if (Iter != mData.end())
	{
		mData.erase(Iter);
	}

	Unlock();
}

void CTimedIpRawBanList::DeleteIp(CIPAddress ip)
{
	DeleteIp(ConvertIpAddressToRaw(ip));
}

void CTimedIpRawBanList::Clear()
{
	Lock();
	mData.clear();
	Unlock();
}

void CTimedIpRawBanList::PurgeExpired()
{
	DWORD now = GetTickCount();

	Lock();

	for (DataMap::iterator Iter = mData.begin(); Iter != mData.end(); )
	{
		if ((LONG)(Iter->second - now) <= 0)
		{
			DataMap::iterator ToErase = Iter;
			++Iter;
			mData.erase(ToErase);
		}
		else
		{
			++Iter;
		}
	}

	Unlock();
}