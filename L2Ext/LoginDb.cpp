#include "stdafx.h"
#include "LoginDb.h"
#include "HookManager.h"
#include "SocketLimiter.h"

CLoginDb g_LoginDb;

extern BOOL g_NotUseFuncAcceptConnection;

void CLoginDb::Init()
{
	g_HookManager.WriteMemoryDWORD(0xBEFBF0, static_cast<UINT>(reinterpret_cast<UINT64>(CLoginDb::OnAuthRequestAboutToPlay)));
	g_HookManager.WriteJump(0x53E6CA, LoginFix);
}

void CLoginDb::SetLoginData(UINT accountId, wstring accountName)
{
	LoginData ld;
	ld.accountName = accountName;
	ld.timestamp = time(0) + 5;
	ld.used = FALSE;

	m_Lock.Enter();
	m_Accounts[accountId] = ld;
	m_Lock.Leave();
}

UINT CLoginDb::CanLogin(UINT accountId, wstring accountName)
{
	guard;
	UINT ret = 1;

	m_Lock.Enter();
	map<UINT, LoginData>::iterator it = m_Accounts.find(accountId);
	if(it!=m_Accounts.end())
	{
		LoginData& ld = it->second;
		if(/*accountName == ld.accountName */ true)
		{
			if(ld.used == FALSE)
			{
				if(ld.timestamp > time(0))
				{
					ret = 0;
				}else
				{
					ret = 3;
				}
				ld.used = TRUE;
			}else
			{
				ret = 2;
			}
		}
	}
	m_Lock.Leave();

	unguard;
	return ret;
}

bool CLoginDb::OnAuthRequestAboutToPlay(PVOID pSocket, const unsigned char* packet)
{
	guard;
	bool ret = false;

	UINT p1 = 0, p3 = 0, p4 = 0, p5 = 0, p6 = 0, p8 = 0, p9 = 0, p10 = 0;
	CHAR p2[25] = { 0 };
	BYTE p7 = 0;

	const unsigned char* p = packet;
	p = Disassemble(p, "dsddddcddd",
		&p1,
		sizeof(p2), p2,
		&p3, &p4, &p5, &p6,
		&p7,
		&p8, &p9, &p10);

	wstring accountName;
	for (UINT n = 0; n < 25; n++)
	{
		if (p2[n] != 0)
			accountName.push_back((WCHAR)p2[n]);
		else
			break;
	}

	g_LoginDb.SetLoginData(p1, accountName);

	CHAR tailStr[32] = { 0 };
	UINT clientIpRaw = 0;
	BYTE tailC1 = 0;
	BYTE tailC2 = 0;
	UINT tailD1 = 0;

	Disassemble(p, "sdccd",
		sizeof(tailStr), tailStr,
		&clientIpRaw,
		&tailC1,
		&tailC2,
		&tailD1);

	if (clientIpRaw != 0)
	{
		in_addr ia;
		ia.S_un.S_addr = clientIpRaw;
/*
		g_Log.Add(
			CLog::Blue,
			"[%s] accountId[%u] account[%S] clientIp[%u.%u.%u.%u] tailStr[%s] c1[%u] c2[%u] d1[%u]",
			__FUNCTION__,
			p1,
			accountName.c_str(),
			(UINT)ia.S_un.S_un_b.s_b1,
			(UINT)ia.S_un.S_un_b.s_b2,
			(UINT)ia.S_un.S_un_b.s_b3,
			(UINT)ia.S_un.S_un_b.s_b4,
			tailStr,
			(UINT)tailC1,
			(UINT)tailC2,
			tailD1
		);
*/
		if(!g_NotUseFuncAcceptConnection)
			AuthPassedIp_Add(clientIpRaw);
	}
	else
	{
/*		g_Log.Add(
			CLog::Error,
			"[%s] accountId[%u] account[%S] clientIpRaw[0]",
			__FUNCTION__,
			p1,
			accountName.c_str()
		);*/
	}

	typedef bool (*f)(PVOID, const unsigned char*);
	ret = ((f)0x58DF50L)(pSocket, packet);

	unguard;
	return ret;
}