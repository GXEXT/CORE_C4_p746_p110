#include "StdAfx.h"
#include "TeamArenaEvent.h"
#include "PlayerAction.h"
#include "TerritoryData.h"
#include "Parser.h"
#include "HTMLCacheManager.h"
#include "HtmlCache.h"
#include "ClanTournament.h"

extern TCHAR g_CustomConfigFile[];

TeamArenaEvent g_TeamArenaEvent;


/*
TeamArenaEvent.ini


[TEAM_ARENA]
Enabled=1
RegistrationOpen=1
HWIDCheck=0
EntryPerMember=1
PrepareTime=60
FightTime=600
DeadConfirmTime=10
EntryItemId=57
EntryItemCount=1000
RewardItemId=4037
RewardItemCount=1
AllowedModes=1/2/3/4/5/6/7/8/9
ArenaCount=5
ReturnPos=83013/149100/-3464
QueueMessage=Tu equipo quedo en cola para Team Arena.
StartMessage=Team Arena: $team1 VS $team2
FightMessage=Team Arena: La pelea ha comenzado!
WinMessage=Team Arena: El equipo de $leader ha ganado!
DrawMessage=Team Arena: La pelea termino en empate.
OpenMessage=Team Arena abierto.
ClosedMessage=Team Arena cerrado.

[TEAM_ARENA_ARENA_1]
ArenaId=1
Team1Pos=-21453/-21058/-3051
Team2Pos=-20254/-21058/-3051

[TEAM_ARENA_ARENA_2]
ArenaId=2
Team1Pos=-110508/-218674/-3357
Team2Pos=-109311/-218674/-3357

[TEAM_ARENA_ARENA_3]
ArenaId=3
Team1Pos=-120939/-225041/-3357
Team2Pos=-119718/-225041/-3357

[TEAM_ARENA_ARENA_4]
ArenaId=4
Team1Pos=-127235/-218275/-3357
Team2Pos=-126041/-218275/-3357

[TEAM_ARENA_ARENA_5]
ArenaId=5
Team1Pos=-115162/-213201/-3357
Team2Pos=-113968/-213201/-3357


[TEAM_ARENA_SCHEDULE_1]
Enabled=1
DayFlag=1111111
StartHour=22
StartMinute=0
EndHour=23
EndMinute=59

[TEAM_ARENA_SCHEDULE_2]
Enabled=1
DayFlag=1111111
StartHour=22
StartMinute=0
EndHour=23
EndMinute=59

[TEAM_ARENA_SCHEDULE_3]
Enabled=1
DayFlag=1111111
StartHour=22
StartMinute=0
EndHour=23
EndMinute=59

[TEAM_ARENA_SCHEDULE_4]
Enabled=1
DayFlag=1111111
StartHour=22
StartMinute=0
EndHour=23
EndMinute=59

[TEAM_ARENA_SCHEDULE_5]
Enabled=1
DayFlag=1111111
StartHour=22
StartMinute=0
EndHour=23
EndMinute=59


//begin_ex Type=EVENT_TEAM_PVP_ZONE ArenaId=1 Points={{-23711;-23873;-3584;-584};{-18274;-23939;-3584;-584};{-18142;-18304;-3584;-584};{-23711;-18370;-3584;-584}} end_ex
//begin_ex Type=EVENT_TEAM_PVP_ZONE ArenaId=2 Points={{-112716;-221280;-3516;-516};{-107244;-221276;-3516;-516};{-107168;-215860;-3516;-516};{-112704;-215852;-3516;-516}} end_ex
//begin_ex Type=EVENT_TEAM_PVP_ZONE ArenaId=3 Points={{-123047;-227790;-3516;-516};{-117575;-227786;-3516;-516};{-117499;-222370;-3516;-516};{-123035;-222362;-3516;-516}} end_ex
//begin_ex Type=EVENT_TEAM_PVP_ZONE ArenaId=4 Points={{-129398;-220929;-3516;-516};{-123926;-220925;-3516;-516};{-123850;-215509;-3516;-516};{-129386;-215501;-3516;-516}} end_ex
//begin_ex Type=EVENT_TEAM_PVP_ZONE ArenaId=5 Points={{-117284;-215978;-3516;-516};{-111812;-215974;-3516;-516};{-111736;-210558;-3516;-516};{-117272;-210550;-3516;-516}} end_ex


*/

// ======================================================================
// Structs
// ======================================================================

TeamArenaEvent::Loc::Loc() : x(0), y(0), z(0)
{
}

TeamArenaEvent::TeamMember::TeamMember() : charId(0)
{
}

TeamArenaEvent::TeamData::TeamData()
{
	teamId = 0;
	leaderId = 0;
	modeSize = 0;
	inMatch = FALSE;
	matchId = 0;
	registerTime = 0;
}

TeamArenaEvent::MatchData::MatchData()
{
	matchId = 0;
	arenaId = 0;
	team1Id = 0;
	team2Id = 0;
	modeSize = 0;
	state = MS_NONE;
	stateTime = 0;
	team1AllDeadSince = 0;
	team2AllDeadSince = 0;
	winner = 0;
	lastPrepareAnnounceSecond = -1;
}

// ======================================================================
// Core
// ======================================================================

TeamArenaEvent::TeamArenaEvent() : m_hasActiveMatches(FALSE)
{

}

void TeamArenaEvent::Init()
{
	m_enabled = FALSE;
	m_hwidCheck = FALSE;
	m_entryPerMember = TRUE;

	m_prepareTime = 60;
	m_fightTime = 600;
	m_deadConfirmTime = 10;

	m_entryItemId = 0;
	m_entryItemCount = 0;

	m_rewardItemId = 0;
	m_rewardItemCount = 0;

	m_nextTeamId = 1;
	m_nextMatchId = 1;

	m_returnPos = Loc();

	m_allowedModes.clear();
	m_teams.clear();
	m_arenas.clear();
	m_matches.clear();
	m_hasActiveMatches = FALSE;

	m_registrationOpen = FALSE;
	m_registrationOpenDefault = FALSE;
	m_schedules.clear();

	m_msgQueue = L"Tu equipo quedo en cola para Team Arena.";
	m_msgStart = L"Team Arena: $team1 VS $team2";
	m_msgFight = L"Team Arena: La pelea ha comenzado!";
	m_msgWin = L"Team Arena: El equipo de $leader ha ganado!";
	m_msgDraw = L"Team Arena: La pelea termino en empate.";
	m_msgOpen = L"Team Arena abierto.";
	m_msgClosed = L"Team Arena cerrado.";

	m_bufferNpcClassId = 0;

	LoadINI();
}

	TCHAR g_TeamEventConfigFile[260];

