#include "StdAfx.h"
#include "ClanTournament.h"
#include "TerritoryData.h"
#include "PlayerAction.h"
#include "HTMLCacheManager.h"
#include "HtmlCache.h"
#include "PledgeDB.h"
#include "CPledge.h"
#include "UserDB.h"
#include "DB.h"
#include "PvPEvents.h"
#include "TeamArenaEvent.h"
#include "TvT.h"
#include "BuildCmdHandler.h"
#include "SpawnProtection.h"
#include "DuelSystem.h"
#include "PrivateStore.h"
#include "Championship.h"
#include <algorithm>
#include <set>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <ctime>

extern TCHAR g_CustomConfigFile[];

ClanTournament g_ClanTournament;
CSLock g_CombatEventStartLock;

namespace
{
	const WCHAR* CT_SECTION = L"TORNEO_CLANES";

	void CT_NormalizeList(std::wstring& value)
	{
		for(size_t n = 0; n < value.size(); n++)
		{
			if(value[n] == L'/' || value[n] == L',' || value[n] == L';' || value[n] == L'|' || value[n] == L'\t')
				value[n] = L' ';
		}
	}

	void CT_TrimRight(std::wstring& value)
	{
		while(!value.empty())
		{
			WCHAR c = value[value.size() - 1];
			if(c == L'\r' || c == L'\n' || c == L' ' || c == L'\t')
				value.erase(value.size() - 1);
			else
				break;
		}
	}

	std::wstring CT_ReadString(const WCHAR* key, const WCHAR* defaultValue)
	{
		TCHAR buffer[0x8000];
		memset(buffer, 0, sizeof(buffer));
		GetPrivateProfileString(CT_SECTION, key, defaultValue, buffer, 0x8000, g_CustomConfigFile);
		return std::wstring(buffer);
	}

	INT32 CT_ReadInt(const WCHAR* key, INT32 defaultValue)
	{
		return GetPrivateProfileInt(CT_SECTION, key, defaultValue, g_CustomConfigFile);
	}

	void CT_ReadLoc(const WCHAR* key, ClanTournamentLoc& value)
	{
		std::wstring text = CT_ReadString(key, L"0/0/0");
		CT_NormalizeList(text);
		std::wstringstream stream;
		stream << text;
		stream >> value.x >> value.y >> value.z;
	}

	BOOL CT_IsValidLoc(const ClanTournamentLoc& value)
	{
		return (value.x != 0 || value.y != 0 || value.z != 0);
	}

	BOOL CT_ParseScheduleToken(const std::wstring& token, INT32 fallbackMinute, INT32& hour, INT32& minute)
	{
		hour = 0;
		minute = 0;
		if(token.empty())
			return FALSE;

		size_t split = token.find(L':');
		if(split != std::wstring::npos)
		{
			std::wstring hourText = token.substr(0, split);
			std::wstring minuteText = token.substr(split + 1);
			WCHAR* hourEnd = NULL;
			WCHAR* minuteEnd = NULL;
			long parsedHour = wcstol(hourText.c_str(), &hourEnd, 10);
			long parsedMinute = wcstol(minuteText.c_str(), &minuteEnd, 10);
			if(hourText.empty() || minuteText.empty() || hourEnd == hourText.c_str() ||
				minuteEnd == minuteText.c_str() || *hourEnd != L'\0' || *minuteEnd != L'\0')
				return FALSE;
			hour = (INT32)parsedHour;
			minute = (INT32)parsedMinute;
		}
		else
		{
			WCHAR* hourEnd = NULL;
			long parsedHour = wcstol(token.c_str(), &hourEnd, 10);
			if(hourEnd == token.c_str() || *hourEnd != L'\0')
				return FALSE;
			hour = (INT32)parsedHour;
			minute = fallbackMinute;
		}

		return (hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59);
	}

	bool CT_RankSort(const ClanTournamentRankRow& left, const ClanTournamentRankRow& right)
	{
		if(left.points != right.points)
			return left.points > right.points;
		if(left.clanName != right.clanName)
			return left.clanName < right.clanName;
		return left.clanId < right.clanId;
	}

	BOOL CT_VectorContains(const std::vector<INT32>& values, INT32 value)
	{
		return std::find(values.begin(), values.end(), value) != values.end();
	}

	std::wstring CT_HtmlEscape(const std::wstring& value)
	{
		std::wstring escaped;
		escaped.reserve(value.size());
		for(size_t n = 0; n < value.size(); n++)
		{
			if(value[n] == L'&') escaped += L"&amp;";
			else if(value[n] == L'<') escaped += L"&lt;";
			else if(value[n] == L'>') escaped += L"&gt;";
			else if(value[n] == L'\"') escaped += L"&quot;";
			else escaped += value[n];
		}
		return escaped;
	}

	User* CT_GetUserByCharId(CObjectSP& objectSp, INT32 charId)
	{
		if(charId <= 0)
			return NULL;
		return CObjectSP::GetUserByDBID(&objectSp, charId);
	}

	User* CT_GetSkillOwner(CObjectSP& ownerSp, CCreature* pCreature)
	{
		if(!pCreature || !pCreature->ValidCreature())
			return NULL;
		User* pOwner = pCreature->SafeCastUser();
		if(pOwner && pOwner->ValidUser())
			return pOwner;
		UINT masterId = pCreature->pSD->nMasterID;
		if(masterId > 0)
		{
			CObject* pMasterObject = CObjectSP::FindObject(&ownerSp, masterId);
			pOwner = pMasterObject ? pMasterObject->SafeCastUser() : NULL;
			if(pOwner && pOwner->ValidUser())
				return pOwner;
		}
		return NULL;
	}
}

ClanTournament::ClanTournament()
{
	m_enabled = FALSE;
	m_registrationOpen = FALSE;
	m_showAnnouncements = TRUE;
	m_startWhenFull = FALSE;
	m_refundEntryOnCancel = TRUE;
	m_state = ClanTournamentStateNone;
	m_stateTime = 0;
	m_nextMatchId = 1;
	m_currentMatchId = 0;
	m_currentMatchType = ClanTournamentMatchNone;
	m_currentClan1Id = 0;
	m_currentClan2Id = 0;
	m_waitingZoneId = 0;
	m_arenaZoneId = 0;
	m_team1AllDeadSince = 0;
	m_team2AllDeadSince = 0;
	m_matchResolved = FALSE;
	m_buffer1ServerId = 0;
	m_buffer2ServerId = 0;
}

void ClanTournament::Init()
{
	m_enabled = FALSE;
	m_registrationOpen = FALSE;
	m_showAnnouncements = TRUE;
	m_startWhenFull = FALSE;
	m_refundEntryOnCancel = TRUE;

	m_state = ClanTournamentStateNone;
	m_stateTime = 0;
	m_registerTime = 300;
	m_fixtureTime = 30;
	m_betweenMatchesTime = 20;
	m_countDownTime = 30;
	m_fightTime = 0;
	m_allDeadConfirmTime = 5;
	m_finishDelay = 8;
	m_minClans = 2;
	m_maxClans = 32;
	m_minClanLevel = 0;
	m_minMembersPerClan = 1;
	m_waitingZoneId = 1;
	m_arenaZoneId = 2;
	m_formationColumns = 8;
	m_formationSpacingX = 80;
	m_formationSpacingY = 80;
	m_team1RowDirection = 1;
	m_team2RowDirection = -1;
	m_bufferNpcClassId = 0;
	m_buffer1ServerId = 0;
	m_buffer2ServerId = 0;
	m_entryItemId = 0;
	m_entryItemCount = 0;
	m_prize1ItemId = 0;
	m_prize1ItemCount = 0;
	m_prize2ItemId = 0;
	m_prize2ItemCount = 0;
	m_prize3ItemId = 0;
	m_prize3ItemCount = 0;
	m_prize4ItemId = 0;
	m_prize4ItemCount = 0;
	m_participationItemId = 0;
	m_participationItemCount = 0;
	m_rankEnabled = TRUE;
	m_rankTopCount = 20;
	m_rankPointsFirst = 10;
	m_rankPointsSecond = 6;
	m_rankPointsThird = 4;
	m_rankPointsFourth = 2;
	m_rankPointsParticipation = 1;
	m_scheduleEnabled = FALSE;
	m_lastScheduleYear = -1;
	m_lastScheduleYDay = -1;
	m_lastScheduleMinuteOfDay = -1;
	m_nextMatchId = 1;

	m_entryItemName = L"Adena";
	m_entryItemIcon = L"icon.etc_adena_i00";
	m_prizeItemName = L"Premio";
	m_prizeItemIcon = L"icon.etc_adena_i00";
	m_rankFile = L"ClanTournamentRank.txt";
	m_rankHtml = L"clan_tournament_ranking.htm";
	m_rankPlaceholder = L"<?CLAN_RANK_ROWS?>";
	m_boardHtml = L"clan_tournament.htm";
	m_fixtureHtml = L"clan_tournament_fixture.htm";
	m_fixturePlaceholder = L"<?CLAN_FIXTURE_ROWS?>";

	m_msgRegistrationOpen = L"2902;;;Torneo de Clanes: el registro esta abierto.";
	m_msgRegistrationClose = L"2902;;;Torneo de Clanes: el registro ha cerrado.";
	m_msgRegistrationRemind = L"2902;;;Torneo de Clanes: faltan [param] segundos para cerrar el registro.";
	m_msgNotEnoughClans = L"2902;;;Torneo de Clanes cancelado: no hay suficientes clanes.";
	m_msgFixtureReady = L"2902;;;Torneo de Clanes: se formo el fixture con [param] clanes.";
	m_msgNextFight = L"2902;;;Torneo de Clanes: $clan1 VS $clan2.";
	m_msgCountdown = L"2902;;;Torneo de Clanes: la pelea comienza en [param] segundos.";
	m_msgFight = L"2902;;;Torneo de Clanes: comenzo $clan1 VS $clan2.";
	m_msgWinner = L"2902;;;Torneo de Clanes: $winner gano contra $loser.";
	m_msgWalkover = L"2902;;;Torneo de Clanes: $winner avanza porque $loser no reunio los miembros requeridos en la zona.";
	m_msgBothAbsent = L"2902;;;Torneo de Clanes: $clan1 y $clan2 quedan eliminados porque ninguno reunio los miembros requeridos.";
	m_msgFreePass = L"2902;;;Torneo de Clanes: $winner pasa libre de ronda.";
	m_msgChampion = L"2902;;;Torneo de Clanes: $winner es el clan campeon.";
	m_msgEnd = L"2902;;;Torneo de Clanes finalizado.";

	ResetTournament(TRUE, FALSE);
	LoadINI();
	LoadRankPoints();

	g_Log.Add(CLog::Blue, "[ClanTournament] Enabled[%d] WaitingZone[%d] ArenaZone[%d]", m_enabled, m_waitingZoneId, m_arenaZoneId);
}

