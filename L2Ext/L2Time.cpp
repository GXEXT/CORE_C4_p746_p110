#include "StdAfx.h"
#include "AntiDDoS.h"
#include "CursedWeaponSystem.h"
#include "PacketHandler.h"
#include "TvT.h"
#include "SocketLimiter.h"
#include "AutoAnnounce.h"
#include "DnN.h"
#include "VoteSystem.h"
#include "FractionSystem.h"
#include "ObsceneFilter.h"
#include "SchemeBuffer.h"
#include "DuelSystem.h"
#include "Auction.h"
#include "VisualArmor.h"
#include "DB.h"
#include "RaidBossStatus.h"
#include "CastleSiegeManager.h"
#include "PKPvPStatus.h"
#include "DailyPvP.h"
#include "License.h"
#include "ChatManager.h"
#include "DBNpcMaker.h"
#include "ClanPvPStatus.h"
#include "OlympiadStatus.h"
#include "EpicItems.h"
#include "Win2k12.h"
#include "ClanReputationRank.h"
#include "OfflineShopRestore.h"
#include "PvPEvents.h"
#include "ClanTournament.h"
#include "RatesDinamicos.h"
#include "PartyEvents.h"
#include "Championship.h"
#include "NpcSpawnEvent.h"
#include "ChatMobile.h"
#include "PvPRank.h"
#include "TeamArenaEvent.h"
#include "AntiRejunteAudit.h"

DWORD g_LicenseThreadId = 0;
HANDLE g_LicenseThread = 0;
bool g_BlockedLicense = false;

using namespace License;

#pragma optimize("", off)

extern INT32 g_DropSpoilEnchantArmorMaxTimeMinutes;
extern INT32 g_DropSpoilEnchantWeaponMaxTimeMinutes;
extern INT32 g_DropSpoilEnchantArmorContadorDrop;
extern INT32 g_DropSpoilEnchantWeaponContadorDrop;

extern BOOL activarAntiRejunteAudit;

DWORD WINAPI LicenseReportThread(PVOID param)
{
	VIRTUALIZER_TIGER_WHITE_START;

	CLicense::GetInstance().SendPostRequest();

	char _validReply[] = { '6', '0', '8', 'f', '4', '8', '8', '5', '9', '7', 'e', 'e', '8', 'd', 'e', '1', '8', '6', '6', '4', 'b', '9', '7', '5', 'b', '0', '4', 'd', '8', 'b', 'e', '8', 0 };

	string reply = CLicense::GetInstance().GetPostReply();
	if(reply.size() > 0)
	{
		if(reply != _validReply)
		{
			g_BlockedLicense = true;
		}
	}

	VIRTUALIZER_TIGER_WHITE_END;
	return 0;
}

void CL2Time::Initialize()
{
	g_HookManager.WriteMemoryDWORD(0xA10180, (DWORD)CL2Time::TimerExpired);
}

void CL2Time::TimerExpired(CL2Time* pL2Time, int nID)
{
	VIRTUALIZER_TIGER_WHITE_START;
	guard;

	typedef void (*f)(CL2Time*, int);
	f(0x0064AB70L)(pL2Time, nID);


	// p.ej. en tu hook de IOThread_common o en un timer del engine:
	g_ChatMobile.PumpFromEngine();


	if(nID == 1)	//tiggers every 1000 ms
	{
		if(!g_BlockedLicense)
		{
			g_CursedWeaponSystem.TimerExpired();

			g_DuelSystem.TimerExpired();

			SocketLimiter::TimerExpired();

			if(g_Config.IsSet(CConfig::ERA_SYSTEM))
			{
				g_EraSystem.TimerExpired();
			}
			if(g_Config.IsSet(CConfig::ADMIN_SOCKET))
			{
				g_TaskHandler.TimerExpired();
			}
			g_PartyWaitingList.TimerExpired();
			g_NpcMaker.TimerExpired();
			g_TvT.TimerExpired();
			g_RatesDinamicos.TimerExpired();

			g_NpcSpawnEvent.TimerExpired();
			g_PvPRankEvent.TimerExpired();

			

			g_AntiDDoS.TimerExpired();

			g_AutoAnnounce.TimerExpired();
			g_DnNSystem.TimerExpired();
			g_VoteSystem.TimerExpired();
			g_FractionSystem.TimerExpired();
			g_ObsceneFilter.TimerExpired();
			g_SchemeBuffer.TimerExpired();
			g_VisualArmor.TimerExpired();
			g_Auction.TimerExpired();
			g_RaidBossStatus.TimerExpired();
			g_CastleSiegeManager.TimerExpired();
			g_PKPvPStatus.TimerExpired();
			g_OlympiadStatus.TimerExpired();
			g_ClanPvPStatus.TimerExpired();
			g_EpicItems.TimerExpired();
			g_DailyPvP.TimerExpired();
			g_ChatManager.TimerExpired();
			g_DBNpcMaker.TimerExpired();

			g_ClanReputationRank.TimerExpired();

//			g_OfflineShopRestore.TimerExpiredSrv();

			//g_Win2k12.TimerExpired();

			g_PvPEvents.TimerExpired();
			g_ClanTournament.TimerExpired();

			g_PartyEvents.TimerExpired();

			
			g_Championship.TimerExpired();


			time_t currentTime = time(0);

			if(g_DropSpoilEnchantArmorMaxTimeMinutes > 0)
			{
				if((currentTime % g_DropSpoilEnchantArmorMaxTimeMinutes) == 0)
				{
					g_DropSpoilEnchantArmorContadorDrop = 0;
				}
			}

			if(g_DropSpoilEnchantWeaponMaxTimeMinutes)
			{
				if((currentTime % g_DropSpoilEnchantWeaponMaxTimeMinutes) == 0)
				{
					g_DropSpoilEnchantWeaponContadorDrop = 0;
				}
			}

			g_TeamArenaEvent.TimerExpired();



			static time_t g_LastAntiRejunteAuditTimerTick = 0;
			static LONG g_AntiRejunteAuditTimerRunning = 0;

			if(activarAntiRejunteAudit)
			{
				if((currentTime - g_LastAntiRejunteAuditTimerTick) >= 3)
				{
					if(InterlockedCompareExchange(&g_AntiRejunteAuditTimerRunning, 1, 0) == 0)
					{
						g_LastAntiRejunteAuditTimerTick = currentTime;

						g_AntiRejunteAudit.TimerTick();

						InterlockedExchange(&g_AntiRejunteAuditTimerRunning, 0);
					}
				}
			}


			/*if((currentTime % 60) == 0)
			{
				g_DB.RequestTestQuery();
			}
			if((currentTime % 131) == 0)
			{
				g_LicenseThread = CreateThread(0, 0, LicenseReportThread, 0, 0, &g_LicenseThreadId);
			}*/
		}
	}
	unguard;
	VIRTUALIZER_TIGER_WHITE_END;
}


#pragma optimize("", on)

CL2Time::CL2Time()
{
	pInstance = (CL2Time*)0x6F8E3A0;
}

CL2Time::~CL2Time()
{

}

void CL2Time::Init()
{
	typedef void(*f)(CL2Time*);
	f(0x646130L)(pInstance);
}

long int CL2Time::GetTime()
{
	typedef long int (*f)(CL2Time*);
	return f(0x646E90L)(pInstance);
}

bool CL2Time::IsNight()
{
	typedef bool(*f)(CL2Time*);
	return f(0x646DC0L)(pInstance);
}

void CL2Time::SetTime(UINT nTime)
{
	typedef void(*f)(INT64, UINT);
	f(0x646FD0)(0x6F8E3A0, nTime);
}