void TeamArenaEvent::LoadINI()
{
	g_Log.Add(CLog::Blue, "[Load TeamArenaEvent]");


	GetCurrentDirectory(MAX_PATH,g_TeamEventConfigFile);

	lstrcat(g_TeamEventConfigFile, m_ConfigsIlExt);

	lstrcat(g_TeamEventConfigFile, TEXT("\\TeamArenaEvent.ini"));


	TCHAR sTemp[8192];
	memset(sTemp, 0, sizeof(sTemp));

	m_enabled = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("Enabled"), 1, g_TeamEventConfigFile);
	m_registrationOpenDefault = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("RegistrationOpen"), 1, g_TeamEventConfigFile);
	m_registrationOpen = m_registrationOpenDefault;
	m_hwidCheck = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("HWIDCheck"), 1, g_TeamEventConfigFile);
	m_entryPerMember = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("EntryPerMember"), 1, g_TeamEventConfigFile);


	m_AnnounceGeneral = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("AnnounceGeneral"), 0, g_TeamEventConfigFile);

	m_prepareTime = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("PrepareTime"), 60, g_TeamEventConfigFile);
	m_fightTime = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("FightTime"), 600, g_TeamEventConfigFile);
	m_deadConfirmTime = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("DeadConfirmTime"), 10, g_TeamEventConfigFile);

	m_entryItemId = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("EntryItemId"), 0, g_TeamEventConfigFile);
	m_entryItemCount = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("EntryItemCount"), 0, g_TeamEventConfigFile);

	m_rewardItemId = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("RewardItemId"), 0, g_TeamEventConfigFile);
	m_rewardItemCount = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("RewardItemCount"), 0, g_TeamEventConfigFile);

	m_rewardTieItemId = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("RewardTieItemId"), 0, g_TeamEventConfigFile);
	m_rewardTieItemCount = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("RewardTieItemCount"), 0, g_TeamEventConfigFile);



	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("QueueMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgQueue = sTemp;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("StartMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgStart = sTemp;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("FightMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgFight = sTemp;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("WinMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgWin = sTemp;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("DrawMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgDraw = sTemp;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("OpenMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgOpen = sTemp;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("ClosedMessage"), 0, sTemp, 8192, g_TeamEventConfigFile))
		m_msgClosed = sTemp;

	m_bufferNpcClassId = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("BufferNpcClassId"), 0, g_TeamEventConfigFile);

	LoadModes();
	LoadReturnPos();
	LoadArenas();
	LoadSchedules();
}

void TeamArenaEvent::LoadSchedules()
{
	m_schedules.clear();

	INT32 count = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("ScheduleCount"), 0, g_TeamEventConfigFile);

	for(INT32 n = 1; n <= count; n++)
	{
		std::wstringstream sectionStream;
		sectionStream << L"TEAM_ARENA_SCHEDULE_" << n;
		std::wstring section = sectionStream.str();

		ScheduleInfo info;
		info.enabled = GetPrivateProfileInt(section.c_str(), _T("Enabled"), 0, g_TeamEventConfigFile);

		UINT dayFlag = GetPrivateProfileInt(section.c_str(), _T("DayFlag"), 0, g_TeamEventConfigFile);
		for(UINT i = 0; i < 7; i++)
		{
			info.dayFlag[i] = ((dayFlag % 10) == 1);
			dayFlag /= 10;
		}

		info.startHour   = GetPrivateProfileInt(section.c_str(), _T("StartHour"), 0, g_TeamEventConfigFile);
		info.startMinute = GetPrivateProfileInt(section.c_str(), _T("StartMinute"), 0, g_TeamEventConfigFile);
		info.endHour     = GetPrivateProfileInt(section.c_str(), _T("EndHour"), 0, g_TeamEventConfigFile);
		info.endMinute   = GetPrivateProfileInt(section.c_str(), _T("EndMinute"), 0, g_TeamEventConfigFile);

		m_schedules.push_back(info);
	}

	g_Log.Add(CLog::Blue, "[%s] Loaded [%d] schedules.", __FUNCTION__, (INT32)m_schedules.size());
}

BOOL TeamArenaEvent::IsRegistrationTime()
{
	if(m_schedules.empty())
		return m_registrationOpenDefault;

	time_t rawtime;
	time(&rawtime);

	tm ti;
	localtime_s(&ti, &rawtime);

	for(UINT i = 0; i < m_schedules.size(); i++)
	{
		ScheduleInfo& info = m_schedules[i];

		if(!info.enabled)
			continue;

		if(!info.dayFlag[ti.tm_wday])
			continue;

		INT32 nowMinutes   = ti.tm_hour * 60 + ti.tm_min;
		INT32 startMinutes = info.startHour * 60 + info.startMinute;
		INT32 endMinutes   = info.endHour * 60 + info.endMinute;

		if(startMinutes < endMinutes)
		{
			if(nowMinutes >= startMinutes && nowMinutes < endMinutes)
				return TRUE;
		}
		else if(startMinutes > endMinutes)
		{
			if(nowMinutes >= startMinutes || nowMinutes < endMinutes)
				return TRUE;
		}
	}

	return FALSE;
}

void TeamArenaEvent::TimerExpired()
{
	guard;

	if(!m_enabled)
	{
		unguard;
		return;
	}

	CSAutoLock combatEventStartLock(g_CombatEventStartLock);
	CSAutoLock teamArenaLock(m_Lock);

	BOOL oldRegistrationOpen = m_registrationOpen;
	m_registrationOpen = IsRegistrationTime();

	if(oldRegistrationOpen != m_registrationOpen)
	{
		if(m_registrationOpen)
			g_Log.Add(CLog::Blue, "[TeamArenaEvent] Registration opened by schedule.");
		else
			g_Log.Add(CLog::Blue, "[TeamArenaEvent] Registration closed by schedule.");
	}

	CleanupInvalidQueuedTeams();
	if(!g_ClanTournament.IsActive())
		TryStartMatches();
	ProcessMatches();

	unguard;
}

INT32 TeamArenaEvent::GetRegisteredUsersCount(INT32 mode, BOOL onlyQueued)
{
	if(mode < 1 || mode > 9)
		return 0;

	INT32 count = 0;

	m_Lock.Enter();

	for(UINT i = 0; i < m_teams.size(); i++)
	{
		if(m_teams[i].modeSize != mode)
			continue;

		if(onlyQueued && m_teams[i].inMatch)
			continue;

		count += (INT32)m_teams[i].members.size();
	}

	m_Lock.Leave();

	return count;
}

INT32 TeamArenaEvent::GetRegisteredTeamsCount(INT32 mode, BOOL onlyQueued)
{
	if(mode < 1 || mode > 9)
		return 0;

	INT32 count = 0;

	m_Lock.Enter();

	for(UINT i = 0; i < m_teams.size(); i++)
	{
		if(m_teams[i].modeSize != mode)
			continue;

		if(onlyQueued && m_teams[i].inMatch)
			continue;

		count++;
	}

	m_Lock.Leave();

	return count;
}

void TeamArenaEvent::DecoratePartyEventHtml(std::wstring& html)
{
	for(INT32 mode = 1; mode <= 9; mode++)
	{
		std::wstringstream sPh;
		sPh << L"<?MODE_" << mode << L"_COUNT?>";

		INT32 count = GetRegisteredTeamsCount(mode, TRUE);
		html = Utils::ReplaceString(html, sPh.str().c_str(), Utils::IntToWString(count).c_str(), true);
	}
}

bool TeamArenaEvent::Bypass(User* pUser, std::wstring wBypass)
{
	if(!pUser || !pUser->ValidUser())
		return false;

	if(wBypass.find(L"team_arena_register?") == 0)
	{
		INT32 mode = Parser::GetBypassValueInt(wBypass.c_str(), L"mode");
		Register(pUser, mode);

		const WCHAR* pFile = g_HtmlCache.Get(L"party_event.htm");
		PlayerAction::ShowHTML(pUser, L"party_event.htm", pFile, 40000);
		return true;
	}
	else if(wBypass.find(L"team_arena_unregister?") == 0)
	{
		Unregister(pUser);
		
		const WCHAR* pFile = g_HtmlCache.Get(L"party_event.htm");
		PlayerAction::ShowHTML(pUser, L"party_event.htm", pFile, 40000);
		return true;
	}
	else if(wBypass.find(L"team_arena_open?") == 0)
	{
		if(pUser->pSD->nBuilder)
		{
			m_registrationOpenDefault = TRUE;
			m_registrationOpen = TRUE;
			pUser->SendSystemMessage(m_msgOpen.c_str());
		}
		return true;
	}
	else if(wBypass.find(L"team_arena_close?") == 0)
	{
		if(pUser->pSD->nBuilder)
		{
			m_registrationOpenDefault = FALSE;
			m_registrationOpen = FALSE;
			pUser->SendSystemMessage(m_msgClosed.c_str());
		}
		return true;
	}
	else if(wBypass.find(L"team_arena_reload?") == 0)
	{
		if(pUser->pSD->nBuilder)
		{
			LoadINI();
			pUser->SendSystemMessage(L"Team Arena recargado.");
		}
		return true;
	}
	else if(wBypass.find(L"team_arena_status?") == 0)
	{
		ShowStatus(pUser);
		return true;
	}

	return false;
}