void ClanTournament::LoadINI()
{
	m_enabled = CT_ReadInt(L"Enabled", 0);
	m_showAnnouncements = CT_ReadInt(L"ShowAnnouncements", 1);
	m_startWhenFull = CT_ReadInt(L"StartWhenFull", 0);
	m_refundEntryOnCancel = CT_ReadInt(L"RefundEntryOnCancel", 1);

	m_registerTime = CT_ReadInt(L"RegisterTime", 300);
	m_fixtureTime = CT_ReadInt(L"FixtureTime", 30);
	m_betweenMatchesTime = CT_ReadInt(L"BetweenMatchesTime", 20);
	m_countDownTime = CT_ReadInt(L"CountDownTime", 30);
	m_fightTime = CT_ReadInt(L"FightTime", 0);
	m_allDeadConfirmTime = CT_ReadInt(L"AllDeadConfirmTime", 5);
	m_finishDelay = CT_ReadInt(L"FinishDelay", 8);

	if(m_registerTime < 10) m_registerTime = 10;
	if(m_fixtureTime < 0) m_fixtureTime = 0;
	if(m_betweenMatchesTime < 0) m_betweenMatchesTime = 0;
	if(m_countDownTime < 0) m_countDownTime = 0;
	if(m_fightTime < 0) m_fightTime = 0;
	if(m_allDeadConfirmTime < 1) m_allDeadConfirmTime = 1;
	if(m_finishDelay < 0) m_finishDelay = 0;

	m_minClans = CT_ReadInt(L"MinClans", 2);
	m_maxClans = CT_ReadInt(L"MaxClans", 32);
	m_minClanLevel = CT_ReadInt(L"MinClanLevel", 0);
	m_minMembersPerClan = CT_ReadInt(L"MinMembersPerClan", 1);
	if(m_minClans < 2) m_minClans = 2;
	if(m_minClans > 32) m_minClans = 32;
	if(m_maxClans < m_minClans) m_maxClans = m_minClans;
	if(m_maxClans > 32) m_maxClans = 32;
	if(m_minMembersPerClan < 1) m_minMembersPerClan = 1;

	m_waitingZoneId = CT_ReadInt(L"WaitingZoneId", 1);
	m_arenaZoneId = CT_ReadInt(L"ArenaZoneId", 2);
	CT_ReadLoc(L"ReturnPos", m_returnPos);
	CT_ReadLoc(L"Team1Pos", m_team1Pos);
	CT_ReadLoc(L"Team2Pos", m_team2Pos);
	CT_ReadLoc(L"Buffer1Pos", m_buffer1Pos);
	CT_ReadLoc(L"Buffer2Pos", m_buffer2Pos);

	m_formationColumns = CT_ReadInt(L"FormationColumns", 8);
	m_formationSpacingX = CT_ReadInt(L"FormationSpacingX", 80);
	m_formationSpacingY = CT_ReadInt(L"FormationSpacingY", 80);
	m_team1RowDirection = CT_ReadInt(L"Team1RowDirection", 1);
	m_team2RowDirection = CT_ReadInt(L"Team2RowDirection", -1);
	if(m_formationColumns < 1) m_formationColumns = 1;
	if(m_formationSpacingX < 0) m_formationSpacingX = -m_formationSpacingX;
	if(m_formationSpacingY < 0) m_formationSpacingY = -m_formationSpacingY;
	if(m_team1RowDirection == 0) m_team1RowDirection = 1;
	if(m_team2RowDirection == 0) m_team2RowDirection = -1;

	m_bufferNpcClassId = CT_ReadInt(L"BufferNpcClassId", 0);
	m_entryItemId = CT_ReadInt(L"EntryItemId", 0);
	m_entryItemCount = CT_ReadInt(L"EntryItemCount", 0);
	m_entryItemName = CT_ReadString(L"EntryItemName", L"Adena");
	m_entryItemIcon = CT_ReadString(L"EntryItemIcon", L"icon.etc_adena_i00");

	m_prize1ItemId = CT_ReadInt(L"Prize1ItemId", 0);
	m_prize1ItemCount = CT_ReadInt(L"Prize1ItemCount", 0);
	m_prize2ItemId = CT_ReadInt(L"Prize2ItemId", 0);
	m_prize2ItemCount = CT_ReadInt(L"Prize2ItemCount", 0);
	m_prize3ItemId = CT_ReadInt(L"Prize3ItemId", 0);
	m_prize3ItemCount = CT_ReadInt(L"Prize3ItemCount", 0);
	m_prize4ItemId = CT_ReadInt(L"Prize4ItemId", 0);
	m_prize4ItemCount = CT_ReadInt(L"Prize4ItemCount", 0);
	m_participationItemId = CT_ReadInt(L"ParticipationItemId", 0);
	m_participationItemCount = CT_ReadInt(L"ParticipationItemCount", 0);
	m_prizeItemName = CT_ReadString(L"PrizeItemName", L"Premio");
	m_prizeItemIcon = CT_ReadString(L"PrizeItemIcon", L"icon.etc_adena_i00");

	m_rankEnabled = CT_ReadInt(L"RankEnabled", 1);
	m_rankTopCount = CT_ReadInt(L"RankTopCount", 20);
	m_rankPointsFirst = CT_ReadInt(L"RankPointsFirst", 10);
	m_rankPointsSecond = CT_ReadInt(L"RankPointsSecond", 6);
	m_rankPointsThird = CT_ReadInt(L"RankPointsThird", 4);
	m_rankPointsFourth = CT_ReadInt(L"RankPointsFourth", 2);
	m_rankPointsParticipation = CT_ReadInt(L"RankPointsParticipation", 1);
	m_rankFile = CT_ReadString(L"RankFile", L"ClanTournamentRank.txt");
	m_rankHtml = CT_ReadString(L"RankHtml", L"clan_tournament_ranking.htm");
	m_rankPlaceholder = CT_ReadString(L"RankPlaceholder", L"<?CLAN_RANK_ROWS?>");
	if(m_rankTopCount < 1) m_rankTopCount = 1;
	if(m_rankTopCount > 100) m_rankTopCount = 100;

	m_boardHtml = CT_ReadString(L"BoardHtml", L"clan_tournament.htm");
	m_fixtureHtml = CT_ReadString(L"FixtureHtml", L"clan_tournament_fixture.htm");
	m_fixturePlaceholder = CT_ReadString(L"FixturePlaceholder", L"<?CLAN_FIXTURE_ROWS?>");

	m_msgRegistrationOpen = CT_ReadString(L"RegistrationOpenMessage", m_msgRegistrationOpen.c_str());
	m_msgRegistrationClose = CT_ReadString(L"RegistrationCloseMessage", m_msgRegistrationClose.c_str());
	m_msgRegistrationRemind = CT_ReadString(L"RegistrationRemindMessage", m_msgRegistrationRemind.c_str());
	m_msgNotEnoughClans = CT_ReadString(L"NotEnoughClansMessage", m_msgNotEnoughClans.c_str());
	m_msgFixtureReady = CT_ReadString(L"FixtureReadyMessage", m_msgFixtureReady.c_str());
	m_msgNextFight = CT_ReadString(L"NextFightMessage", m_msgNextFight.c_str());
	m_msgCountdown = CT_ReadString(L"CountdownMessage", m_msgCountdown.c_str());
	m_msgFight = CT_ReadString(L"FightMessage", m_msgFight.c_str());
	m_msgWinner = CT_ReadString(L"WinnerMessage", m_msgWinner.c_str());
	m_msgWalkover = CT_ReadString(L"WalkoverMessage", m_msgWalkover.c_str());
	m_msgBothAbsent = CT_ReadString(L"BothAbsentMessage", m_msgBothAbsent.c_str());
	m_msgFreePass = CT_ReadString(L"FreePassMessage", m_msgFreePass.c_str());
	m_msgChampion = CT_ReadString(L"ChampionMessage", m_msgChampion.c_str());
	m_msgEnd = CT_ReadString(L"EndMessage", m_msgEnd.c_str());

	LoadSchedule();
}

void ClanTournament::LoadSchedule()
{
	m_scheduleTimes.clear();
	for(INT32 n = 0; n < 7; n++)
		m_scheduleDayFlag[n] = FALSE;

	m_scheduleEnabled = CT_ReadInt(L"ScheduleEnabled", 0);
	UINT dayFlag = (UINT)CT_ReadInt(L"DayFlag", 1111111);
	for(INT32 day = 0; day < 7; day++)
	{
		m_scheduleDayFlag[day] = ((dayFlag % 10) == 1);
		dayFlag /= 10;
	}

	INT32 fallbackMinute = CT_ReadInt(L"StartMinute", 0);
	if(fallbackMinute < 0 || fallbackMinute > 59)
		fallbackMinute = 0;
	ParseScheduleTimes(CT_ReadString(L"StartHour", L"22:00"), fallbackMinute);

	m_lastScheduleYear = -1;
	m_lastScheduleYDay = -1;
	m_lastScheduleMinuteOfDay = -1;
}

void ClanTournament::ParseScheduleTimes(const std::wstring& value, INT32 fallbackMinute)
{
	std::wstring normalized = value;
	CT_NormalizeList(normalized);
	std::wstringstream stream;
	stream << normalized;
	std::wstring token;
	while(stream >> token)
	{
		INT32 hour = 0;
		INT32 minute = 0;
		if(CT_ParseScheduleToken(token, fallbackMinute, hour, minute))
		{
			ClanTournamentScheduleTime scheduleTime;
			scheduleTime.hour = hour;
			scheduleTime.minute = minute;
			m_scheduleTimes.push_back(scheduleTime);
		}
	}
}

BOOL ClanTournament::IsScheduleDayEnabled(INT32 day) const
{
	if(day < 0 || day > 6)
		return FALSE;
	return m_scheduleDayFlag[day];
}

void ClanTournament::CheckSchedule(time_t currentTime)
{
	if(!m_enabled || !m_scheduleEnabled || m_state != ClanTournamentStateNone || m_scheduleTimes.empty())
		return;

	tm localTime;
	memset(&localTime, 0, sizeof(localTime));
	if(localtime_s(&localTime, &currentTime) != 0)
		return;
	if(!IsScheduleDayEnabled(localTime.tm_wday))
		return;

	for(size_t n = 0; n < m_scheduleTimes.size(); n++)
	{
		if(m_scheduleTimes[n].hour == localTime.tm_hour && m_scheduleTimes[n].minute == localTime.tm_min)
		{
			INT32 minuteOfDay = (localTime.tm_hour * 60) + localTime.tm_min;
			if(m_lastScheduleYear == localTime.tm_year && m_lastScheduleYDay == localTime.tm_yday && m_lastScheduleMinuteOfDay == minuteOfDay)
				return;

			m_lastScheduleYear = localTime.tm_year;
			m_lastScheduleYDay = localTime.tm_yday;
			m_lastScheduleMinuteOfDay = minuteOfDay;
			OpenRegistration(FALSE, NULL);
			return;
		}
	}
}

void ClanTournament::ResetCurrentMatch()
{
	m_currentClan1Id = 0;
	m_currentClan2Id = 0;
	m_currentClan1Name = L"";
	m_currentClan2Name = L"";
	m_currentMatchType = ClanTournamentMatchNone;
	m_currentMatchId = 0;
	m_currentTeam1.clear();
	m_currentTeam2.clear();
	m_currentDropped.clear();
	m_team1AllDeadSince = 0;
	m_team2AllDeadSince = 0;
	m_matchResolved = FALSE;
}

void ClanTournament::ResetTournament(BOOL clearRegistration, BOOL refundEntries)
{
	KillBufferNpcs();
	CleanupCurrentMatch();

	if(refundEntries)
		RefundAllEntries();
	if(clearRegistration)
		m_registeredClans.clear();

	m_clans.clear();
	m_thirdPlaceClans.clear();
	m_round = 1;
	m_initialByesRemaining = 0;
	m_semiFinalRound = 0;
	m_lastFreePassClanId = 0;
	m_thirdPlaceDone = FALSE;
	m_finalDone = FALSE;
	m_finishTournamentPending = FALSE;
	m_prizesDelivered = FALSE;
	m_participationDelivered = FALSE;
	m_rankDelivered = FALSE;
	m_place1ClanId = 0;
	m_place2ClanId = 0;
	m_place3ClanId = 0;
	m_place4ClanId = 0;
	m_place1Name = L"";
	m_place2Name = L"";
	m_place3Name = L"";
	m_place4Name = L"";
	m_registrationOpen = FALSE;
	m_state = ClanTournamentStateNone;
	m_stateTime = 0;
	ResetCurrentMatch();
}

void ClanTournament::CleanupParticipant(INT32 charId)
{
	CObjectSP objectSp;
	User* pUser = CT_GetUserByCharId(objectSp, charId);
	if(!pUser || !pUser->ValidUser())
		return;

	// ValidateTerritory y un teleport fallido limpian el tag inmediatamente para
	// que el personaje deje de participar.  Aun asi debe pasar por esta limpieza
	// al terminar el match: mientras estuvo asignado, las pledge skills quedaron
	// congeladas y pudieron cambiar en el clan.
	if(pUser->pED->clanTournamentMatchId != (INT32)m_currentMatchId &&
		m_currentDropped.find(charId) == m_currentDropped.end() &&
		m_pendingCleanup.find(charId) == m_pendingCleanup.end())
		return;

	ClanTournamentLoc returnPos = m_returnPos;
	std::map<INT32, ClanTournamentLoc>::iterator pending = m_pendingCleanup.find(charId);
	if(pending != m_pendingCleanup.end())
		returnPos = pending->second;
	if(RestoreParticipantState(pUser, returnPos))
		m_pendingCleanup.erase(charId);
}

BOOL ClanTournament::RestoreParticipantState(User* pUser, const ClanTournamentLoc& returnPos)
{
	if(!pUser || !pUser->ValidUser())
		return FALSE;

	pUser->pED->clanTournamentMatchId = 0;
	pUser->pED->clanTournamentClanId = 0;
	pUser->pED->clanTournamentSide = 0;
	pUser->pED->clanTournamentArenaZoneId = 0;
	pUser->pED->inClanTournamentZone = FALSE;
	pUser->pED->clanTournamentLocked = FALSE;
	if(pUser->pSD->teamType == 1 || pUser->pSD->teamType == 2)
		pUser->pSD->teamType = 0;
	// Reconcilia el set completo: durante la pelea se congelan altas y bajas de
	// pledge skills, y el personaje incluso pudo salir o cambiar de clan.
	for(INT32 skillId = 370; skillId < 392; skillId++)
		pUser->DeleteSkill(skillId);
	pUser->ValidateParameters();
	if(pUser->pSocket && pUser->pSocket->ValidUserSocket())
		pUser->pSocket->Send("chd", 0xFE, 0x39, 0);
	if(CPledge* pPledge = pUser->GetPledge())
	{
		if(pPledge->GetReputation() > 0)
			pPledge->AcquirePledgeSkills(pUser);
	}

	pUser->ResurrectedBy(pUser, 100);
	BOOL teleported = TRUE;
	if(CT_IsValidLoc(returnPos))
		teleported = PlayerAction::OnTeleportToLocation(pUser, returnPos.x, returnPos.y, returnPos.z, false);
	pUser->SetUserInfoChanged();
	pUser->SetCharInfoChanged();
	return teleported;
}

void ClanTournament::CleanupCurrentMatch()
{
	if(m_currentMatchId == 0)
		return;

	std::vector<INT32> team1 = m_currentTeam1;
	std::vector<INT32> team2 = m_currentTeam2;
	for(size_t n = 0; n < team1.size(); n++)
		CleanupParticipant(team1[n]);
	for(size_t n = 0; n < team2.size(); n++)
		CleanupParticipant(team2[n]);

	KillBufferNpcs();
}

void ClanTournament::KillBufferNpcs()
{
	if(m_buffer1ServerId)
	{
		CNPC* pNpc = CNPC::GetNPCByServerId(&m_buffer1ServerId);
		if(pNpc && pNpc->pSD->nAlive)
			pNpc->KillNPC();
		m_buffer1ServerId = 0;
	}

	if(m_buffer2ServerId)
	{
		CNPC* pNpc = CNPC::GetNPCByServerId(&m_buffer2ServerId);
		if(pNpc && pNpc->pSD->nAlive)
			pNpc->KillNPC();
		m_buffer2ServerId = 0;
	}
}

void ClanTournament::SpawnBufferNpcs()
{
	if(m_bufferNpcClassId <= 0)
		return;

	std::map<std::wstring, std::wstring> aiParams;
	aiParams.insert(std::pair<std::wstring, std::wstring>(L"fnHi", L"buffer_npc_torneo.htm"));
	if(CT_IsValidLoc(m_buffer1Pos) && m_buffer1ServerId == 0)
		m_buffer1ServerId = NpcServer::SpawnNpcEx(m_bufferNpcClassId, m_buffer1Pos.x, m_buffer1Pos.y, m_buffer1Pos.z, aiParams);
	if(CT_IsValidLoc(m_buffer2Pos) && m_buffer2ServerId == 0)
		m_buffer2ServerId = NpcServer::SpawnNpcEx(m_bufferNpcClassId, m_buffer2Pos.x, m_buffer2Pos.y, m_buffer2Pos.z, aiParams);
}