bool TeamArenaEvent::Register(User* pUser, INT32 modeSize)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return false;
	}

	if(g_ClanTournament.IsActive())
	{
		pUser->SendSystemMessage(L"Team Arena no esta disponible mientras el torneo de clanes esta activo.");
		unguard;
		return true;
	}

	if(!m_enabled || !m_registrationOpen)
	{
		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"El evento esta cerrado.");
		pUser->pSocket->SendSystemMessage(&msg1);
		pUser->SendSystemMessage(L"El evento esta cerrado.");
		unguard;
		return true;
	}

	if(modeSize < 1 || modeSize > 9 || !IsModeAllowed(modeSize))
	{
		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"Modo invalido.");
		pUser->pSocket->SendSystemMessage(&msg1);
		pUser->SendSystemMessage(L"Modo invalido.");
		unguard;
		return true;
	}

	if(IsUserAlreadyRegistered(pUser->nDBID))
	{
		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"Ya estas registrado en Team Arena.");
		pUser->pSocket->SendSystemMessage(&msg1);
		pUser->SendSystemMessage(L"Ya estas registrado en Team Arena.");
		unguard;
		return true;
	}

	TeamData team;
	if(!BuildTeamFromUser(pUser, modeSize, team))
	{
		unguard;
		return true;
	}

	if(!ValidateTeamForQueue(team))
	{
		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"Tu equipo no cumple las condiciones para entrar.");
		pUser->pSocket->SendSystemMessage(&msg1);
		pUser->SendSystemMessage(L"Tu equipo no cumple las condiciones para entrar.");
		unguard;
		return true;
	}

	m_Lock.Enter();
	team.teamId = m_nextTeamId++;
	team.inMatch = FALSE;
	team.matchId = 0;
	team.registerTime = time(NULL);
	m_teams.push_back(team);
	m_Lock.Leave();

	SendMessageToTeam(team, m_msgQueue.c_str());

	unguard;
	return true;
}

bool TeamArenaEvent::Unregister(User* pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return false;
	}

	m_Lock.Enter();

	TeamData* pTeam = GetTeamByMember(pUser->nDBID);
	if(!pTeam)
	{
		m_Lock.Leave();

		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"No estas registrado.");
		pUser->pSocket->SendSystemMessage(&msg1);

		pUser->SendSystemMessage(L"No estas registrado.");
		unguard;
		return true;
	}

	if(pTeam->inMatch)
	{
		m_Lock.Leave();

		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"No puedes salir mientras estas peleando.");
		pUser->pSocket->SendSystemMessage(&msg1);

		pUser->SendSystemMessage(L"No puedes salir mientras estas peleando.");
		unguard;
		return true;
	}

	if(pTeam->leaderId != pUser->nDBID && !pUser->pSD->nBuilder)
	{
		m_Lock.Leave();

		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"Solo el leader puede desanotar al equipo.");
		pUser->pSocket->SendSystemMessage(&msg1);

		pUser->SendSystemMessage(L"Solo el leader puede desanotar al equipo.");
		unguard;
		return true;
	}

	UINT teamId = pTeam->teamId;
	RemoveTeamById(teamId);

	m_Lock.Leave();

	CSystemMessage msg1(SystemMessage::S1_POPUP);
	msg1.AddText(L"Equipo removido.");
	pUser->pSocket->SendSystemMessage(&msg1);

	pUser->SendSystemMessage(L"Equipo removido.");

	unguard;
	return true;
}

void TeamArenaEvent::OnDie(User* pUser, CCreature* pEnemy)
{
	guard;

	if(pUser && pUser->ValidUser())
	{
		if(pUser->pED->teamArenaMatchId > 0)
		{
			pUser->pED->teamArenaAlive = FALSE;
		}
	}

	unguard;
}

void TeamArenaEvent::OnResurrect(CCreature* pCreature)
{
	guard;

	if(pCreature && pCreature->ValidCreature())
	{
		User* pUser = pCreature->GetUser();
		if(pUser && pUser->ValidUser())
		{
			if(pUser->pED->teamArenaMatchId > 0)
			{
				pUser->pED->teamArenaAlive = TRUE;
			}
		}
	}

	unguard;
}

void TeamArenaEvent::ValidateTerritory(User* pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return;
	}

	// Solo manejar esta lógica mientras el usuario esté realmente en un match de TeamArena.
	if(pUser->pED->teamArenaMatchId <= 0)
	{
		unguard;
		return;
	}

	TerritoryData& td = pUser->pSD->pExData->territoryData;
	INT32 territoryId = td.territoryId[EVENT_TEAM_PVP_ZONE];

	INT32 arenaId = 0;
	if(territoryId > 0)
	{
		if(CEventTeamTerritory* pBaseTerritory = g_TerritoryChecker.GetTerritory(territoryId)->SafeCastEventTeamTerritory())
		{
			arenaId = pBaseTerritory->GetArenaId();
		}
	}

	BOOL validArenaZone = FALSE;

	// Solo cuenta como zona válida si el territory pertenece a la arena actual del match.
	if(territoryId > 0 && arenaId == pUser->pED->teamArenaArenaId)
	{
		validArenaZone = TRUE;
	}

	// Comportamiento igual al de PvP Zone, pero usando EVENT_TEAM_PVP_ZONE
	if(pUser->pSD->nInCustomPvpZone > 0)
	{
		if(!validArenaZone)
		{
			pUser->pSD->nInCustomPvpZone = 0;
			pUser->pED->inTeamArenaZone = FALSE;

			//pUser->SetPvPFlag();
			pUser->pSD->bGuilty = true;
			//pUser->SetUserInfoChanged();
			//pUser->SetCharInfoChanged();

//			CSystemMessage msg(2914);
//			msg.AddText(L"You have left a PvP Zone.");
//			pUser->SendSystemMessage(&msg);
		}
	}
	else
	{
		if(validArenaZone)
		{
			pUser->pSD->nInCustomPvpZone = territoryId;
			pUser->pED->inTeamArenaZone = TRUE;

			//pUser->SetPvPFlag();
			pUser->pSD->bGuilty = true;
			//pUser->SetUserInfoChanged();
			//pUser->SetCharInfoChanged();

//			CSystemMessage msg(2914);
//			msg.AddText(L"You have entered a PvP Zone.");
//			pUser->SendSystemMessage(&msg);
		}
	}

	unguard;
}

bool TeamArenaEvent::CanAttack(User* pAttacker, User* pTarget)
{
	if(!pAttacker || !pTarget)
		return true;

	if(pAttacker->pED->teamArenaMatchId > 0 &&
		pAttacker->pED->teamArenaMatchId == pTarget->pED->teamArenaMatchId)
	{
		// Nunca pegar a tu propio team
		if(pAttacker->pED->teamArenaTeamId == pTarget->pED->teamArenaTeamId)
			return false;

		// Si todavía no empezó la pelea, bloquear ataque al rival
		MatchData* pMatch = GetMatchById(pAttacker->pED->teamArenaMatchId);
		if(!pMatch || pMatch->state != MS_FIGHT)
			return false;
	}

	return true;
}