BOOL ClanTournament::ValidateConfiguration(User* pUser, BOOL showMessage)
{
	std::wstring error;
	if(!m_enabled)
		error = L"El torneo de clanes esta deshabilitado en Customs.ini.";
	else if(m_waitingZoneId <= 0 || m_arenaZoneId <= 0 || m_waitingZoneId == m_arenaZoneId)
		error = L"WaitingZoneId y ArenaZoneId deben ser positivos y diferentes.";
	else if(!CT_IsValidLoc(m_returnPos) || !CT_IsValidLoc(m_team1Pos) || !CT_IsValidLoc(m_team2Pos))
		error = L"Debes configurar ReturnPos, Team1Pos y Team2Pos.";
	else if(m_minClans < 2 || m_maxClans < m_minClans)
		error = L"MinClans/MaxClans no son validos.";
	else
	{
		ClanTournamentLoc positions[5];
		positions[0] = m_returnPos;
		positions[1] = m_team1Pos;
		positions[2] = m_team2Pos;
		positions[3] = m_buffer1Pos;
		positions[4] = m_buffer2Pos;
		INT32 expectedZones[5] = { m_waitingZoneId, m_arenaZoneId, m_arenaZoneId, m_arenaZoneId, m_arenaZoneId };
		INT32 positionCount = (m_bufferNpcClassId > 0 ? 5 : 3);
		if(m_bufferNpcClassId > 0 && (!CT_IsValidLoc(m_buffer1Pos) || !CT_IsValidLoc(m_buffer2Pos)))
			error = L"Buffer1Pos y Buffer2Pos son obligatorios cuando BufferNpcClassId esta activo.";
		for(INT32 n = 0; n < positionCount && error.empty(); n++)
		{
			FVector position;
			position.x = positions[n].x;
			position.y = positions[n].y;
			position.z = positions[n].z;
			INT32 territoryId = g_TerritoryChecker.IsInTerritory(position, CLAN_TOURNAMENT_ZONE);
			CTerritoryEx* pTerritory = (territoryId > 0 ? g_TerritoryChecker.GetTerritory(territoryId) : NULL);
			CClanTournamentTerritory* pClanTerritory = (pTerritory ? pTerritory->SafeCastClanTournamentTerritory() : NULL);
			if(!pClanTerritory || pClanTerritory->GetZoneId() != expectedZones[n])
			{
				if(n == 0)
					error = L"ReturnPos debe estar dentro de WaitingZoneId.";
				else if(n < 3)
					error = L"Team1Pos y Team2Pos deben estar dentro de ArenaZoneId.";
				else
					error = L"Buffer1Pos y Buffer2Pos deben estar dentro de ArenaZoneId.";
			}
		}
		if(error.empty())
		{
			FVector arenaPosition;
			arenaPosition.x = m_team1Pos.x;
			arenaPosition.y = m_team1Pos.y;
			arenaPosition.z = m_team1Pos.z;
			INT32 arenaTerritoryId = g_TerritoryChecker.IsInTerritory(arenaPosition, CLAN_TOURNAMENT_ZONE);
			CTerritoryEx* pArenaTerritory = (arenaTerritoryId > 0 ? g_TerritoryChecker.GetTerritory(arenaTerritoryId) : NULL);
			CClanTournamentTerritory* pClanArena = (pArenaTerritory ? pArenaTerritory->SafeCastClanTournamentTerritory() : NULL);
			IVector kickOut;
			kickOut.x = 0;
			kickOut.y = 0;
			kickOut.z = 0;
			if(pClanArena)
				kickOut = pClanArena->GetKickOutPos();
			if(!pClanArena || (kickOut.x == 0 && kickOut.y == 0 && kickOut.z == 0))
				error = L"La arena debe tener KickOutPos configurado en TerritoryData.";
			else if(GetZoneIdAt(kickOut.x, kickOut.y, kickOut.z) == m_arenaZoneId)
				error = L"KickOutPos debe quedar fuera de ArenaZoneId.";
		}
	}

	if(!error.empty())
	{
		g_Log.Add(CLog::Error, "[ClanTournament] Invalid configuration: %S", error.c_str());
		if(showMessage && pUser && pUser->ValidUser())
			pUser->SendSystemMessage(error.c_str());
		return FALSE;
	}
	return TRUE;
}

INT32 ClanTournament::GetClanTournamentZoneId(User* pUser)
{
	if(!pUser || !pUser->ValidUser())
		return 0;
	return GetZoneIdAt((INT32)pUser->pSD->Pos.x, (INT32)pUser->pSD->Pos.y, (INT32)pUser->pSD->Pos.z);
}

INT32 ClanTournament::GetZoneIdAt(INT32 x, INT32 y, INT32 z) const
{
	FVector position;
	position.x = x;
	position.y = y;
	position.z = z;
	INT32 territoryId = g_TerritoryChecker.IsInTerritory(position, CLAN_TOURNAMENT_ZONE);
	if(territoryId <= 0)
		return 0;

	CTerritoryEx* pTerritory = g_TerritoryChecker.GetTerritory(territoryId);
	if(!pTerritory)
		return 0;
	CClanTournamentTerritory* pClanTerritory = pTerritory->SafeCastClanTournamentTerritory();
	if(!pClanTerritory)
		return 0;
	return pClanTerritory->GetZoneId();
}

BOOL ClanTournament::IsUserInConfiguredZone(User* pUser, INT32 configuredZoneId)
{
	return (configuredZoneId > 0 && GetClanTournamentZoneId(pUser) == configuredZoneId);
}

BOOL ClanTournament::IsEligibleWaitingMember(User* pUser, INT32 clanId)
{
	if(!pUser || !pUser->ValidUser() || !pUser->pSocket || !pUser->pSocket->ValidUserSocket())
		return FALSE;
	if(!pUser->pSD->nActiveUser || pUser->pSD->activateOfflineShopTime || pUser->pSD->nIsObserver)
		return FALSE;
	if(pUser->pSD->nCursedOwner)
		return FALSE;
	if(pUser->pSD->nPledgeID != clanId)
		return FALSE;
	if(pUser->pED->inEventPvp || pUser->pED->teamArenaMatchId > 0 || pUser->pED->championshipUser.matchId > 0)
		return FALSE;
	if(pUser->pED->tvtUser.status != TvT::UserNone)
		return FALSE;
	if(pUser->olympiadUser.GetState() != 0)
		return FALSE;
	if(pUser->pED->clanTournamentMatchId > 0)
		return FALSE;
	return IsUserInConfiguredZone(pUser, m_waitingZoneId);
}

void ClanTournament::CollectClanMembers(INT32 clanId, std::vector<INT32>& members)
{
	members.clear();
	std::vector<UINT> memberSids;
	g_UserDB.Lock();
	try
	{
		std::map<UINT, User*>& onlineUsers = g_UserDB.GetUserMap();
		memberSids.reserve(onlineUsers.size());
		for(std::map<UINT, User*>::const_iterator it = onlineUsers.begin(); it != onlineUsers.end(); ++it)
			memberSids.push_back(it->first);
	}
	catch(...)
	{
		g_UserDB.Unlock();
		g_Log.Add(CLog::Error, "[ClanTournament] Cannot snapshot online users for clan[%d].", clanId);
		return;
	}
	g_UserDB.Unlock();

	for(size_t n = 0; n < memberSids.size(); n++)
	{
		CObjectSP objectSp;
		CObject* pObject = CObjectSP::FindObject(&objectSp, memberSids[n]);
		User* pUser = pObject ? pObject->SafeCastUser() : NULL;
		if(pUser && IsEligibleWaitingMember(pUser, clanId))
			members.push_back((INT32)pUser->nDBID);
	}

	std::sort(members.begin(), members.end());
	members.erase(std::unique(members.begin(), members.end()), members.end());
}

void ClanTournament::AddParticipantsToClan(INT32 clanId, const std::vector<INT32>& members)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(!pClan)
		return;
	for(size_t n = 0; n < members.size(); n++)
	{
		if(!CT_VectorContains(pClan->participants, members[n]))
			pClan->participants.push_back(members[n]);
	}
}

BOOL ClanTournament::EnsureChampionEligibility(INT32 clanId)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(!pClan)
		return FALSE;
	if(!pClan->participants.empty())
		return TRUE;
	std::vector<INT32> presentMembers;
	CollectClanMembers(clanId, presentMembers);
	if((INT32)presentMembers.size() < m_minMembersPerClan)
		return FALSE;
	AddParticipantsToClan(clanId, presentMembers);
	return TRUE;
}

void ClanTournament::TeleportTeam(std::vector<INT32>& members, INT32 clanId, INT32 side, const ClanTournamentLoc& pos)
{
	std::vector<INT32> acceptedMembers;
	acceptedMembers.reserve(members.size());
	INT32 direction = (side == 1 ? m_team1RowDirection : m_team2RowDirection);
	for(size_t n = 0; n < members.size(); n++)
	{
		CObjectSP objectSp;
		User* pUser = CT_GetUserByCharId(objectSp, members[n]);
		// CollectClanMembers es solo un snapshot. El jugador puede cambiar de clan,
		// salir de la zona o entrar en otro evento antes de llegar a este punto.
		if(!pUser || !IsEligibleWaitingMember(pUser, clanId))
			continue;
		INT32 column = (INT32)n % m_formationColumns;
		INT32 row = (INT32)n / m_formationColumns;
		INT32 offsetX = row * m_formationSpacingX * direction;
		INT32 offsetY = (column * m_formationSpacingY) - (((m_formationColumns - 1) * m_formationSpacingY) / 2);
		INT32 destinationX = pos.x + offsetX;
		INT32 destinationY = pos.y + offsetY;
		INT32 destinationZ = pos.z;
		FVector formationPosition;
		formationPosition.x = destinationX;
		formationPosition.y = destinationY;
		formationPosition.z = destinationZ;
		INT32 formationTerritoryId = g_TerritoryChecker.IsInTerritory(formationPosition, CLAN_TOURNAMENT_ZONE);
		CTerritoryEx* pFormationTerritory = (formationTerritoryId > 0 ? g_TerritoryChecker.GetTerritory(formationTerritoryId) : NULL);
		CClanTournamentTerritory* pClanFormationTerritory = (pFormationTerritory ? pFormationTerritory->SafeCastClanTournamentTerritory() : NULL);
		if(!pClanFormationTerritory || pClanFormationTerritory->GetZoneId() != m_arenaZoneId)
		{
			destinationX = pos.x;
			destinationY = pos.y;
			destinationZ = pos.z;
			g_Log.Add(CLog::Error, "[ClanTournament] Formation position outside arena for charId[%d]; using team base position.", members[n]);
		}

		pUser->pED->clanTournamentMatchId = (INT32)m_currentMatchId;
		pUser->pED->clanTournamentClanId = clanId;
		pUser->pED->clanTournamentSide = side;
		pUser->pED->clanTournamentArenaZoneId = m_arenaZoneId;
		pUser->pED->inClanTournamentZone = FALSE;
		pUser->pED->clanTournamentLocked = TRUE;
		pUser->pSD->teamType = side;
		pUser->pSD->pExData->SummonFriend.Clear();
		pUser->pSD->pExData->TargetGroundLoc.Clear();
		pUser->pSD->pExData->requestJoinParyRoom.Clear();
		pUser->talkTargetId = 0;
		pUser->pED->skillMasterFlag = 0;
		pUser->pED->sentHtmlLock.Enter();
		pUser->pED->sentHtml.clear();
		pUser->pED->sentHtmlLock.Leave();
		g_PartyWaitingList.DelMember(pUser);
		INT32 duelId = pUser->pSD->DuelInfo.DuelID;
		if(duelId > 0)
			g_DuelSystem.Interrupt(duelId);
		else
			pUser->pSD->DuelInfo.Clear();
		if(pUser->IsNowTrade())
			pUser->TradeCancel();
		INT32 storeMode = pUser->pSD->nStoreMode;
		if(storeMode != StoreNone && g_PrivateStoreSystem.StoreInDB())
			g_PrivateStoreSystem.OnDeleteStore(pUser);
		switch(storeMode)
		{
		case StoreSell:
		case StorePrepareSell:
		case StoreSellPackage:
			pUser->QuitPrivateStore();
			break;
		case StoreBuy:
		case StorePrepareBuy:
			pUser->QuitPrivateStoreBuy();
			break;
		case StoreRecipe:
		case StorePrepareRecipe:
			pUser->QuitRecipeStore();
			break;
		}
		pUser->ClearQueuedBuffs();
		if(CParty* pParty = pUser->GetParty())
			pParty->LeaveParty(pUser);
		if(pUser->pSD->bIsRiding)
			pUser->GetOff(true);
		if(pUser->pED->spawnProtection)
			g_SpawnProtection.DeactivateProtection(pUser);

		pUser->ResetSkillReuse();
		pUser->ResurrectedBy(pUser, 100);
		if(!PlayerAction::OnTeleportToLocation(pUser, destinationX, destinationY, destinationZ, false))
		{
			m_currentDropped.insert(members[n]);
			m_pendingCleanup[members[n]] = m_returnPos;
			pUser->pED->clanTournamentMatchId = 0;
			pUser->pED->clanTournamentClanId = 0;
			pUser->pED->clanTournamentSide = 0;
			pUser->pED->clanTournamentArenaZoneId = 0;
			pUser->pED->inClanTournamentZone = FALSE;
			pUser->pED->clanTournamentLocked = FALSE;
			pUser->pSD->teamType = 0;
			pUser->SendSystemMessage(L"No se pudo trasladar tu personaje a la arena del torneo de clanes.");
			g_Log.Add(CLog::Error, "[ClanTournament] Teleport failed for charId[%d] match[%u].", members[n], m_currentMatchId);
		}
		else
		{
			acceptedMembers.push_back(members[n]);
			// Igual que el torneo 1v1: elimina prebuff externo; durante la preparacion
			// el clan puede volver a buffearse o usar los buffers configurados.
			pUser->DispelAllByGM();
			if(CSummon* pSummon = pUser->GetSummonOrPet())
				pSummon->DispelAllByGM();
		}
		pUser->SetUserInfoChanged();
		pUser->SetCharInfoChanged();
	}
	members.swap(acceptedMembers);
}

void ClanTournament::UnlockCurrentTeams()
{
	for(size_t pass = 0; pass < 2; pass++)
	{
		const std::vector<INT32>& team = (pass == 0 ? m_currentTeam1 : m_currentTeam2);
		for(size_t n = 0; n < team.size(); n++)
		{
			CObjectSP objectSp;
			User* pUser = CT_GetUserByCharId(objectSp, team[n]);
			if(pUser && pUser->ValidUser() && pUser->pED->clanTournamentMatchId == (INT32)m_currentMatchId)
				pUser->pED->clanTournamentLocked = FALSE;
		}
	}
}

INT32 ClanTournament::FindRegisteredClanIndex(INT32 clanId) const
{
	for(size_t n = 0; n < m_registeredClans.size(); n++)
	{
		if(m_registeredClans[n].clanId == clanId)
			return (INT32)n;
	}
	return -1;
}

INT32 ClanTournament::FindClanIndex(INT32 clanId) const
{
	for(size_t n = 0; n < m_clans.size(); n++)
	{
		if(m_clans[n].clanId == clanId)
			return (INT32)n;
	}
	return -1;
}

ClanTournamentClan* ClanTournament::GetClan(INT32 clanId)
{
	INT32 index = FindClanIndex(clanId);
	return (index >= 0 ? &m_clans[index] : NULL);
}

const ClanTournamentClan* ClanTournament::GetClanConst(INT32 clanId) const
{
	INT32 index = FindClanIndex(clanId);
	return (index >= 0 ? &m_clans[index] : NULL);
}

void ClanTournament::GenerateFixture()
{
	m_clans = m_registeredClans;
	m_thirdPlaceClans.clear();
	m_round = 1;
	INT32 bracketSlots = 1;
	while(bracketSlots < (INT32)m_clans.size())
		bracketSlots *= 2;
	m_initialByesRemaining = bracketSlots - (INT32)m_clans.size();
	m_semiFinalRound = 0;
	m_lastFreePassClanId = 0;
	m_thirdPlaceDone = FALSE;
	m_finalDone = FALSE;
	m_finishTournamentPending = FALSE;
	m_prizesDelivered = FALSE;
	m_participationDelivered = FALSE;
	m_rankDelivered = FALSE;
	m_place1ClanId = 0;
	m_place2ClanId = 0;
	m_place3ClanId = 0;
	m_place4ClanId = 0;
	m_place1Name = L"";
	m_place2Name = L"";
	m_place3Name = L"";
	m_place4Name = L"";

	for(INT32 shuffleIndex = (INT32)m_clans.size() - 1; shuffleIndex > 0; shuffleIndex--)
	{
		INT32 swapIndex = g_Random.RandInt(shuffleIndex + 1);
		if(swapIndex > shuffleIndex)
			swapIndex = shuffleIndex;
		ClanTournamentClan temporary = m_clans[shuffleIndex];
		m_clans[shuffleIndex] = m_clans[swapIndex];
		m_clans[swapIndex] = temporary;
	}
	for(size_t n = 0; n < m_clans.size(); n++)
	{
		m_clans[n].position = (INT32)n + 1;
		m_clans[n].round = 1;
		m_clans[n].place = 0;
		m_clans[n].eliminated = FALSE;
		m_clans[n].semifinalLoser = FALSE;
		m_clans[n].participants.clear();
	}

	std::wstring message = Utils::ReplaceString(m_msgFixtureReady, L"[param]", Utils::IntToWString((INT32)m_clans.size()), true);
	SendAnnouncement(message, TRUE);
}

void ClanTournament::CollectActiveIndexes(INT32 round, std::vector<INT32>& indexes) const
{
	indexes.clear();
	for(size_t n = 0; n < m_clans.size(); n++)
	{
		if(m_clans[n].round == round && !m_clans[n].eliminated && m_clans[n].place == 0)
			indexes.push_back((INT32)n);
	}
}

INT32 ClanTournament::CountActiveInRound(INT32 round) const
{
	INT32 count = 0;
	for(size_t n = 0; n < m_clans.size(); n++)
	{
		if(m_clans[n].round == round && !m_clans[n].eliminated && m_clans[n].place == 0)
			count++;
	}
	return count;
}

INT32 ClanTournament::CountTotalActive() const
{
	INT32 count = 0;
	for(size_t n = 0; n < m_clans.size(); n++)
	{
		if(!m_clans[n].eliminated && m_clans[n].place == 0)
			count++;
	}
	return count;
}

BOOL ClanTournament::GetSingleActiveClan(INT32& clanId) const
{
	clanId = 0;
	for(size_t n = 0; n < m_clans.size(); n++)
	{
		if(!m_clans[n].eliminated && m_clans[n].place == 0)
		{
			if(clanId > 0)
				return FALSE;
			clanId = m_clans[n].clanId;
		}
	}
	return clanId > 0;
}

void ClanTournament::SetClanEliminated(INT32 clanId, BOOL eliminated)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(pClan)
		pClan->eliminated = eliminated;
}

void ClanTournament::SetClanRound(INT32 clanId, INT32 round)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(pClan)
	{
		pClan->round = round;
		pClan->eliminated = FALSE;
	}
}

void ClanTournament::SetClanPlace(INT32 clanId, INT32 place)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(!pClan)
		return;

	pClan->place = place;
	pClan->eliminated = TRUE;
	if(place == 1) { m_place1ClanId = clanId; m_place1Name = pClan->clanName; }
	else if(place == 2) { m_place2ClanId = clanId; m_place2Name = pClan->clanName; }
	else if(place == 3) { m_place3ClanId = clanId; m_place3Name = pClan->clanName; }
	else if(place == 4) { m_place4ClanId = clanId; m_place4Name = pClan->clanName; }
}

void ClanTournament::AddSemiFinalLoser(INT32 clanId)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(!pClan)
		return;
	pClan->semifinalLoser = TRUE;
	pClan->eliminated = TRUE;
	if(!CT_VectorContains(m_thirdPlaceClans, clanId))
		m_thirdPlaceClans.push_back(clanId);
}

void ClanTournament::PassFreeClan(std::vector<INT32>& activeIndexes)
{
	if(activeIndexes.empty())
		return;

	INT32 selected = 0;
	for(size_t n = 0; n < activeIndexes.size(); n++)
	{
		if(m_clans[activeIndexes[n]].clanId != m_lastFreePassClanId)
		{
			selected = (INT32)n;
			break;
		}
	}

	ClanTournamentClan& clan = m_clans[activeIndexes[selected]];
	m_lastFreePassClanId = clan.clanId;
	SetClanRound(clan.clanId, m_round + 1);
	std::wstring message = Utils::ReplaceString(m_msgFreePass, L"$winner", clan.clanName, true);
	SendAnnouncement(message, TRUE);
	m_state = ClanTournamentStateBetweenMatches;
	m_stateTime = time(NULL);
}

void ClanTournament::HandleNextMatch()
{
	ResetCurrentMatch();
	if(g_PvPEvents.IsActive() || g_TeamArenaEvent.IsActive() || g_TvT.IsActive() || g_Championship.IsActive())
	{
		m_state = ClanTournamentStateBetweenMatches;
		m_stateTime = time(NULL);
		return;
	}

	for(INT32 loop = 0; loop < 32; loop++)
	{
		if(m_semiFinalRound > 0 && m_round == m_semiFinalRound && CountActiveInRound(m_round) == 0)
		{
			if(!m_thirdPlaceDone)
			{
				if(m_thirdPlaceClans.size() >= 2)
				{
					StartMatch(m_thirdPlaceClans[0], m_thirdPlaceClans[1], ClanTournamentMatchThirdPlace);
					return;
				}
				// Si la otra semifinal elimino a ambos por ausencia, el unico
				// perdedor real obtiene el tercer puesto sin inventar un rival.
				if(m_thirdPlaceClans.size() == 1)
					SetClanPlace(m_thirdPlaceClans[0], 3);
				m_thirdPlaceDone = TRUE;
			}

			if(!m_finalDone)
			{
				m_round = m_semiFinalRound + 1;
				continue;
			}
		}

		std::vector<INT32> activeIndexes;
		CollectActiveIndexes(m_round, activeIndexes);
		INT32 totalActive = CountTotalActive();

		if(m_round == 1 && m_initialByesRemaining > 0 && !activeIndexes.empty())
		{
			m_initialByesRemaining--;
			PassFreeClan(activeIndexes);
			return;
		}

		if(activeIndexes.empty())
		{
			if(totalActive <= 0)
			{
				FinishTournament();
				return;
			}

			INT32 onlyClan = 0;
			if(totalActive == 1 && GetSingleActiveClan(onlyClan))
			{
				if(EnsureChampionEligibility(onlyClan))
					SetClanPlace(onlyClan, 1);
				else
					SetClanEliminated(onlyClan, TRUE);
				FinishTournament();
				return;
			}

			if(CountActiveInRound(m_round + 1) > 0)
			{
				m_round++;
				continue;
			}

			FinishTournament();
			return;
		}

		if(m_semiFinalRound == 0 && totalActive == 4 && activeIndexes.size() == 4)
		{
			m_semiFinalRound = m_round;
			m_thirdPlaceClans.clear();
			m_thirdPlaceDone = FALSE;
			m_finalDone = FALSE;
		}
		else if(m_semiFinalRound == 0 && m_clans.size() == 3 &&
			totalActive == 3 && activeIndexes.size() == 2)
		{
			// Con tres clanes, el bye ya ocupa una plaza de la final. La unica
			// pelea de esta ronda es la semifinal y su perdedor obtiene el 3er lugar.
			m_semiFinalRound = m_round;
			m_thirdPlaceClans.clear();
			m_thirdPlaceDone = TRUE;
			m_finalDone = FALSE;
		}

		if(activeIndexes.size() == 1)
		{
			if(totalActive == 1)
			{
				INT32 onlyClan = m_clans[activeIndexes[0]].clanId;
				if(EnsureChampionEligibility(onlyClan))
					SetClanPlace(onlyClan, 1);
				else
					SetClanEliminated(onlyClan, TRUE);
				FinishTournament();
				return;
			}
			PassFreeClan(activeIndexes);
			return;
		}

		if((activeIndexes.size() % 2) != 0)
		{
			PassFreeClan(activeIndexes);
			return;
		}

		ClanTournamentMatchType matchType = ClanTournamentMatchNormal;
		if(m_semiFinalRound > 0 && m_round == m_semiFinalRound)
			matchType = ClanTournamentMatchSemiFinal;
		else if(totalActive == 2 || (m_semiFinalRound > 0 && m_round == m_semiFinalRound + 1))
			matchType = ClanTournamentMatchFinal;

		StartMatchByIndexes(activeIndexes[0], activeIndexes[1], matchType);
		return;
	}

	g_Log.Add(CLog::Error, "[ClanTournament] Fixture loop guard reached. Round[%d] Active[%d]", m_round, CountTotalActive());
	CancelTournament(TRUE);
}

BOOL ClanTournament::StartMatchByIndexes(INT32 index1, INT32 index2, ClanTournamentMatchType matchType)
{
	if(index1 < 0 || index2 < 0 || index1 >= (INT32)m_clans.size() || index2 >= (INT32)m_clans.size())
		return FALSE;
	return StartMatch(m_clans[index1].clanId, m_clans[index2].clanId, matchType);
}

BOOL ClanTournament::StartMatch(INT32 clan1Id, INT32 clan2Id, ClanTournamentMatchType matchType)
{
	ResetCurrentMatch();
	ClanTournamentClan* pClan1 = GetClan(clan1Id);
	ClanTournamentClan* pClan2 = GetClan(clan2Id);
	if(!pClan1 || !pClan2)
		return FALSE;

	m_currentClan1Id = clan1Id;
	m_currentClan2Id = clan2Id;
	m_currentClan1Name = pClan1->clanName;
	m_currentClan2Name = pClan2->clanName;
	m_currentMatchType = matchType;
	m_currentMatchId = m_nextMatchId++;
	if(m_nextMatchId == 0) m_nextMatchId = 1;

	CollectClanMembers(clan1Id, m_currentTeam1);
	CollectClanMembers(clan2Id, m_currentTeam2);
	for(std::vector<INT32>::iterator duplicate = m_currentTeam2.begin(); duplicate != m_currentTeam2.end(); )
	{
		if(CT_VectorContains(m_currentTeam1, *duplicate))
			duplicate = m_currentTeam2.erase(duplicate);
		else
			++duplicate;
	}
	for(size_t previousClan = 0; previousClan < m_clans.size(); previousClan++)
	{
		if(m_clans[previousClan].clanId != clan1Id)
		{
			for(std::vector<INT32>::iterator member = m_currentTeam1.begin(); member != m_currentTeam1.end(); )
			{
				if(CT_VectorContains(m_clans[previousClan].participants, *member))
					member = m_currentTeam1.erase(member);
				else
					++member;
			}
		}
		if(m_clans[previousClan].clanId != clan2Id)
		{
			for(std::vector<INT32>::iterator member = m_currentTeam2.begin(); member != m_currentTeam2.end(); )
			{
				if(CT_VectorContains(m_clans[previousClan].participants, *member))
					member = m_currentTeam2.erase(member);
				else
					++member;
			}
		}
	}
	std::wstring nextMessage = ReplaceClanTokens(m_msgNextFight);
	SendAnnouncement(nextMessage, TRUE);

	BOOL valid1 = ((INT32)m_currentTeam1.size() >= m_minMembersPerClan);
	BOOL valid2 = ((INT32)m_currentTeam2.size() >= m_minMembersPerClan);
	if(!valid1 && !valid2)
	{
		ResolveBothAbsent();
		m_state = ClanTournamentStateFinishMatch;
		m_stateTime = time(NULL);
		return FALSE;
	}
	if(!valid1)
	{
		AddParticipantsToClan(clan2Id, m_currentTeam2);
		std::wstring message = Utils::ReplaceString(m_msgWalkover, L"$winner", m_currentClan2Name, true);
		message = Utils::ReplaceString(message, L"$loser", m_currentClan1Name, true);
		SendAnnouncement(message, TRUE);
		ResolveCurrentMatch(clan2Id, clan1Id, FALSE);
		m_state = ClanTournamentStateFinishMatch;
		m_stateTime = time(NULL);
		return FALSE;
	}
	if(!valid2)
	{
		AddParticipantsToClan(clan1Id, m_currentTeam1);
		std::wstring message = Utils::ReplaceString(m_msgWalkover, L"$winner", m_currentClan1Name, true);
		message = Utils::ReplaceString(message, L"$loser", m_currentClan2Name, true);
		SendAnnouncement(message, TRUE);
		ResolveCurrentMatch(clan1Id, clan2Id, FALSE);
		m_state = ClanTournamentStateFinishMatch;
		m_stateTime = time(NULL);
		return FALSE;
	}

	TeleportTeam(m_currentTeam1, clan1Id, 1, m_team1Pos);
	TeleportTeam(m_currentTeam2, clan2Id, 2, m_team2Pos);
	valid1 = ((INT32)m_currentTeam1.size() >= m_minMembersPerClan);
	valid2 = ((INT32)m_currentTeam2.size() >= m_minMembersPerClan);
	if(!valid1 && !valid2)
	{
		ResolveBothAbsent();
		m_state = ClanTournamentStateFinishMatch;
		m_stateTime = time(NULL);
		return FALSE;
	}
	if(!valid1)
	{
		AddParticipantsToClan(clan2Id, m_currentTeam2);
		std::wstring message = Utils::ReplaceString(m_msgWalkover, L"$winner", m_currentClan2Name, true);
		message = Utils::ReplaceString(message, L"$loser", m_currentClan1Name, true);
		SendAnnouncement(message, TRUE);
		ResolveCurrentMatch(clan2Id, clan1Id, FALSE);
		m_state = ClanTournamentStateFinishMatch;
		m_stateTime = time(NULL);
		return FALSE;
	}
	if(!valid2)
	{
		AddParticipantsToClan(clan1Id, m_currentTeam1);
		std::wstring message = Utils::ReplaceString(m_msgWalkover, L"$winner", m_currentClan1Name, true);
		message = Utils::ReplaceString(message, L"$loser", m_currentClan2Name, true);
		SendAnnouncement(message, TRUE);
		ResolveCurrentMatch(clan1Id, clan2Id, FALSE);
		m_state = ClanTournamentStateFinishMatch;
		m_stateTime = time(NULL);
		return FALSE;
	}
	AddParticipantsToClan(clan1Id, m_currentTeam1);
	AddParticipantsToClan(clan2Id, m_currentTeam2);
	SpawnBufferNpcs();
	m_state = ClanTournamentStatePrepare;
	m_stateTime = time(NULL);
	return TRUE;
}