bool TeamArenaEvent::GetMatchInFight(User* pAttacker, User* pTarget)
{
	if(!pAttacker || !pTarget)
		return false;

	MatchData* pMatch = GetMatchById(pAttacker->pED->teamArenaMatchId);
	if(pMatch && pMatch->state == MS_FIGHT)
		return true;

	return false;
}

bool TeamArenaEvent::CanTarget(User* pUser, User* pTarget)
{
	if(!pUser || !pTarget)
		return true;

	if(pUser->pED->teamArenaMatchId > 0 &&
		pUser->pED->teamArenaMatchId == pTarget->pED->teamArenaMatchId)
	{
		// Solo bloquear target al rival durante preparación
		if(pUser->pED->teamArenaTeamId != pTarget->pED->teamArenaTeamId)
		{
			MatchData* pMatch = GetMatchById(pUser->pED->teamArenaMatchId);
			if(!pMatch || pMatch->state != MS_FIGHT)
				return false;
		}
	}

	return true;
}

bool TeamArenaEvent::CanUseSkill(User* pUser, User* pTarget)
{
	if(!pUser || !pTarget)
		return true;

	if(pUser->pED->teamArenaMatchId > 0 && pUser->pED->teamArenaMatchId == pTarget->pED->teamArenaMatchId)
	{
		// Solo bloquear skills ofensivos al rival durante preparación
		if(pUser->pED->teamArenaTeamId != pTarget->pED->teamArenaTeamId)
		{
			MatchData* pMatch = GetMatchById(pUser->pED->teamArenaMatchId);
			if(!pMatch || pMatch->state != MS_FIGHT)
				return false;
		}
	}

	return true;
}

// ======================================================================
// Load helpers
// ======================================================================

void TeamArenaEvent::LoadModes()
{
	m_allowedModes.clear();

	TCHAR sTemp[8192];
	memset(sTemp, 0, sizeof(sTemp));

	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("AllowedModes"), _T("1/2/3/4/5/6/7/8/9"), sTemp, 8192, g_TeamEventConfigFile))
	{
		std::wstring ws = sTemp;
		ws = Utils::ReplaceString(ws, L"/", L" ", true);

		std::wstringstream sstr;
		sstr << ws;

		INT32 mode = 0;
		while(sstr >> mode)
		{
			if(mode >= 1 && mode <= 9)
				m_allowedModes.push_back(mode);
		}
	}

	if(m_allowedModes.size() == 0)
	{
		for(INT32 n=1;n<=9;n++)
			m_allowedModes.push_back(n);
	}
}

void TeamArenaEvent::LoadReturnPos()
{
	TCHAR sTemp[8192];
	memset(sTemp, 0, sizeof(sTemp));

	if(GetPrivateProfileString(_T("TEAM_ARENA"), _T("ReturnPos"), 0, sTemp, 8192, g_TeamEventConfigFile))
	{
		std::wstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);

		std::wstringstream sstr;
		sstr << pos;
		sstr >> m_returnPos.x >> m_returnPos.y >> m_returnPos.z;
	}
}

BOOL TeamArenaEvent::IsValidLoc(const Loc& loc)
{
	return (loc.x != 0 || loc.y != 0 || loc.z != 0);
}

void TeamArenaEvent::LoadArenas()
{
	m_arenas.clear();

	INT32 arenaCount = GetPrivateProfileInt(_T("TEAM_ARENA"), _T("ArenaCount"), 1, g_TeamEventConfigFile);

	for(INT32 i=1; i<=arenaCount; i++)
	{
		std::wstringstream sectionStream;
		sectionStream << L"TEAM_ARENA_ARENA_" << i;
		std::wstring section = sectionStream.str();

		ArenaData arena;
		arena.arenaIndex = i;
		arena.arenaId = GetPrivateProfileInt(section.c_str(), _T("ArenaId"), 0, g_TeamEventConfigFile);

		LoadPos(section.c_str(), _T("Team1Pos"), arena.team1Pos);
		LoadPos(section.c_str(), _T("Team2Pos"), arena.team2Pos);

		LoadPos(section.c_str(), _T("Buffer1Pos"), arena.buffer1Pos);
		LoadPos(section.c_str(), _T("Buffer2Pos"), arena.buffer2Pos);

		if(arena.arenaId > 0)
		{
			m_arenas.push_back(arena);
		}
		else
		{
			g_Log.Add(CLog::Error, "[%s] Invalid ArenaId in section[%S]", __FUNCTION__, section.c_str());
		}
	}
}

void TeamArenaEvent::SpawnArenaBuffers(ArenaData& arena)
{
	if(m_bufferNpcClassId <= 0)
		return;

	std::map<std::wstring, std::wstring> aiParams;
	aiParams.insert(std::pair<std::wstring, std::wstring>(L"fnHi", L"buffer_npc_torneo.htm"));

	if(IsValidLoc(arena.buffer1Pos) && arena.buffer1ServerId == 0)
	{
		arena.buffer1ServerId = NpcServer::SpawnNpcEx(
			m_bufferNpcClassId,
			arena.buffer1Pos.x,
			arena.buffer1Pos.y,
			arena.buffer1Pos.z,
			aiParams
		);
	}

	if(IsValidLoc(arena.buffer2Pos) && arena.buffer2ServerId == 0)
	{
		arena.buffer2ServerId = NpcServer::SpawnNpcEx(
			m_bufferNpcClassId,
			arena.buffer2Pos.x,
			arena.buffer2Pos.y,
			arena.buffer2Pos.z,
			aiParams
		);
	}
}

void TeamArenaEvent::DespawnArenaBuffers(ArenaData& arena)
{
	if(arena.buffer1ServerId)
	{
		CNPC* pNpc = CNPC::GetNPCByServerId(&arena.buffer1ServerId);
		if(pNpc)
		{
			if(pNpc->pSD->nAlive)
				pNpc->KillNPC();
		}
		arena.buffer1ServerId = 0;
	}

	if(arena.buffer2ServerId)
	{
		CNPC* pNpc = CNPC::GetNPCByServerId(&arena.buffer2ServerId);
		if(pNpc)
		{
			if(pNpc->pSD->nAlive)
				pNpc->KillNPC();
		}
		arena.buffer2ServerId = 0;
	}
}

void TeamArenaEvent::LoadPos(const WCHAR* section, const WCHAR* key, Loc& out)
{
	TCHAR sTemp[8192];
	memset(sTemp, 0, sizeof(sTemp));

	if(GetPrivateProfileString(section, key, 0, sTemp, 8192, g_TeamEventConfigFile))
	{
		std::wstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);

		std::wstringstream sstr;
		sstr << pos;
		sstr >> out.x >> out.y >> out.z;
	}
}

// ======================================================================
// Generic helpers
// ======================================================================

bool TeamArenaEvent::IsModeAllowed(INT32 modeSize)
{
	for(UINT i=0;i<m_allowedModes.size();i++)
	{
		if(m_allowedModes[i] == modeSize)
			return true;
	}
	return false;
}

bool TeamArenaEvent::IsTeamArenaZone(INT32 zoneId)
{
	if(zoneId <= 0)
		return false;

	for(UINT i=0;i<m_arenas.size();i++)
	{
		if(m_arenas[i].arenaId == zoneId)
			return true;
	}
	return false;
}

User* TeamArenaEvent::GetUserByCharId(INT32 charId)
{
	return g_UserDB.GetUserByDBID(charId)->SafeCastUser();
}