void ClanTournament::ResolveCurrentMatch(INT32 winnerClanId, INT32 loserClanId, BOOL announceWinner)
{
	if(m_matchResolved)
		return;
	m_matchResolved = TRUE;

	const ClanTournamentClan* pWinner = GetClanConst(winnerClanId);
	const ClanTournamentClan* pLoser = GetClanConst(loserClanId);
	if(announceWinner && pWinner && pLoser)
	{
		std::wstring message = Utils::ReplaceString(m_msgWinner, L"$winner", pWinner->clanName, true);
		message = Utils::ReplaceString(message, L"$loser", pLoser->clanName, true);
		SendAnnouncement(message, TRUE);
	}

	if(m_currentMatchType == ClanTournamentMatchSemiFinal)
	{
		if(m_clans.size() == 3)
			SetClanPlace(loserClanId, 3);
		else
			AddSemiFinalLoser(loserClanId);
		SetClanRound(winnerClanId, m_round + 1);
	}
	else if(m_currentMatchType == ClanTournamentMatchThirdPlace)
	{
		SetClanPlace(winnerClanId, 3);
		SetClanPlace(loserClanId, 4);
		m_thirdPlaceDone = TRUE;
	}
	else if(m_currentMatchType == ClanTournamentMatchFinal)
	{
		SetClanPlace(winnerClanId, 1);
		SetClanPlace(loserClanId, 2);
		m_finalDone = TRUE;
		m_finishTournamentPending = TRUE;
	}
	else
	{
		SetClanEliminated(loserClanId, TRUE);
		SetClanRound(winnerClanId, m_round + 1);
	}
}

void ClanTournament::ResolveBothAbsent()
{
	if(m_matchResolved)
		return;
	m_matchResolved = TRUE;
	SendAnnouncement(ReplaceClanTokens(m_msgBothAbsent), TRUE);
	SetClanEliminated(m_currentClan1Id, TRUE);
	SetClanEliminated(m_currentClan2Id, TRUE);
	if(m_currentMatchType == ClanTournamentMatchThirdPlace)
		m_thirdPlaceDone = TRUE;
	else if(m_currentMatchType == ClanTournamentMatchFinal)
	{
		m_finalDone = TRUE;
		m_finishTournamentPending = TRUE;
	}
}

BOOL ClanTournament::IsParticipantAlive(INT32 charId, INT32 clanId, INT32 side)
{
	if(charId <= 0 || m_currentDropped.find(charId) != m_currentDropped.end())
		return FALSE;

	CObjectSP objectSp;
	User* pUser = CT_GetUserByCharId(objectSp, charId);
	if(!pUser || !pUser->ValidUser() || !pUser->pSocket || !pUser->pSocket->ValidUserSocket())
		return FALSE;
	if(pUser->pED->clanTournamentMatchId != (INT32)m_currentMatchId ||
		pUser->pED->clanTournamentClanId != clanId ||
		pUser->pED->clanTournamentSide != side ||
		pUser->pED->clanTournamentArenaZoneId != m_arenaZoneId)
		return FALSE;
	if(!IsUserInConfiguredZone(pUser, m_arenaZoneId))
		return FALSE;
	if(!pUser->pSD->nAlive || pUser->pSD->fHP <= 0)
		return FALSE;
	return TRUE;
}

INT32 ClanTournament::CountAlive(const std::vector<INT32>& members, INT32 clanId, INT32 side)
{
	INT32 count = 0;
	for(size_t n = 0; n < members.size(); n++)
	{
		if(IsParticipantAlive(members[n], clanId, side))
			count++;
	}
	return count;
}

double ClanTournament::SumAliveHP(const std::vector<INT32>& members, INT32 clanId, INT32 side)
{
	double hp = 0;
	for(size_t n = 0; n < members.size(); n++)
	{
		if(!IsParticipantAlive(members[n], clanId, side))
			continue;
		CObjectSP objectSp;
		User* pUser = CT_GetUserByCharId(objectSp, members[n]);
		if(pUser && pUser->ValidUser())
			hp += pUser->pSD->fHP;
	}
	return hp;
}

INT32 ClanTournament::EvaluateWinner(time_t currentTime)
{
	INT32 alive1 = CountAlive(m_currentTeam1, m_currentClan1Id, 1);
	INT32 alive2 = CountAlive(m_currentTeam2, m_currentClan2Id, 2);

	if(alive1 > 0)
		m_team1AllDeadSince = 0;
	else if(m_team1AllDeadSince == 0)
		m_team1AllDeadSince = currentTime;

	if(alive2 > 0)
		m_team2AllDeadSince = 0;
	else if(m_team2AllDeadSince == 0)
		m_team2AllDeadSince = currentTime;

	BOOL confirmed1 = (alive1 <= 0 && m_team1AllDeadSince > 0 && (currentTime - m_team1AllDeadSince) >= m_allDeadConfirmTime);
	BOOL confirmed2 = (alive2 <= 0 && m_team2AllDeadSince > 0 && (currentTime - m_team2AllDeadSince) >= m_allDeadConfirmTime);

	if(confirmed1 && !confirmed2)
		return 2;
	if(confirmed2 && !confirmed1)
		return 1;
	if(confirmed1 && confirmed2)
	{
		if(m_team1AllDeadSince < m_team2AllDeadSince)
			return 2;
		if(m_team2AllDeadSince < m_team1AllDeadSince)
			return 1;
		const ClanTournamentClan* pClan1 = GetClanConst(m_currentClan1Id);
		const ClanTournamentClan* pClan2 = GetClanConst(m_currentClan2Id);
		if(pClan1 && pClan2)
			return (pClan1->position <= pClan2->position ? 1 : 2);
		return 1;
	}
	return 0;
}

void ClanTournament::ResolveByStatus()
{
	if(m_matchResolved)
		return;

	INT32 alive1 = CountAlive(m_currentTeam1, m_currentClan1Id, 1);
	INT32 alive2 = CountAlive(m_currentTeam2, m_currentClan2Id, 2);
	INT32 winnerSide = 0;
	if(alive1 != alive2)
		winnerSide = (alive1 > alive2 ? 1 : 2);
	else
	{
		double hp1 = SumAliveHP(m_currentTeam1, m_currentClan1Id, 1);
		double hp2 = SumAliveHP(m_currentTeam2, m_currentClan2Id, 2);
		if(hp1 != hp2)
			winnerSide = (hp1 > hp2 ? 1 : 2);
		else
		{
			const ClanTournamentClan* pClan1 = GetClanConst(m_currentClan1Id);
			const ClanTournamentClan* pClan2 = GetClanConst(m_currentClan2Id);
			if(pClan1 && pClan2)
				winnerSide = (pClan1->position <= pClan2->position ? 1 : 2);
			else
				winnerSide = 1;
		}
	}

	if(winnerSide == 1)
		ResolveCurrentMatch(m_currentClan1Id, m_currentClan2Id, TRUE);
	else
		ResolveCurrentMatch(m_currentClan2Id, m_currentClan1Id, TRUE);
}

void ClanTournament::GiveClanPrize(INT32 clanId, INT32 place)
{
	ClanTournamentClan* pClan = GetClan(clanId);
	if(!pClan || clanId <= 0)
		return;

	INT32 itemId = 0;
	INT32 itemCount = 0;
	if(place == 1) { itemId = m_prize1ItemId; itemCount = m_prize1ItemCount; }
	else if(place == 2) { itemId = m_prize2ItemId; itemCount = m_prize2ItemCount; }
	else if(place == 3) { itemId = m_prize3ItemId; itemCount = m_prize3ItemCount; }
	else if(place == 4) { itemId = m_prize4ItemId; itemCount = m_prize4ItemCount; }
	if(itemId <= 0 || itemCount <= 0)
		return;

	std::vector<INT32> recipients = pClan->participants;
	std::sort(recipients.begin(), recipients.end());
	recipients.erase(std::unique(recipients.begin(), recipients.end()), recipients.end());
	for(size_t n = 0; n < recipients.size(); n++)
	{
		g_DB.RequestItemDeliveryAdd((UINT)recipients[n], itemId, itemCount, 0, 0);
		g_Logger.Add(L"ClanTournament clan[%s][%d] place[%d] charId[%d] prize item[%d] count[%d]",
			pClan->clanName.c_str(), pClan->clanId, place, recipients[n], itemId, itemCount);
	}
}

void ClanTournament::GiveConfiguredPrizes()
{
	if(m_prizesDelivered)
		return;
	m_prizesDelivered = TRUE;
	GiveClanPrize(m_place1ClanId, 1);
	GiveClanPrize(m_place2ClanId, 2);
	GiveClanPrize(m_place3ClanId, 3);
	GiveClanPrize(m_place4ClanId, 4);
}

void ClanTournament::GiveParticipationPrize()
{
	if(m_participationDelivered)
		return;
	m_participationDelivered = TRUE;
	if(m_participationItemId <= 0 || m_participationItemCount <= 0)
		return;

	std::set<INT32> delivered;
	for(size_t clanIndex = 0; clanIndex < m_clans.size(); clanIndex++)
	{
		for(size_t memberIndex = 0; memberIndex < m_clans[clanIndex].participants.size(); memberIndex++)
		{
			INT32 charId = m_clans[clanIndex].participants[memberIndex];
			if(charId > 0 && delivered.insert(charId).second)
			{
				g_DB.RequestItemDeliveryAdd((UINT)charId, m_participationItemId, m_participationItemCount, 0, 0);
				g_Logger.Add(L"ClanTournament participation clan[%s][%d] charId[%d] item[%d] count[%d]",
					m_clans[clanIndex].clanName.c_str(), m_clans[clanIndex].clanId, charId,
					m_participationItemId, m_participationItemCount);
			}
		}
	}
}

void ClanTournament::AddRankPoints(INT32 clanId, const std::wstring& clanName, INT32 points, const WCHAR* reason)
{
	if(!m_rankEnabled || clanId <= 0 || points <= 0)
		return;
	ClanTournamentRankInfo& info = m_rankPoints[clanId];
	if(!clanName.empty())
		info.clanName = clanName;
	if(info.clanName.empty())
		info.clanName = L"-";
	info.points += points;
	g_Logger.Add(L"ClanTournament rank clan[%s][%d] points[%d] total[%d] reason[%s]",
		info.clanName.c_str(), clanId, points, info.points, reason ? reason : L"-");
}

void ClanTournament::GiveRankPoints()
{
	if(m_rankDelivered)
		return;
	m_rankDelivered = TRUE;
	if(!m_rankEnabled)
		return;

	for(size_t n = 0; n < m_clans.size(); n++)
	{
		if(!m_clans[n].participants.empty())
			AddRankPoints(m_clans[n].clanId, m_clans[n].clanName, m_rankPointsParticipation, L"participacion");
	}
	ClanTournamentClan* pClan = GetClan(m_place1ClanId);
	if(pClan && !pClan->participants.empty()) AddRankPoints(pClan->clanId, pClan->clanName, m_rankPointsFirst, L"primer puesto");
	pClan = GetClan(m_place2ClanId);
	if(pClan && !pClan->participants.empty()) AddRankPoints(pClan->clanId, pClan->clanName, m_rankPointsSecond, L"segundo puesto");
	pClan = GetClan(m_place3ClanId);
	if(pClan && !pClan->participants.empty()) AddRankPoints(pClan->clanId, pClan->clanName, m_rankPointsThird, L"tercer puesto");
	pClan = GetClan(m_place4ClanId);
	if(pClan && !pClan->participants.empty()) AddRankPoints(pClan->clanId, pClan->clanName, m_rankPointsFourth, L"cuarto puesto");
	SaveRankPoints();
}