INT32 TeamArenaEvent::GetTeamIndexById(UINT teamId)
{
	for(UINT i=0;i<m_teams.size();i++)
	{
		if(m_teams[i].teamId == teamId)
			return (INT32)i;
	}
	return -1;
}

INT32 TeamArenaEvent::GetArenaIndexById(UINT arenaId)
{
	for(UINT i=0;i<m_arenas.size();i++)
	{
		if(m_arenas[i].arenaId == arenaId)
			return (INT32)i;
	}
	return -1;
}

INT32 TeamArenaEvent::GetMatchIndexById(UINT matchId)
{
	for(UINT i=0;i<m_matches.size();i++)
	{
		if(m_matches[i].matchId == matchId)
			return (INT32)i;
	}
	return -1;
}

TeamArenaEvent::TeamData* TeamArenaEvent::GetTeamById(UINT teamId)
{
	INT32 index = GetTeamIndexById(teamId);
	if(index >= 0)
		return &m_teams[index];
	return 0;
}

TeamArenaEvent::ArenaData* TeamArenaEvent::GetArenaById(UINT arenaId)
{
	INT32 index = GetArenaIndexById(arenaId);
	if(index >= 0)
		return &m_arenas[index];
	return 0;
}

TeamArenaEvent::MatchData* TeamArenaEvent::GetMatchById(UINT matchId)
{
	INT32 index = GetMatchIndexById(matchId);
	if(index >= 0)
		return &m_matches[index];
	return 0;
}

void TeamArenaEvent::ShowStatus(User* pUser)
{
	m_Lock.Enter();
	std::wstringstream s;
	s << L"TeamArena: queued=" << (INT32)GetQueuedTeamsCount() << L" active=" << (INT32)m_matches.size() << L" arenas=" << (INT32)m_arenas.size();
	m_Lock.Leave();

	pUser->SendSystemMessage(s.str().c_str());
}

UINT TeamArenaEvent::GetQueuedTeamsCount()
{
	UINT count = 0;
	for(UINT i=0;i<m_teams.size();i++)
	{
		if(!m_teams[i].inMatch)
			count++;
	}
	return count;
}

void TeamArenaEvent::SendMessageToLeader(const TeamData& team, const WCHAR* wMsg)
{
	User* pLeader = GetUserByCharId(team.leaderId);
	if(pLeader && pLeader->ValidUser())
	{
		pLeader->SendSystemMessage(wMsg);
	}
}

void TeamArenaEvent::SendMessageToTeam(const TeamData& team, const WCHAR* wMsg)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			pUser->SendSystemMessage(wMsg);
		}
	}
}

void TeamArenaEvent::SendPrepareCountdown(MatchData& match, INT32 diff)
{
	if(diff <= 0)
		return;

	if(diff != 30 && diff != 10 && diff != 5 && diff != 4 && diff != 3 && diff != 2 && diff != 1)
		return;

	if(match.lastPrepareAnnounceSecond == diff)
		return;

	match.lastPrepareAnnounceSecond = diff;

	wchar_t wMsg[256] = {0};
	_snwprintf(wMsg, 255, L"La pelea comienza en %d segundo%s.", diff, (diff == 1 ? L"" : L"s"));

	BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", wMsg);

	int msgId = 0;
	BroadcastMatch(match.matchId, "chddddddddddS", 0xFE, 0x38, 1, -1, 2, 0, 0, 0, 0, 0, 1000, 0, wMsg);
}

void TeamArenaEvent::BroadcastMatch(UINT matchId, const char* format, ...)
{
	MatchData* pMatch = GetMatchById(matchId);
	if(!pMatch)
		return;

	TeamData* pTeam1 = GetTeamById(pMatch->team1Id);
	TeamData* pTeam2 = GetTeamById(pMatch->team2Id);

	if(!pTeam1 || !pTeam2)
		return;

	va_list va;
	va_start(va, format);

	char buff[8190];
	int len = Utils::VAssemble(buff, 8190, format, va);

	va_end(va);

	for(UINT i = 0; i < pTeam1->members.size(); i++)
	{
		User* pUser = GetUserByCharId(pTeam1->members[i].charId);
		if(pUser && pUser->ValidUser() && pUser->pSocket)
		{
			pUser->pSocket->Send("b", len, buff);
		}
	}

	for(UINT i = 0; i < pTeam2->members.size(); i++)
	{
		User* pUser = GetUserByCharId(pTeam2->members[i].charId);
		if(pUser && pUser->ValidUser() && pUser->pSocket)
		{
			pUser->pSocket->Send("b", len, buff);
		}
	}
}

void TeamArenaEvent::BroadcastArenaMessage(const ArenaData& arena, const WCHAR* wAnnounce)
{
	FVector pos;
	pos.x = arena.team1Pos.x;
	pos.y = arena.team1Pos.y;
	pos.z = arena.team1Pos.z;
	Utils::BroadcastToAllUser_AnnounceDist(wAnnounce, 5000, pos);
}

// ======================================================================
// Register helpers
// ======================================================================

bool TeamArenaEvent::IsUserAlreadyRegistered(INT32 charId)
{
	for(UINT i=0;i<m_teams.size();i++)
	{
		for(UINT n=0;n<m_teams[i].members.size();n++)
		{
			if(m_teams[i].members[n].charId == charId)
				return true;
		}
	}
	return false;
}

bool TeamArenaEvent::IsUserRegisteredOrActive(INT32 charId)
{
	m_Lock.Enter();
	bool result = IsUserAlreadyRegistered(charId);
	m_Lock.Leave();
	return result;
}

bool TeamArenaEvent::IsActive()
{
	return m_hasActiveMatches != FALSE;
}

TeamArenaEvent::TeamData* TeamArenaEvent::GetTeamByMember(INT32 charId)
{
	for(UINT i=0;i<m_teams.size();i++)
	{
		for(UINT n=0;n<m_teams[i].members.size();n++)
		{
			if(m_teams[i].members[n].charId == charId)
				return &m_teams[i];
		}
	}
	return 0;
}

bool TeamArenaEvent::BuildTeamFromUser(User* pUser, INT32 modeSize, TeamData& outTeam)
{
	outTeam.members.clear();
	outTeam.modeSize = modeSize;
	outTeam.leaderId = pUser->nDBID;
	outTeam.leaderName = pUser->pSD->wszName;

	if(modeSize == 1)
	{
		TeamMember m;
		m.charId = pUser->nDBID;
		m.name = pUser->pSD->wszName;
		m.hwid = pUser->pSocket->pED->longHWID.ToString();
		outTeam.members.push_back(m);
		return true;
	}

	CParty* pParty = pUser->GetParty();
	if(!pParty)
	{
		pUser->SendSystemMessage(L"Necesitas una party para este modo.");
		return false;
	}

	if(!IsPartyLeader(pUser))
	{
		pUser->SendSystemMessage(L"Solo el lider de party puede registrar al equipo.");
		return false;
	}

	std::vector<User*> partyMembers;
	if(!GetPartyMembers(pUser, partyMembers))
	{
		pUser->SendSystemMessage(L"Debes adaptar GetPartyMembers() a tu core.");
		return false;
	}

	if((INT32)partyMembers.size() != modeSize)
	{
		pUser->SendSystemMessage(L"La party no tiene la cantidad exacta requerida.");
		return false;
	}

	for(UINT i=0;i<partyMembers.size();i++)
	{
		User* pMember = partyMembers[i];
		if(!pMember || !pMember->ValidUser())
		{
			pUser->SendSystemMessage(L"Hay miembros invalidos u offline.");
			return false;
		}

		TeamMember m;
		m.charId = pMember->nDBID;
		m.name = pMember->pSD->wszName;
		m.hwid = pMember->pSocket->pED->longHWID.ToString();
		outTeam.members.push_back(m);
	}

	return true;
}

bool TeamArenaEvent::ValidateTeamForQueue(const TeamData& team)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(!pUser || !pUser->ValidUser())
			return false;

		if(pUser->pSD->activateOfflineShopTime)
			return false;

		if(pUser->pSD->nIsObserver)
			return false;

		if(pUser->pED->clanTournamentMatchId > 0)
			return false;

		if(IsUserAlreadyRegistered(team.members[i].charId))
			return false;
	}

	if(m_hwidCheck)
	{
		for(UINT i=0;i<team.members.size();i++)
		{
			for(UINT n=i+1;n<team.members.size();n++)
			{
				if(team.members[i].hwid == team.members[n].hwid)
					return false;
			}
		}
	}

	return true;
}

bool TeamArenaEvent::ValidateTeamForStart(TeamData& team)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(!pUser || !pUser->ValidUser())
		{
			SendMessageToLeader(team, L"Tu equipo fue removido de la cola por miembros offline.");
			return false;
		}

		if(pUser->pSD->activateOfflineShopTime)
		{
			SendMessageToLeader(team, L"Tu equipo fue removido de la cola por offline shop.");
			return false;
		}

		if(pUser->pSD->nIsObserver)
		{
			SendMessageToLeader(team, L"Tu equipo fue removido de la cola por observer mode.");
			return false;
		}

		if(pUser->pED->clanTournamentMatchId > 0)
		{
			SendMessageToLeader(team, L"Tu equipo fue removido porque un miembro entro al torneo de clanes.");
			return false;
		}
	}

	if(m_entryItemId > 0 && m_entryItemCount > 0)
	{
		if(m_entryPerMember)
		{
			for(UINT i=0;i<team.members.size();i++)
			{
				User* pUser = GetUserByCharId(team.members[i].charId);
				if(!pUser->inventory.HaveItemByClassID(m_entryItemId, m_entryItemCount))
				{
					SendMessageToLeader(team, L"Un miembro no tiene los items de inscripcion.");
					return false;
				}
			}
		}
		else
		{
			User* pLeader = GetUserByCharId(team.leaderId);
			if(!pLeader || !pLeader->ValidUser() || !pLeader->inventory.HaveItemByClassID(m_entryItemId, m_entryItemCount))
			{
				SendMessageToLeader(team, L"El lider no tiene los items de inscripcion.");
				return false;
			}
		}
	}

	return true;
}

bool TeamArenaEvent::ChargeEntry(TeamData& team)
{
	if(m_entryItemId <= 0 || m_entryItemCount <= 0)
		return true;

	if(m_entryPerMember)
	{
		for(UINT i=0;i<team.members.size();i++)
		{
			User* pUser = GetUserByCharId(team.members[i].charId);
			if(!pUser || !pUser->ValidUser())
				return false;

			if(!pUser->DeleteItemInInventory(m_entryItemId, m_entryItemCount))
				return false;
		}
	}
	else
	{
		User* pLeader = GetUserByCharId(team.leaderId);
		if(!pLeader || !pLeader->ValidUser())
			return false;

		if(!pLeader->DeleteItemInInventory(m_entryItemId, m_entryItemCount))
			return false;
	}

	return true;
}

void TeamArenaEvent::RefundEntry(TeamData& team)
{
	if(m_entryItemId <= 0 || m_entryItemCount <= 0)
		return;

	if(m_entryPerMember)
	{
		for(UINT i=0;i<team.members.size();i++)
		{
			User* pUser = GetUserByCharId(team.members[i].charId);
			if(pUser && pUser->ValidUser())
			{
				pUser->AddItemToInventory(m_entryItemId, m_entryItemCount);
			}
		}
	}
	else
	{
		User* pLeader = GetUserByCharId(team.leaderId);
		if(pLeader && pLeader->ValidUser())
		{
			pLeader->AddItemToInventory(m_entryItemId, m_entryItemCount);
		}
	}
}

void TeamArenaEvent::RewardTeam(const TeamData& team)
{
	if(m_rewardItemId <= 0 || m_rewardItemCount <= 0)
		return;

	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			pUser->AddItemToInventory(m_rewardItemId, m_rewardItemCount);
		}
	}
}

void TeamArenaEvent::RewardTeamTie(const TeamData& team)
{
	if(m_rewardTieItemId <= 0 || m_rewardTieItemCount <= 0)
		return;

	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			pUser->AddItemToInventory(m_rewardTieItemId, m_rewardTieItemCount);
		}
	}
}


// ======================================================================
// Queue / arenas
// ======================================================================

void TeamArenaEvent::CleanupInvalidQueuedTeams()
{
	for(UINT i=0;i<m_teams.size();)
	{
		if(m_teams[i].inMatch)
		{
			i++;
			continue;
		}

		BOOL invalid = FALSE;
		for(UINT n=0;n<m_teams[i].members.size();n++)
		{
			User* pUser = GetUserByCharId(m_teams[i].members[n].charId);
			if(!pUser || !pUser->ValidUser() || pUser->pSD->activateOfflineShopTime)
			{
				invalid = TRUE;
				break;
			}
		}

		if(invalid)
		{
			SendMessageToLeader(m_teams[i], L"Equipo removido de cola por miembros invalidos.");
			m_teams.erase(m_teams.begin() + i);
		}
		else
		{
			i++;
		}
	}
}

TeamArenaEvent::ArenaData* TeamArenaEvent::GetFreeArena()
{
	for(UINT i=0;i<m_arenas.size();i++)
	{
		if(!m_arenas[i].inUse)
			return &m_arenas[i];
	}
	return 0;
}

TeamArenaEvent::TeamData* TeamArenaEvent::GetFirstQueuedTeam(INT32 modeSize, UINT excludeTeamId)
{
	for(UINT i=0;i<m_teams.size();i++)
	{
		if(!m_teams[i].inMatch && m_teams[i].modeSize == modeSize && m_teams[i].teamId != excludeTeamId)
			return &m_teams[i];
	}
	return 0;
}

void TeamArenaEvent::TryStartMatches()
{
	BOOL started = TRUE;

	while(started)
	{
		started = FALSE;

		ArenaData* pArena = GetFreeArena();
		if(!pArena)
			break;

		for(INT32 mode=1; mode<=9; mode++)
		{
			if(!IsModeAllowed(mode))
				continue;

			TeamData* pTeam1 = GetFirstQueuedTeam(mode, 0);
			if(!pTeam1)
				continue;

			TeamData* pTeam2 = GetFirstQueuedTeam(mode, pTeam1->teamId);
			if(!pTeam2)
				continue;

			if(StartMatch(*pArena, *pTeam1, *pTeam2))
			{
				started = TRUE;
				break;
			}
		}
	}
}

std::wstring TeamArenaEvent::GetTeamMembersList(const TeamData& team)
{
	std::wstringstream ss;

	for(UINT i = 0; i < team.members.size(); i++)
	{
		if(i > 0)
			ss << L", ";

		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			ss << pUser->pSD->wszName;
		}
		else
		{
			// Si tu estructura members guarda el nombre, úsalo acá.
			// Ejemplo:
			// ss << team.members[i].name;

			ss << L"Unk";
		}
	}

	return ss.str();
}