void ClanTournament::LoadRankPoints()
{
	if(m_rankFile.empty())
		return;
	FILE* file = NULL;
	_wfopen_s(&file, m_rankFile.c_str(), L"rt, ccs=UNICODE");
	if(!file)
	{
		g_Log.Add(CLog::Blue, "[ClanTournament] Rank file not found yet [%S].", m_rankFile.c_str());
		return;
	}

	std::map<INT32, ClanTournamentRankInfo> loaded;
	WCHAR lineBuffer[8192];
	while(fgetws(lineBuffer, (INT32)(sizeof(lineBuffer) / sizeof(lineBuffer[0])), file))
	{
		std::wstring line = lineBuffer;
		CT_TrimRight(line);
		if(line.empty() || line[0] == L'#')
			continue;
		size_t split1 = line.find(L'\t');
		size_t split2 = (split1 == std::wstring::npos ? std::wstring::npos : line.find(L'\t', split1 + 1));
		if(split1 == std::wstring::npos || split2 == std::wstring::npos)
			continue;
		INT32 clanId = _wtoi(line.substr(0, split1).c_str());
		INT32 points = _wtoi(line.substr(split1 + 1, split2 - split1 - 1).c_str());
		if(clanId <= 0)
			continue;
		ClanTournamentRankInfo info;
		info.points = (points > 0 ? points : 0);
		info.clanName = line.substr(split2 + 1);
		CT_TrimRight(info.clanName);
		loaded[clanId] = info;
	}
	fclose(file);
	m_rankPoints = loaded;
	g_Log.Add(CLog::Blue, "[ClanTournament] Loaded rank [%d] clans from [%S].", (INT32)loaded.size(), m_rankFile.c_str());
}

void ClanTournament::SaveRankPoints()
{
	if(m_rankFile.empty())
		return;
	std::wstring temporaryFile = m_rankFile + L".tmp";
	FILE* file = NULL;
	_wfopen_s(&file, temporaryFile.c_str(), L"wt, ccs=UNICODE");
	if(!file)
	{
		g_Log.Add(CLog::Error, "[ClanTournament] Cannot write rank file [%S].", temporaryFile.c_str());
		return;
	}

	fputws(L"# clanId\tpoints\tclanName\r\n", file);
	for(std::map<INT32, ClanTournamentRankInfo>::const_iterator it = m_rankPoints.begin(); it != m_rankPoints.end(); ++it)
		fwprintf(file, L"%d\t%d\t%s\r\n", it->first, it->second.points, it->second.clanName.c_str());
	if(fclose(file) != 0)
	{
		g_Log.Add(CLog::Error, "[ClanTournament] Cannot close rank file [%S].", temporaryFile.c_str());
		return;
	}
	if(!MoveFileExW(temporaryFile.c_str(), m_rankFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		g_Log.Add(CLog::Error, "[ClanTournament] Cannot replace rank file [%S] error[%u].", m_rankFile.c_str(), GetLastError());
}

void ClanTournament::FinishTournament()
{
	if(m_place1ClanId <= 0)
	{
		INT32 onlyClan = 0;
		if(GetSingleActiveClan(onlyClan))
		{
			if(EnsureChampionEligibility(onlyClan))
				SetClanPlace(onlyClan, 1);
			else
				SetClanEliminated(onlyClan, TRUE);
		}
	}

	GiveConfiguredPrizes();
	GiveParticipationPrize();
	GiveRankPoints();
	if(m_place1ClanId > 0)
	{
		std::wstring message = Utils::ReplaceString(m_msgChampion, L"$winner", m_place1Name, true);
		SendAnnouncement(message, TRUE);
	}
	SendAnnouncement(m_msgEnd, TRUE);
	ResetTournament(TRUE, FALSE);
}

void ClanTournament::SendAnnouncement(const std::wstring& message, BOOL global)
{
	if(!m_showAnnouncements || message.empty())
		return;
	if(global)
		Utils::BroadcastToAllUser_Announce(message.c_str());
	else
	{
		FVector position;
		position.x = m_team1Pos.x;
		position.y = m_team1Pos.y;
		position.z = m_team1Pos.z;
		Utils::BroadcastToAllUser_AnnounceDist(message.c_str(), 30000, position);
	}
}

void ClanTournament::SendMatchAnnouncement(const std::wstring& message)
{
	SendAnnouncement(message, FALSE);
}

std::wstring ClanTournament::ReplaceClanTokens(std::wstring message) const
{
	message = Utils::ReplaceString(message, L"$clan1", m_currentClan1Name, true);
	message = Utils::ReplaceString(message, L"$clan2", m_currentClan2Name, true);
	return message;
}

std::wstring ClanTournament::GetStateName() const
{
	switch(m_state)
	{
	case ClanTournamentStateRegistration: return L"Registro";
	case ClanTournamentStateFixture: return L"Fixture";
	case ClanTournamentStateBetweenMatches: return L"Entre peleas";
	case ClanTournamentStatePrepare: return L"Preparacion";
	case ClanTournamentStateFight: return L"Pelea";
	case ClanTournamentStateFinishMatch: return L"Finalizando pelea";
	default: return L"Cerrado";
	}
}

void ClanTournament::ShowBoard(User* pUser)
{
	if(!pUser || !pUser->ValidUser())
		return;
	const WCHAR* baseHtml = g_HtmlCache.Get(m_boardHtml);
	if(!baseHtml)
	{
		pUser->SendSystemMessage(L"No se encontro clan_tournament.htm en el cache HTML.");
		return;
	}

	std::wstring html(baseHtml);
	std::wstring clanName = L"Sin clan";
	BOOL registered = FALSE;
	if(pUser->pSD->nPledgeID > 0)
	{
		INT32 leaderDBID = 0;
		INT32 clanLevel = 0;
		std::wstring pledgeName;
		if(g_PledgeDB.GetPledgeInfo(pUser->pSD->nPledgeID, pledgeName, leaderDBID, clanLevel))
			clanName = pledgeName;
		registered = (FindRegisteredClanIndex(pUser->pSD->nPledgeID) >= 0);
	}

	html = Utils::ReplaceString(html, L"<?CLAN_NAME?>", CT_HtmlEscape(clanName), true);
	html = Utils::ReplaceString(html, L"<?STATE?>", GetStateName(), true);
	html = Utils::ReplaceString(html, L"<?REGISTERED?>", Utils::IntToWString((INT32)m_registeredClans.size()), true);
	html = Utils::ReplaceString(html, L"<?MAX_CLANS?>", Utils::IntToWString(m_maxClans), true);
	html = Utils::ReplaceString(html, L"<?REGISTRATION_STATUS?>", (registered ? L"Inscripto" : L"No inscripto"), true);
	html = Utils::ReplaceString(html, L"<?ENTRY_COUNT?>", Utils::IntToWString(m_entryItemCount), true);
	html = Utils::ReplaceString(html, L"<?ENTRY_NAME?>", CT_HtmlEscape(m_entryItemName), true);
	html = Utils::ReplaceString(html, L"<?ENTRY_ICON?>", m_entryItemIcon, true);
	html = Utils::ReplaceString(html, L"<?PRIZE_NAME?>", CT_HtmlEscape(m_prizeItemName), true);
	html = Utils::ReplaceString(html, L"<?PRIZE_ICON?>", m_prizeItemIcon, true);
	html = Utils::ReplaceString(html, L"<?PRIZE1_COUNT?>", Utils::IntToWString(m_prize1ItemCount), true);
	html = Utils::ReplaceString(html, L"<?PRIZE2_COUNT?>", Utils::IntToWString(m_prize2ItemCount), true);
	html = Utils::ReplaceString(html, L"<?PRIZE3_COUNT?>", Utils::IntToWString(m_prize3ItemCount), true);
	html = Utils::ReplaceString(html, L"<?PRIZE4_COUNT?>", Utils::IntToWString(m_prize4ItemCount), true);
	html = Utils::ReplaceString(html, L"<?PARTICIPATION_COUNT?>", Utils::IntToWString(m_participationItemCount), true);
	html = Utils::ReplaceString(html, L"<?ALL_DEAD_SECONDS?>", Utils::IntToWString(m_allDeadConfirmTime), true);
	pUser->ShowHTML(m_boardHtml.c_str(), html.c_str(), 0);
}

void ClanTournament::ShowFixture(User* pUser, INT32 page)
{
	if(!pUser || !pUser->ValidUser())
		return;
	const WCHAR* baseHtml = g_HtmlCache.Get(m_fixtureHtml);
	if(!baseHtml)
	{
		pUser->SendSystemMessage(L"No se encontro el HTML del fixture.");
		return;
	}

	const INT32 pageSize = 16;
	INT32 total = (INT32)(m_clans.empty() ? m_registeredClans.size() : m_clans.size());
	INT32 maxPage = (total > 0 ? (total - 1) / pageSize : 0);
	if(page < 0) page = 0;
	if(page > maxPage) page = maxPage;
	const std::vector<ClanTournamentClan>& source = (m_clans.empty() ? m_registeredClans : m_clans);
	INT32 begin = page * pageSize;
	INT32 end = begin + pageSize;
	if(end > total) end = total;

	std::wstringstream rows;
	for(INT32 n = begin; n < end; n++)
	{
		std::wstring result = L"En competencia";
		if(source[n].place > 0) result = L"Puesto " + Utils::IntToWString(source[n].place);
		else if(source[n].eliminated) result = L"Eliminado";
		rows << L"<tr><td width=35 align=center>" << (n + 1)
			 << L"</td><td width=145>" << CT_HtmlEscape(source[n].clanName)
			 << L"</td><td width=55 align=center>" << source[n].round
			 << L"</td><td width=100 align=center>" << result << L"</td></tr>";
	}
	if(total == 0)
		rows << L"<tr><td width=335 align=center>No hay clanes registrados.</td></tr>";

	std::wstring html(baseHtml);
	html = Utils::ReplaceString(html, m_fixturePlaceholder, rows.str(), true);
	html = Utils::ReplaceString(html, L"<?PAGE?>", Utils::IntToWString(page + 1), true);
	html = Utils::ReplaceString(html, L"<?PAGES?>", Utils::IntToWString(maxPage + 1), true);
	html = Utils::ReplaceString(html, L"<?PREV_PAGE?>", Utils::IntToWString(page > 0 ? page - 1 : 0), true);
	html = Utils::ReplaceString(html, L"<?NEXT_PAGE?>", Utils::IntToWString(page < maxPage ? page + 1 : maxPage), true);
	pUser->ShowHTML(m_fixtureHtml.c_str(), html.c_str(), 0);
}

void ClanTournament::ShowRanking(User* pUser, INT32 page)
{
	if(!pUser || !pUser->ValidUser())
		return;
	const WCHAR* baseHtml = g_HtmlCache.Get(m_rankHtml);
	if(!baseHtml)
	{
		pUser->SendSystemMessage(L"No se encontro el HTML del ranking.");
		return;
	}

	std::vector<ClanTournamentRankRow> ranking;
	if(m_rankEnabled)
	{
		for(std::map<INT32, ClanTournamentRankInfo>::const_iterator it = m_rankPoints.begin(); it != m_rankPoints.end(); ++it)
		{
			if(it->second.points <= 0)
				continue;
			ClanTournamentRankRow row;
			row.clanId = it->first;
			row.clanName = it->second.clanName;
			row.points = it->second.points;
			ranking.push_back(row);
		}
	}
	std::sort(ranking.begin(), ranking.end(), CT_RankSort);
	if((INT32)ranking.size() > m_rankTopCount)
		ranking.resize(m_rankTopCount);

	const INT32 pageSize = 16;
	INT32 total = (INT32)ranking.size();
	INT32 maxPage = (total > 0 ? (total - 1) / pageSize : 0);
	if(page < 0) page = 0;
	if(page > maxPage) page = maxPage;
	INT32 begin = page * pageSize;
	INT32 end = begin + pageSize;
	if(end > total) end = total;

	std::wstringstream rows;
	for(INT32 n = begin; n < end; n++)
	{
		rows << L"<tr><td width=40 align=center>" << (n + 1)
			 << L"</td><td width=190>" << CT_HtmlEscape(ranking[n].clanName)
			 << L"</td><td width=70 align=center>" << ranking[n].points << L"</td></tr>";
	}
	if(!m_rankEnabled)
		rows << L"<tr><td width=300 align=center>Ranking desactivado.</td></tr>";
	else if(total == 0)
		rows << L"<tr><td width=300 align=center>Todavia no hay puntos.</td></tr>";

	std::wstring html(baseHtml);
	html = Utils::ReplaceString(html, m_rankPlaceholder, rows.str(), true);
	html = Utils::ReplaceString(html, L"<?PAGE?>", Utils::IntToWString(page + 1), true);
	html = Utils::ReplaceString(html, L"<?PAGES?>", Utils::IntToWString(maxPage + 1), true);
	html = Utils::ReplaceString(html, L"<?PREV_PAGE?>", Utils::IntToWString(page > 0 ? page - 1 : 0), true);
	html = Utils::ReplaceString(html, L"<?NEXT_PAGE?>", Utils::IntToWString(page < maxPage ? page + 1 : maxPage), true);
	pUser->ShowHTML(m_rankHtml.c_str(), html.c_str(), 0);
}

BOOL ClanTournament::ChargeEntry(User* pLeader)
{
	if(m_entryItemId <= 0 || m_entryItemCount <= 0)
		return TRUE;
	if(!pLeader || !pLeader->ValidUser() || !pLeader->inventory.HaveItemByClassID(m_entryItemId, m_entryItemCount))
		return FALSE;
	if(!pLeader->DeleteItemInInventory(m_entryItemId, m_entryItemCount))
		return FALSE;
	g_Logger.Add(L"ClanTournament registration clanId[%d] leader[%s][%d] paid item[%d] count[%d]",
		pLeader->pSD->nPledgeID, pLeader->pSD->wszName, pLeader->nDBID, m_entryItemId, m_entryItemCount);
	return TRUE;
}

void ClanTournament::RefundEntry(ClanTournamentClan& clan)
{
	if(!clan.entryPaid || clan.leaderCharId <= 0 || m_entryItemId <= 0 || m_entryItemCount <= 0)
		return;
	g_DB.RequestItemDeliveryAdd((UINT)clan.leaderCharId, m_entryItemId, m_entryItemCount, 0, 0);
	clan.entryPaid = FALSE;
	g_Logger.Add(L"ClanTournament refund clan[%s][%d] leaderId[%d] item[%d] count[%d]",
		clan.clanName.c_str(), clan.clanId, clan.leaderCharId, m_entryItemId, m_entryItemCount);
}

void ClanTournament::RefundAllEntries()
{
	for(size_t n = 0; n < m_registeredClans.size(); n++)
		RefundEntry(m_registeredClans[n]);
}

void ClanTournament::OpenRegistration(BOOL manualStart, User* pAdmin)
{
	if(!ValidateConfiguration(pAdmin, TRUE))
		return;
	if(m_state != ClanTournamentStateNone)
	{
		if(pAdmin) pAdmin->SendSystemMessage(L"El torneo de clanes ya esta activo.");
		return;
	}
	CSAutoLock combatEventStartLock(g_CombatEventStartLock);
	ResetTournament(TRUE, TRUE);
	// Reserva visible sin tomar locks ajenos: evita que otro evento arranque entre
	// la comprobacion y la apertura definitiva del registro.
	m_state = ClanTournamentStateRegistration;
	if(g_PvPEvents.IsActive() || g_TeamArenaEvent.IsActive() || g_TvT.IsActive() || g_Championship.IsActive())
	{
		m_state = ClanTournamentStateNone;
		if(pAdmin) pAdmin->SendSystemMessage(L"Hay otro evento de combate activo; el torneo de clanes no se abrio.");
		g_Log.Add(CLog::Blue, "[ClanTournament] Registration skipped because another event is active.");
		return;
	}

	m_registrationOpen = TRUE;
	m_state = ClanTournamentStateRegistration;
	m_stateTime = time(NULL);
	SendAnnouncement(m_msgRegistrationOpen, TRUE);
	if(manualStart && pAdmin)
		pAdmin->SendSystemMessage(L"Registro del torneo de clanes abierto.");
}

void ClanTournament::CloseRegistration(User* pAdmin)
{
	if(m_state != ClanTournamentStateRegistration)
	{
		if(pAdmin) pAdmin->SendSystemMessage(L"El registro del torneo de clanes no esta abierto.");
		return;
	}
	m_registrationOpen = FALSE;
	SendAnnouncement(m_msgRegistrationClose, TRUE);
	if((INT32)m_registeredClans.size() < m_minClans)
	{
		SendAnnouncement(m_msgNotEnoughClans, TRUE);
		ResetTournament(TRUE, m_refundEntryOnCancel);
		return;
	}
	GenerateFixture();
	m_state = ClanTournamentStateFixture;
	m_stateTime = time(NULL);
	if(pAdmin) pAdmin->SendSystemMessage(L"Registro cerrado y fixture generado.");
}

void ClanTournament::CancelTournament(BOOL announceCancel)
{
	if(announceCancel)
		SendAnnouncement(L"2902;;;Torneo de Clanes cancelado por la administracion.", TRUE);
	ResetTournament(TRUE, m_refundEntryOnCancel);
}

bool ClanTournament::Bypass(User* pUser, std::wstring bypass)
{
	if(!pUser || !pUser->ValidUser())
		return false;

	if(bypass == L"clan_tournament")
	{
		CSAutoLock clanTournamentLock(m_Lock);
		ShowBoard(pUser);
		return true;
	}
	if(bypass.find(L"clan_tournament_fixture?") == 0)
	{
		INT32 page = Parser::GetBypassValueInt(bypass.c_str(), L"page");
		CSAutoLock clanTournamentLock(m_Lock);
		ShowFixture(pUser, page);
		return true;
	}
	if(bypass.find(L"clan_tournament_ranking?") == 0)
	{
		INT32 page = Parser::GetBypassValueInt(bypass.c_str(), L"page");
		CSAutoLock clanTournamentLock(m_Lock);
		ShowRanking(pUser, page);
		return true;
	}
	if(bypass == L"clan_tournament_register")
	{
		CSAutoLock clanTournamentLock(m_Lock);
		if(!m_enabled || !m_registrationOpen || m_state != ClanTournamentStateRegistration)
		{
			pUser->SendSystemMessage(L"El registro del torneo de clanes esta cerrado.");
		}
		else if(pUser->pSD->nPledgeID <= 0 || !pUser->pSD->nIsPledgeLeader)
		{
			pUser->SendSystemMessage(L"Solo el lider de un clan puede inscribirlo.");
		}
		else if(pUser->pED->inEventPvp || pUser->pED->teamArenaMatchId > 0 ||
			pUser->pED->tvtUser.status != TvT::UserNone || pUser->pED->championshipUser.matchId > 0 ||
			pUser->olympiadUser.GetState() != 0)
		{
			pUser->SendSystemMessage(L"No puedes registrar el clan mientras participas en otro evento.");
		}
		else if(FindRegisteredClanIndex(pUser->pSD->nPledgeID) >= 0)
		{
			pUser->SendSystemMessage(L"Tu clan ya esta inscripto.");
		}
		else if((INT32)m_registeredClans.size() >= m_maxClans)
		{
			pUser->SendSystemMessage(L"El torneo ya alcanzo el maximo de clanes.");
		}
		else
		{
			std::wstring clanName;
			INT32 leaderDBID = 0;
			INT32 clanLevel = 0;
			if(!g_PledgeDB.GetPledgeInfo(pUser->pSD->nPledgeID, clanName, leaderDBID, clanLevel) ||
				leaderDBID != (INT32)pUser->nDBID)
			{
				pUser->SendSystemMessage(L"No se pudo validar el liderazgo del clan.");
			}
			else if(clanLevel < m_minClanLevel)
			{
				pUser->SendSystemMessage(L"El clan no tiene el nivel minimo requerido.");
			}
			else if(!ChargeEntry(pUser))
			{
				pUser->SendSystemMessage(L"No tienes los items necesarios para la inscripcion.");
			}
			else
			{
				ClanTournamentClan clan;
				clan.clanId = pUser->pSD->nPledgeID;
				clan.clanName = clanName;
				clan.leaderCharId = (INT32)pUser->nDBID;
				clan.leaderName = pUser->pSD->wszName;
				clan.entryPaid = (m_entryItemId > 0 && m_entryItemCount > 0);
				m_registeredClans.push_back(clan);
				pUser->SendSystemMessage(L"Tu clan fue inscripto en el torneo.");
				g_Logger.Add(L"ClanTournament registered clan[%s][%d] leader[%s][%d]",
					clan.clanName.c_str(), clan.clanId, clan.leaderName.c_str(), clan.leaderCharId);

				if(m_startWhenFull && (INT32)m_registeredClans.size() >= m_maxClans)
					CloseRegistration(NULL);
			}
		}
		ShowBoard(pUser);
		return true;
	}
	if(bypass == L"clan_tournament_unregister")
	{
		CSAutoLock clanTournamentLock(m_Lock);
		INT32 index = FindRegisteredClanIndex(pUser->pSD->nPledgeID);
		if(!m_registrationOpen || m_state != ClanTournamentStateRegistration)
			pUser->SendSystemMessage(L"Solo puedes retirar el clan mientras el registro esta abierto.");
		else if(index < 0)
			pUser->SendSystemMessage(L"Tu clan no esta inscripto.");
		else if(!pUser->pSD->nIsPledgeLeader || m_registeredClans[index].leaderCharId != (INT32)pUser->nDBID)
			pUser->SendSystemMessage(L"Solo el lider que inscribio el clan puede retirarlo.");
		else
		{
			RefundEntry(m_registeredClans[index]);
			m_registeredClans.erase(m_registeredClans.begin() + index);
			pUser->SendSystemMessage(L"Tu clan fue retirado del torneo.");
		}
		ShowBoard(pUser);
		return true;
	}

	return false;
}

bool ClanTournament::AdminCommand(User* pUser, std::wstring params)
{
	if(!pUser || !pUser->ValidUser() || !pUser->pSocket || !pUser->pSD->nBuilder ||
		!CBuilderCommand::ValidateBuilderAccount(pUser->pSocket->accountId))
		return false;

	std::wstringstream stream;
	stream << params;
	std::wstring command;
	stream >> command;
	if(command.empty() || command == L"status")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		std::wstringstream status;
		status << L"ClanTournament: " << g_ClanTournament.GetStateName()
			<< L", registrados " << g_ClanTournament.m_registeredClans.size()
			<< L"/" << g_ClanTournament.m_maxClans
			<< L", ronda " << g_ClanTournament.m_round;
		if(g_ClanTournament.m_currentMatchId > 0)
			status << L", match " << g_ClanTournament.m_currentClan1Name << L" vs " << g_ClanTournament.m_currentClan2Name
				<< L" (" << g_ClanTournament.m_currentTeam1.size() << L" vs " << g_ClanTournament.m_currentTeam2.size() << L")";
		pUser->SendSystemMessage(status.str().c_str());
		return true;
	}
	if(command == L"open")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		g_ClanTournament.OpenRegistration(TRUE, pUser);
		return true;
	}
	if(command == L"close")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		g_ClanTournament.CloseRegistration(pUser);
		return true;
	}
	if(command == L"cancel")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		g_ClanTournament.CancelTournament(TRUE);
		pUser->SendSystemMessage(L"Torneo de clanes cancelado.");
		return true;
	}
	if(command == L"next")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		if(g_ClanTournament.m_state == ClanTournamentStateRegistration)
			g_ClanTournament.CloseRegistration(pUser);
		else if(g_ClanTournament.m_state == ClanTournamentStateFixture || g_ClanTournament.m_state == ClanTournamentStateBetweenMatches)
		{
			g_ClanTournament.m_state = ClanTournamentStateBetweenMatches;
			g_ClanTournament.m_stateTime = 0;
		}
		else
			pUser->SendSystemMessage(L"No se puede forzar next durante una pelea.");
		return true;
	}
	if(command == L"reload")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		if(g_ClanTournament.m_state != ClanTournamentStateNone)
			pUser->SendSystemMessage(L"Cancela o termina el torneo antes de recargar la configuracion.");
		else
		{
			g_ClanTournament.LoadINI();
			pUser->SendSystemMessage(L"Configuracion del torneo de clanes recargada.");
		}
		return true;
	}
	if(command == L"reload_rank")
	{
		CSAutoLock clanTournamentLock(g_ClanTournament.m_Lock);
		g_ClanTournament.LoadRankPoints();
		pUser->SendSystemMessage(L"Ranking de clanes recargado.");
		return true;
	}

	pUser->SendSystemMessage(L"Uso: //clan_tournament status|open|close|cancel|next|reload|reload_rank");
	return true;
}

void ClanTournament::TimerExpired()
{
	time_t currentTime = time(NULL);
	CSAutoLock clanTournamentLock(m_Lock);
	CheckSchedule(currentTime);

	if(m_state == ClanTournamentStateRegistration)
	{
		time_t remaining = (m_stateTime + m_registerTime) - currentTime;
		if(remaining > 0)
		{
			if(remaining == 60 || remaining == 30 || remaining == 10)
			{
				std::wstring message = Utils::ReplaceString(m_msgRegistrationRemind, L"[param]", Utils::IntToWString((INT32)remaining), true);
				SendAnnouncement(message, TRUE);
			}
		}
		else
			CloseRegistration(NULL);
	}
	else if(m_state == ClanTournamentStateFixture)
	{
		if((m_stateTime + m_fixtureTime) <= currentTime)
		{
			m_state = ClanTournamentStateBetweenMatches;
			m_stateTime = currentTime;
		}
	}
	else if(m_state == ClanTournamentStateBetweenMatches)
	{
		if((m_stateTime + m_betweenMatchesTime) <= currentTime)
			HandleNextMatch();
	}
	else if(m_state == ClanTournamentStatePrepare)
	{
		time_t remaining = (m_stateTime + m_countDownTime) - currentTime;
		if(remaining > 0)
		{
			if(remaining == 60 || remaining == 30 || remaining == 15 || remaining == 10 || remaining <= 5)
			{
				std::wstring message = Utils::ReplaceString(m_msgCountdown, L"[param]", Utils::IntToWString((INT32)remaining), true);
				SendMatchAnnouncement(message);
			}
			if(remaining == 10)
				KillBufferNpcs();
		}
		else
		{
			KillBufferNpcs();
			UnlockCurrentTeams();
			m_team1AllDeadSince = 0;
			m_team2AllDeadSince = 0;
			m_state = ClanTournamentStateFight;
			m_stateTime = currentTime;
			SendMatchAnnouncement(ReplaceClanTokens(m_msgFight));
		}
	}
	else if(m_state == ClanTournamentStateFight)
	{
		INT32 winnerSide = EvaluateWinner(currentTime);
		if(winnerSide == 1)
		{
			ResolveCurrentMatch(m_currentClan1Id, m_currentClan2Id, TRUE);
			m_state = ClanTournamentStateFinishMatch;
			m_stateTime = currentTime;
		}
		else if(winnerSide == 2)
		{
			ResolveCurrentMatch(m_currentClan2Id, m_currentClan1Id, TRUE);
			m_state = ClanTournamentStateFinishMatch;
			m_stateTime = currentTime;
		}
		else if(m_fightTime > 0 && (m_stateTime + m_fightTime) <= currentTime)
		{
			BOOL team1Grace = (m_team1AllDeadSince > 0 &&
				(currentTime - m_team1AllDeadSince) < m_allDeadConfirmTime);
			BOOL team2Grace = (m_team2AllDeadSince > 0 &&
				(currentTime - m_team2AllDeadSince) < m_allDeadConfirmTime);
			if(!team1Grace && !team2Grace)
			{
				ResolveByStatus();
				m_state = ClanTournamentStateFinishMatch;
				m_stateTime = currentTime;
			}
		}
	}
	else if(m_state == ClanTournamentStateFinishMatch)
	{
		if((m_stateTime + m_finishDelay) <= currentTime)
		{
			BOOL finishTournament = m_finishTournamentPending;
			CleanupCurrentMatch();
			ResetCurrentMatch();
			if(finishTournament)
				FinishTournament();
			else
			{
				m_state = ClanTournamentStateBetweenMatches;
				m_stateTime = currentTime;
			}
		}
	}
}