bool TeamArenaEvent::StartMatch(ArenaData& arena, TeamData& team1, TeamData& team2)
{
	if(!ValidateTeamForStart(team1))
	{
		RemoveTeamById(team1.teamId);
		return false;
	}

	if(!ValidateTeamForStart(team2))
	{
		RemoveTeamById(team2.teamId);
		return false;
	}

	if(!ChargeEntry(team1))
	{
		SendMessageToLeader(team1, L"No se pudo cobrar la inscripcion.");
		RemoveTeamById(team1.teamId);
		return false;
	}

	if(!ChargeEntry(team2))
	{
		RefundEntry(team1);
		SendMessageToLeader(team2, L"No se pudo cobrar la inscripcion.");
		RemoveTeamById(team2.teamId);
		return false;
	}

	MatchData match;
	match.matchId = m_nextMatchId++;
	match.arenaId = arena.arenaId;
	match.team1Id = team1.teamId;
	match.team2Id = team2.teamId;
	match.modeSize = team1.modeSize;
	match.state = MS_PREPARE;
	match.stateTime = time(NULL);
	match.team1AllDeadSince = 0;
	match.team2AllDeadSince = 0;
	match.winner = 0;

	m_matches.push_back(match);
	m_hasActiveMatches = TRUE;

	arena.inUse = TRUE;
	arena.matchId = match.matchId;

	team1.inMatch = TRUE;
	team1.matchId = match.matchId;

	team2.inMatch = TRUE;
	team2.matchId = match.matchId;

	TeleportTeam(team1, arena.team1Pos, match.matchId, team1.teamId, 1, team1.modeSize, arena.arenaId);
	TeleportTeam(team2, arena.team2Pos, match.matchId, team2.teamId, 2, team2.modeSize, arena.arenaId);

	SpawnArenaBuffers(arena);

//	std::wstring announce = m_msgStart;
//	announce = Utils::ReplaceString(announce, L"$team1", team1.leaderName, true);
//	announce = Utils::ReplaceString(announce, L"$team2", team2.leaderName, true);
//	BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", announce.c_str());


	std::wstring team1Names = GetTeamMembersList(team1);
	std::wstring team2Names = GetTeamMembersList(team2);

	std::wstring announce;

	if(team1.members.size() > 1 || team2.members.size() > 1)
	{
		announce = L"2902;;;Team Arena: " + team1Names + L" VS " + team2Names;
	}
	else
	{
		announce = L"2902;;;Team Arena: " + team1.leaderName + L" VS " + team2.leaderName;
	}

//	BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", announce.c_str());

	if(m_AnnounceGeneral)
		Utils::BroadcastToAllUser_Announce(announce.c_str());

	return true;
}

void TeamArenaEvent::TeleportTeam(TeamData& team, const Loc& pos, UINT matchId, UINT teamId, INT32 side, INT32 modeSize, INT32 zoneId)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			INT32 offsetX = ((INT32)i % 3) * 60;
			INT32 offsetY = ((INT32)i / 3) * 60;

			if(side == 2)
				offsetX = -offsetX;

			pUser->pED->teamArenaMatchId = matchId;
			pUser->pED->teamArenaTeamId = teamId;
			pUser->pED->teamArenaSide = side;
			pUser->pED->teamArenaMode = modeSize;
			pUser->pED->teamArenaArenaId = zoneId;
			pUser->pED->teamArenaLocked = TRUE;
			pUser->pED->teamArenaAlive = TRUE;
			pUser->pED->inTeamArenaZone = FALSE;

			pUser->pSD->teamType = side; // 1 para team1, 2 para team2

			if(pUser->pSD->nIsObserver)
				PlayerAction::ObserverEnd(pUser);

			pUser->ResetSkillReuse();
			pUser->ResurrectedBy(pUser, 100);
			PlayerAction::OnTeleportToLocation(pUser, pos.x + offsetX, pos.y + offsetY, pos.z, false);
			pUser->SetUserInfoChanged();
			pUser->SetCharInfoChanged();
		}
	}
}

// ======================================================================
// Match process
// ======================================================================

void TeamArenaEvent::ProcessMatches()
{
	time_t currentTime = time(NULL);

	for(UINT i=0;i<m_matches.size();)
	{
		MatchData& match = m_matches[i];

		ArenaData* pArena = GetArenaById(match.arenaId);
		TeamData* pTeam1 = GetTeamById(match.team1Id);
		TeamData* pTeam2 = GetTeamById(match.team2Id);

		if(!pArena || !pTeam1 || !pTeam2)
		{
			ForceRemoveBrokenMatch(match.matchId);
			continue;
		}

		if(match.state == MS_PREPARE)
		{
			time_t diff = (match.stateTime + m_prepareTime) - currentTime;

			SendPrepareCountdown(match, (INT32)diff);

			if(diff <= 0)
			{
				DespawnArenaBuffers(*pArena);

				UnlockTeam(*pTeam1);
				UnlockTeam(*pTeam2);
				match.state = MS_FIGHT;
				match.stateTime = currentTime;
				BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", m_msgFight.c_str());

				int msgId = 0;
				BroadcastMatch(match.matchId, "chddddddddddS", 0xFE, 0x38, 1, -1, 2, 0, 0, 0, 0, 0, 1000, 0, m_msgFight.c_str());

			}
			i++;
		}
		else if(match.state == MS_FIGHT)
		{
			RefreshAliveState(*pTeam1, match.matchId, pArena->arenaId);
			RefreshAliveState(*pTeam2, match.matchId, pArena->arenaId);

			if((match.stateTime + m_fightTime) <= currentTime)
			{
				FinishMatch(match.matchId, 3);
				continue;
			}

			INT32 winner = EvaluateWinner(match, *pTeam1, *pTeam2, currentTime);

			if(winner != 0)
			{
				FinishMatch(match.matchId, winner);
				continue;
			}

			i++;
		}
		else
		{
			i++;
		}
	}
}

void TeamArenaEvent::UnlockTeam(TeamData& team)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			pUser->pED->teamArenaLocked = FALSE;
		}
	}
}

void TeamArenaEvent::RefreshAliveState(TeamData& team, UINT matchId, INT32 zoneId)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			if(IsUserAliveInMatch(pUser, matchId, zoneId))
				pUser->pED->teamArenaAlive = TRUE;
			else
				pUser->pED->teamArenaAlive = FALSE;
		}
	}
}

bool TeamArenaEvent::IsUserAliveInMatch(User* pUser, UINT matchId, INT32 zoneId)
{
	if(!pUser || !pUser->ValidUser())
		return false;

	if(pUser->pED->teamArenaMatchId != (INT32)matchId)
		return false;

	if(!pUser->pED->inTeamArenaZone)
		return false;

	if(pUser->pED->teamArenaArenaId != zoneId)
		return false;

	if(!pUser->pSD->nAlive)
		return false;

	if((INT32)pUser->pSD->fHP <= 0)
		return false;

	return true;
}

INT32 TeamArenaEvent::CountAliveMembers(const TeamData& team)
{
	INT32 count = 0;
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser() && pUser->pED->teamArenaAlive)
			count++;
	}
	return count;
}

INT32 TeamArenaEvent::EvaluateWinner(MatchData& match, TeamData& team1, TeamData& team2, time_t currentTime)
{
	INT32 alive1 = CountAliveMembers(team1);
	INT32 alive2 = CountAliveMembers(team2);

	if(alive1 > 0)
		match.team1AllDeadSince = 0;
	else if(match.team1AllDeadSince == 0)
		match.team1AllDeadSince = currentTime;

	if(alive2 > 0)
		match.team2AllDeadSince = 0;
	else if(match.team2AllDeadSince == 0)
		match.team2AllDeadSince = currentTime;

	if(alive1 <= 0 && alive2 <= 0)
	{
		if(match.team1AllDeadSince > 0 && match.team2AllDeadSince > 0)
		{
			if((currentTime - match.team1AllDeadSince) >= m_deadConfirmTime &&
			   (currentTime - match.team2AllDeadSince) >= m_deadConfirmTime)
			{
				return 3;
			}
		}
		return 0;
	}

	if(alive1 <= 0 && match.team1AllDeadSince > 0)
	{
		if((currentTime - match.team1AllDeadSince) >= m_deadConfirmTime)
			return 2;
	}

	if(alive2 <= 0 && match.team2AllDeadSince > 0)
	{
		if((currentTime - match.team2AllDeadSince) >= m_deadConfirmTime)
			return 1;
	}

	return 0;
}