bool ClanTournament::CanAttack(User* pAttacker, User* pTarget)
{
	if(!pAttacker || !pTarget)
		return true;
	INT32 attackerMatch = pAttacker->pED->clanTournamentMatchId;
	INT32 targetMatch = pTarget->pED->clanTournamentMatchId;
	if(attackerMatch <= 0 && targetMatch <= 0)
		return true;
	if(attackerMatch <= 0 || targetMatch <= 0 || attackerMatch != targetMatch)
		return false;
	if(attackerMatch != (INT32)m_currentMatchId || m_state != ClanTournamentStateFight)
		return false;
	if(pAttacker->pED->clanTournamentSide == pTarget->pED->clanTournamentSide)
		return false;
	return true;
}

bool ClanTournament::CanTarget(User* pUser, User* pTarget) const
{
	if(!pUser || !pTarget)
		return true;
	INT32 userMatch = pUser->pED->clanTournamentMatchId;
	INT32 targetMatch = pTarget->pED->clanTournamentMatchId;
	if(userMatch <= 0 && targetMatch <= 0)
		return true;
	return (userMatch > 0 && userMatch == targetMatch && userMatch == (INT32)m_currentMatchId);
}

bool ClanTournament::CanUseSkill(User* pUser, User* pTarget, CSkillInfo* pSkillInfo)
{
	if(!pUser || !pTarget)
		return true;
	INT32 userMatch = pUser->pED->clanTournamentMatchId;
	INT32 targetMatch = pTarget->pED->clanTournamentMatchId;
	if(userMatch <= 0 && targetMatch <= 0)
		return true;
	if(userMatch <= 0 || targetMatch <= 0 || userMatch != targetMatch)
		return false;
	if(userMatch != (INT32)m_currentMatchId)
		return false;
	if(pUser == pTarget)
		return true;
	BOOL offensive = TRUE;
	if(pSkillInfo)
		offensive = (pSkillInfo->nEffectPoint < 0 || pSkillInfo->nDebuff == 1 || pSkillInfo->IsMeleeAtk());
	if(pUser->pED->clanTournamentSide == pTarget->pED->clanTournamentSide)
		return !offensive;
	return (m_state == ClanTournamentStateFight && offensive);
}

bool ClanTournament::CanApplySkill(CCreature* pSource, CCreature* pTarget, CSkillInfo* pSkillInfo)
{
	return true;	//CREO QUE ME ESTABA HACIENDO FALLAR A VECES PORQUE EL SUMMON LE TENIA QUE TIRAR EL BUFF GATO O ONY AL TARGET



	if(!pSource || !pTarget || !pSource->ValidCreature() || !pTarget->ValidCreature())
		return true;

	CObjectSP sourceOwnerSp;
	CObjectSP targetOwnerSp;
	User* pSourceOwner = CT_GetSkillOwner(sourceOwnerSp, pSource);
	User* pTargetOwner = CT_GetSkillOwner(targetOwnerSp, pTarget);
	BOOL sourceParticipant = IsUserParticipant(pSourceOwner);
	BOOL targetParticipant = IsUserParticipant(pTargetOwner);
	BOOL targetIsEventBuffer = (pTarget->nObjectID > 0 &&
		(pTarget->nObjectID == m_buffer1ServerId || pTarget->nObjectID == m_buffer2ServerId));
	if(targetIsEventBuffer && pSource != pTarget)
		return false;
	if(!sourceParticipant && !targetParticipant)
		return true;
	if(sourceParticipant && GetZoneIdAt((INT32)pSource->pSD->Pos.x, (INT32)pSource->pSD->Pos.y, (INT32)pSource->pSD->Pos.z) != m_arenaZoneId)
		return false;
	BOOL targetOutsideArena = (targetParticipant &&
		GetZoneIdAt((INT32)pTarget->pSD->Pos.x, (INT32)pTarget->pSD->Pos.y, (INT32)pTarget->pSD->Pos.z) != m_arenaZoneId);

	// Solo los buffers creados por este evento pueden asistir sin un User como dueno,
	// y unicamente durante la preparacion.
	if(targetParticipant && !pSourceOwner)
	{
		BOOL beneficialSkill = (pSkillInfo && pSkillInfo->nEffectPoint >= 0 &&
			pSkillInfo->nDebuff != 1 && !pSkillInfo->IsMeleeAtk());
		return (beneficialSkill && pSource->IsNPC() &&
			CanUseEventBuffer(pTargetOwner, pSource->nObjectID));
	}
	if(sourceParticipant && !pTargetOwner)
		return false;
	if(!pSourceOwner || !pTargetOwner)
		return false;
	// Un desplazamiento forzado no debe volver invulnerable al rival entre ticks.
	// Fuera del poligono solo conservamos la ofensiva del clan contrario; nunca
	// buffs, curas o resurrecciones del propio equipo.
	if(targetOutsideArena && (pSourceOwner == pTargetOwner ||
		pSourceOwner->pED->clanTournamentSide == pTargetOwner->pED->clanTournamentSide))
		return false;
	return CanUseSkill(pSourceOwner, pTargetOwner, pSkillInfo);
}

bool ClanTournament::AreOpponents(User* pUser, User* pOther)
{
	if(!pUser || !pOther || m_state != ClanTournamentStateFight)
		return false;
	if(pUser->pED->clanTournamentMatchId <= 0 || pUser->pED->clanTournamentMatchId != pOther->pED->clanTournamentMatchId)
		return false;
	return pUser->pED->clanTournamentSide > 0 && pOther->pED->clanTournamentSide > 0 &&
		pUser->pED->clanTournamentSide != pOther->pED->clanTournamentSide;
}

bool ClanTournament::CanTeleport(User* pUser, INT32 destinationZoneId) const
{
	if(!pUser || !pUser->ValidUser() || m_arenaZoneId <= 0)
		return true;
	if(pUser->pED->clanTournamentMatchId > 0)
	{
		return pUser->pED->clanTournamentMatchId == (INT32)m_currentMatchId &&
			pUser->pED->clanTournamentArenaZoneId == m_arenaZoneId &&
			destinationZoneId == m_arenaZoneId;
	}
	return destinationZoneId != m_arenaZoneId;
}

bool ClanTournament::CanUseEventBuffer(User* pUser, UINT npcObjectId) const
{
	if(!pUser || !pUser->ValidUser())
		return false;
	if(!IsUserParticipant(pUser))
		return true;
	BOOL basicAllowed = (m_state == ClanTournamentStatePrepare &&
		pUser->pED->clanTournamentMatchId == (INT32)m_currentMatchId &&
		pUser->pED->clanTournamentArenaZoneId == m_arenaZoneId &&
		npcObjectId > 0 &&
		(npcObjectId == m_buffer1ServerId || npcObjectId == m_buffer2ServerId));
	if(!basicAllowed)
		return false;
	CObjectSP bufferSp;
	CObject* pBufferObject = CObjectSP::FindObject(&bufferSp, npcObjectId);
	CCreature* pBuffer = pBufferObject ? pBufferObject->SafeCastCreature() : NULL;
	return (pBuffer && pBuffer->ValidCreature() && pBuffer->pSD->nAlive &&
		pBuffer->pSD->nNpcClassID == m_bufferNpcClassId &&
		GetZoneIdAt((INT32)pUser->pSD->Pos.x, (INT32)pUser->pSD->Pos.y, (INT32)pUser->pSD->Pos.z) == m_arenaZoneId &&
		GetZoneIdAt((INT32)pBuffer->pSD->Pos.x, (INT32)pBuffer->pSD->Pos.y, (INT32)pBuffer->pSD->Pos.z) == m_arenaZoneId &&
		pUser->CheckDistance(pBuffer, 250));
}

bool ClanTournament::IsActive() const
{
	return m_state != ClanTournamentStateNone;
}

bool ClanTournament::IsUserParticipant(User* pUser) const
{
	return pUser && pUser->ValidUser() && pUser->pED->clanTournamentMatchId > 0;
}

void ClanTournament::ValidateTerritory(User* pUser)
{
	if(!pUser || !pUser->ValidUser())
		return;
	INT32 zoneId = GetClanTournamentZoneId(pUser);
	BOOL shouldKick = FALSE;
	BOOL participantRemoved = FALSE;
	INT32 x = m_returnPos.x;
	INT32 y = m_returnPos.y;
	INT32 z = m_returnPos.z;

	{
		CSAutoLock clanTournamentLock(m_Lock);
		BOOL assigned = (pUser->pED->clanTournamentMatchId > 0 &&
			pUser->pED->clanTournamentMatchId == (INT32)m_currentMatchId &&
			pUser->pED->clanTournamentArenaZoneId == m_arenaZoneId);
		pUser->pED->inClanTournamentZone = (assigned && zoneId == m_arenaZoneId);

		// Salir de la arena por charge, knockback o desync cuenta como abandono.
		// Durante el teleport inicial clanTournamentLocked evita marcar el transito como salida.
		if(assigned && zoneId != m_arenaZoneId && !pUser->pED->clanTournamentLocked)
		{
			// El set tambien actua como lista de limpieza pendiente. Debe conservarse
			// durante FinishDelay aunque el resultado ya este resuelto.
			m_currentDropped.insert((INT32)pUser->nDBID);
			m_pendingCleanup[(INT32)pUser->nDBID] = m_returnPos;
			pUser->pED->clanTournamentMatchId = 0;
			pUser->pED->clanTournamentClanId = 0;
			pUser->pED->clanTournamentSide = 0;
			pUser->pED->clanTournamentArenaZoneId = 0;
			pUser->pED->clanTournamentLocked = FALSE;
			pUser->pED->inClanTournamentZone = FALSE;
			if(pUser->pSD->teamType == 1 || pUser->pSD->teamType == 2)
				pUser->pSD->teamType = 0;
			shouldKick = TRUE;
			participantRemoved = TRUE;
		}
		else if(zoneId == m_arenaZoneId && !assigned)
		{
			INT32 territoryId = g_TerritoryChecker.IsInTerritory(pUser, CLAN_TOURNAMENT_ZONE);
			CTerritoryEx* pTerritory = (territoryId > 0 ? g_TerritoryChecker.GetTerritory(territoryId) : NULL);
			CClanTournamentTerritory* pClanTerritory = (pTerritory ? pTerritory->SafeCastClanTournamentTerritory() : NULL);
			if(pClanTerritory)
			{
				IVector kickOut = pClanTerritory->GetKickOutPos();
				if(kickOut.x != 0 || kickOut.y != 0 || kickOut.z != 0)
				{
					x = kickOut.x;
					y = kickOut.y;
					z = kickOut.z;
				}
			}
			shouldKick = TRUE;
		}
	}

	if(participantRemoved)
	{
		pUser->SetUserInfoChanged();
		pUser->SetCharInfoChanged();
	}
	if(shouldKick && (x != 0 || y != 0 || z != 0))
		PlayerAction::OnTeleportToLocation(pUser, x, y, z, false);
}

void ClanTournament::OnEnterWorld(User* pUser)
{
	if(!pUser || !pUser->ValidUser())
		return;
	CSAutoLock clanTournamentLock(m_Lock);
	std::map<INT32, ClanTournamentLoc>::iterator pending = m_pendingCleanup.find((INT32)pUser->nDBID);
	if(pending != m_pendingCleanup.end())
	{
		ClanTournamentLoc returnPos = pending->second;
		if(RestoreParticipantState(pUser, returnPos))
			m_pendingCleanup.erase(pending);
	}
}

void ClanTournament::OnLeaveWorld(User* pUser)
{
	if(!pUser || !pUser->ValidUser() || pUser->pED->clanTournamentMatchId <= 0)
		return;
	CSAutoLock clanTournamentLock(m_Lock);
	if(pUser->pED->clanTournamentMatchId == (INT32)m_currentMatchId)
	{
		m_currentDropped.insert((INT32)pUser->nDBID);
		m_pendingCleanup[(INT32)pUser->nDBID] = m_returnPos;
		pUser->pED->clanTournamentMatchId = 0;
		pUser->pED->clanTournamentClanId = 0;
		pUser->pED->clanTournamentSide = 0;
		pUser->pED->clanTournamentArenaZoneId = 0;
		pUser->pED->clanTournamentLocked = FALSE;
		pUser->pED->inClanTournamentZone = FALSE;
		if(pUser->pSD->teamType == 1 || pUser->pSD->teamType == 2)
			pUser->pSD->teamType = 0;
	}
}

bool ClanTournament::ExecuteResurrection(CCreature* pTarget, CCreature* pSource, INT32 percent)
{
	typedef bool (*ResurrectFunction)(CCreature*, CCreature*, INT32);
	ResurrectFunction resurrect = (ResurrectFunction)0x518070L;
	User* pQuickUser = (pTarget && pTarget->ValidCreature() ? pTarget->SafeCastUser() : NULL);
	if(!pQuickUser || !pQuickUser->ValidUser() || pQuickUser->pED->clanTournamentMatchId <= 0)
		return resurrect(pTarget, pSource, percent);

	// La escritura nativa de nAlive y la decision del quinto segundo comparten
	// el mismo lock. Asi una resurreccion iniciada antes de resolver siempre se
	// observa completa, y una iniciada despues ve el match ya finalizado.
	CSAutoLock clanTournamentLock(m_Lock);
	bool result = resurrect(pTarget, pSource, percent);
	if(result && pTarget && pTarget->ValidCreature())
	{
		User* pUser = pTarget->SafeCastUser();
		if(pUser && pUser->ValidUser() && m_state == ClanTournamentStateFight &&
			pUser->pED->clanTournamentMatchId == (INT32)m_currentMatchId &&
			pUser->pED->clanTournamentArenaZoneId == m_arenaZoneId &&
			m_currentDropped.find((INT32)pUser->nDBID) == m_currentDropped.end() &&
			IsUserInConfiguredZone(pUser, m_arenaZoneId))
		{
			if(pUser->pED->clanTournamentSide == 1)
				m_team1AllDeadSince = 0;
			else if(pUser->pED->clanTournamentSide == 2)
				m_team2AllDeadSince = 0;
		}
	}
	return result;
}