// ======================================================================
// Finish / cleanup
// ======================================================================

void TeamArenaEvent::FinishMatch(UINT matchId, INT32 winner)
{
	INT32 matchIndex = GetMatchIndexById(matchId);
	if(matchIndex < 0)
		return;

	MatchData match = m_matches[matchIndex];

	INT32 arenaIndex = GetArenaIndexById(match.arenaId);
	INT32 team1Index = GetTeamIndexById(match.team1Id);
	INT32 team2Index = GetTeamIndexById(match.team2Id);

	if(arenaIndex < 0 || team1Index < 0 || team2Index < 0)
	{
		ForceRemoveBrokenMatch(matchId);
		return;
	}

	ArenaData arena = m_arenas[arenaIndex];
	TeamData team1 = m_teams[team1Index];
	TeamData team2 = m_teams[team2Index];

	if(winner == 1)
	{
		RewardTeam(team1);
		std::wstring msg = m_msgWin;
		msg = Utils::ReplaceString(msg, L"$leader", team1.leaderName, true);
		BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", msg.c_str());

		int msgId = 0;
		BroadcastMatch(match.matchId, "chddddddddddS", 0xFE, 0x38, 1, -1, 2, 0, 0, 0, 0, 0, 1000, 0, msg.c_str());
	}
	else if(winner == 2)
	{
		RewardTeam(team2);
		std::wstring msg = m_msgWin;
		msg = Utils::ReplaceString(msg, L"$leader", team2.leaderName, true);
		BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", msg.c_str());

		int msgId = 0;
		BroadcastMatch(match.matchId, "chddddddddddS", 0xFE, 0x38, 1, -1, 2, 0, 0, 0, 0, 0, 1000, 0, msg.c_str());
	}
	else
	{
		RewardTeamTie(team1);
		RewardTeamTie(team2);
		BroadcastMatch(match.matchId, "cddSS", 0x4A, 0, 18, L"", m_msgDraw.c_str());

		int msgId = 0;
		BroadcastMatch(match.matchId, "chddddddddddS", 0xFE, 0x38, 1, -1, 2, 0, 0, 0, 0, 0, 1000, 0, m_msgDraw.c_str());
	}

	ClearTeamUsers(team1);
	ClearTeamUsers(team2);

	TeleportTeamOut(team1);
	TeleportTeamOut(team2);

	DespawnArenaBuffers(m_arenas[arenaIndex]);

	m_arenas[arenaIndex].inUse = FALSE;
	m_arenas[arenaIndex].matchId = 0;

	RemoveTeamById(team1.teamId);
	RemoveTeamById(team2.teamId);
	RemoveMatchById(match.matchId);
}

void TeamArenaEvent::TeleportTeamOut(const TeamData& team)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			PlayerAction::OnTeleportToLocation(pUser, m_returnPos.x, m_returnPos.y, m_returnPos.z, false);
			pUser->ResurrectedBy(pUser, 100);
			pUser->SetUserInfoChanged();
			pUser->SetCharInfoChanged();
		}
	}
}

void TeamArenaEvent::ClearTeamUsers(const TeamData& team)
{
	for(UINT i=0;i<team.members.size();i++)
	{
		User* pUser = GetUserByCharId(team.members[i].charId);
		if(pUser && pUser->ValidUser())
		{
			pUser->pED->teamArenaMatchId = 0;
			pUser->pED->teamArenaTeamId = 0;
			pUser->pED->teamArenaSide = 0;
			pUser->pED->teamArenaMode = 0;
			pUser->pED->teamArenaArenaId = 0;
			pUser->pED->teamArenaLocked = FALSE;
			pUser->pED->teamArenaAlive = FALSE;
			pUser->pED->inTeamArenaZone = FALSE;

			pUser->pSD->teamType = 0;

			pUser->SetUserInfoChanged();
			pUser->SetCharInfoChanged();
		}
	}
}

void TeamArenaEvent::ForceRemoveBrokenMatch(UINT matchId)
{
	INT32 matchIndex = GetMatchIndexById(matchId);
	if(matchIndex < 0)
		return;

	UINT arenaId = m_matches[matchIndex].arenaId;
	UINT team1Id = m_matches[matchIndex].team1Id;
	UINT team2Id = m_matches[matchIndex].team2Id;

	TeamData team1Copy;
	TeamData team2Copy;
	BOOL haveTeam1 = FALSE;
	BOOL haveTeam2 = FALSE;

	INT32 team1Index = GetTeamIndexById(team1Id);
	if(team1Index >= 0)
	{
		team1Copy = m_teams[team1Index];
		haveTeam1 = TRUE;
	}

	INT32 team2Index = GetTeamIndexById(team2Id);
	if(team2Index >= 0)
	{
		team2Copy = m_teams[team2Index];
		haveTeam2 = TRUE;
	}

	INT32 arenaIndex = GetArenaIndexById(arenaId);
	if(arenaIndex >= 0)
	{
		DespawnArenaBuffers(m_arenas[arenaIndex]);
		m_arenas[arenaIndex].inUse = FALSE;
		m_arenas[arenaIndex].matchId = 0;
	}

	if(haveTeam1)
	{
		ClearTeamUsers(team1Copy);
		TeleportTeamOut(team1Copy);
		RemoveTeamById(team1Id);
	}
	if(haveTeam2)
	{
		ClearTeamUsers(team2Copy);
		TeleportTeamOut(team2Copy);
		RemoveTeamById(team2Id);
	}

	RemoveMatchById(matchId);
}

void TeamArenaEvent::RemoveTeamById(UINT teamId)
{
	for(UINT i=0;i<m_teams.size();i++)
	{
		if(m_teams[i].teamId == teamId)
		{
			m_teams.erase(m_teams.begin() + i);
			return;
		}
	}
}

void TeamArenaEvent::RemoveMatchById(UINT matchId)
{
	for(UINT i=0;i<m_matches.size();i++)
	{
		if(m_matches[i].matchId == matchId)
		{
			m_matches.erase(m_matches.begin() + i);
			m_hasActiveMatches = (m_matches.empty() ? FALSE : TRUE);
			return;
		}
	}
}

// ======================================================================
// ADAPTAR A TU CORE
// ======================================================================

bool TeamArenaEvent::IsPartyLeader(User* pUser)
{
	CParty* pParty = pUser->GetParty();
	if(!pParty)
		return false;

	return (pParty->GetMaster() == pUser);
}

bool TeamArenaEvent::GetPartyMembers(User* pLeader, std::vector<User*>& members)
{
	members.clear();

	CParty* pParty = pLeader->GetParty();
	if(!pParty)
		return false;


	UserVector vUsers;
	pParty->GetAllMembersEx(vUsers);
	for(UINT n=0;n<vUsers.size();n++)
	{
		if(User *pMember = vUsers[n]->SafeCastUser())
		{
		    if(pMember && pMember->ValidUser())
		        members.push_back(pMember);
		}
	}

	return (members.size() > 0);
}
