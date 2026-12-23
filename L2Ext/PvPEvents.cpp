#include "StdAfx.h"
#include "PvPEvents.h"
#include "TerritoryData.h"
#include "PlayerAction.h"
#include "HTMLCacheManager.h"
#include "HtmlCache.h"
#include "DB.h"
#include "Hair2Slot.h"
#include "ClanTournament.h"
#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <cstdio>

PvPEvents g_PvPEvents;

extern BOOL g_torneo;

static int PvPEvents_ReadINI2(const TCHAR* key1, const TCHAR* key2, int defaultValue)
{
	int ret = GetPrivateProfileInt(_T("TORNEO_PVP"), key1, -2147483000, g_CustomConfigFile);
	if(ret == -2147483000)
	{
		ret = GetPrivateProfileInt(_T("TORNEO_PVP"), key2, defaultValue, g_CustomConfigFile);
	}
	return ret;
}

static void PvPEvents_NormalizeScheduleString(std::wstring& s)
{
	for(size_t n = 0; n < s.size(); n++)
	{
		if(s[n] == L'/' || s[n] == L',' || s[n] == L';' || s[n] == L'|' || s[n] == L'\t')
			s[n] = L' ';
	}
}

static BOOL PvPEvents_ParseScheduleToken(const std::wstring& token, INT32 fallbackMinute, INT32& outHour, INT32& outMinute)
{
	outHour = 0;
	outMinute = 0;

	if(token.empty())
		return FALSE;

	size_t p = token.find(L':');
	if(p != std::wstring::npos)
	{
		std::wstring h = token.substr(0, p);
		std::wstring m = token.substr(p + 1);
		outHour = (INT32)_wtoi(h.c_str());
		outMinute = (INT32)_wtoi(m.c_str());
	}
	else
	{
		outHour = (INT32)_wtoi(token.c_str());
		outMinute = fallbackMinute;
	}

	if(outHour < 0 || outHour > 23)
		return FALSE;
	if(outMinute < 0 || outMinute > 59)
		return FALSE;

	return TRUE;
}

static void PvPEvents_TrimRight(std::wstring& s)
{
	while(!s.empty())
	{
		wchar_t c = s[s.size() - 1];
		if(c == L'\r' || c == L'\n' || c == L' ' || c == L'\t')
			s.erase(s.size() - 1);
		else
			break;
	}
}

static bool PvPEvents_TournamentRankSort(const PvPTournamentRankRow& a, const PvPTournamentRankRow& b)
{
	if(a.points != b.points)
		return (a.points > b.points);
	return (a.charName < b.charName);
}

void PvPEvents::LoadScheduleConfig()
{
	guard;

	m_scheduleTimes.clear();
	for(INT32 n = 0; n < 7; n++)
		m_scheduleDayFlag[n] = FALSE;

	m_scheduleEnabled = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoScheduleEnabled"), -1, g_CustomConfigFile);
	if(m_scheduleEnabled < 0)
		m_scheduleEnabled = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("ScheduleEnabled"), -1, g_CustomConfigFile);

	UINT dayFlag = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("DayFlag"), 0, g_CustomConfigFile);
	for(UINT i = 0; i < 7; i++)
	{
		m_scheduleDayFlag[i] = ((dayFlag % 10) == 1);
		dayFlag /= 10;
	}

	INT32 fallbackMinute = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("StartMinute"), 0, g_CustomConfigFile);
	if(fallbackMinute < 0 || fallbackMinute > 59)
		fallbackMinute = 0;

	TCHAR sTemp[8192];
	memset(sTemp, 0, sizeof(sTemp));
	GetPrivateProfileString(_T("TORNEO_PVP"), _T("StartHour"), 0, sTemp, 8192, g_CustomConfigFile);

	if(sTemp[0] != 0)
	{
		std::wstring value = sTemp;
		ParseScheduleStartTimes(value, fallbackMinute);
	}

	if(m_scheduleEnabled < 0)
		m_scheduleEnabled = (m_scheduleTimes.size() > 0) ? TRUE : FALSE;

	g_Log.Add(CLog::Blue, "[%s] ScheduleEnabled[%d] Times[%d].", __FUNCTION__, (INT32)m_scheduleEnabled, (INT32)m_scheduleTimes.size());

	unguard;
}

void PvPEvents::ParseScheduleStartTimes(const std::wstring& value, INT32 fallbackMinute)
{
	guard;

	std::wstring normalized = value;
	PvPEvents_NormalizeScheduleString(normalized);

	std::wstringstream sstr;
	sstr << normalized;

	std::wstring token;
	while(sstr >> token)
	{
		INT32 hour = 0;
		INT32 minute = 0;
		if(PvPEvents_ParseScheduleToken(token, fallbackMinute, hour, minute))
		{
			BOOL duplicated = FALSE;
			for(size_t n = 0; n < m_scheduleTimes.size(); n++)
			{
				if(m_scheduleTimes[n].hour == hour && m_scheduleTimes[n].minute == minute)
				{
					duplicated = TRUE;
					break;
				}
			}

			if(!duplicated)
			{
				PvPTournamentScheduleTime st;
				st.hour = hour;
				st.minute = minute;
				m_scheduleTimes.push_back(st);
			}
		}
	}

	unguard;
}

BOOL PvPEvents::IsScheduleDayEnabled(INT32 day)
{
	if(day < 0 || day >= 7)
		return FALSE;
	return m_scheduleDayFlag[day];
}

void PvPEvents::CheckScheduleStart(time_t currentTime)
{
	guard;
	(void)currentTime;

	if(!m_scheduleEnabled)
	{
		unguard;
		return;
	}

	if(m_scheduleTimes.size() == 0)
	{
		unguard;
		return;
	}

	// Si hay un torneo activo, no se dispara otro horario encima.
	if(m_lpEvent || m_state != StateNone)
	{
		unguard;
		return;
	}

	tm ti;
	GetTimeInfo(ti);

	if(!IsScheduleDayEnabled(ti.tm_wday))
	{
		unguard;
		return;
	}

	INT32 nowMinute = (INT32)(ti.tm_hour * 60 + ti.tm_min);

	for(size_t n = 0; n < m_scheduleTimes.size(); n++)
	{
		INT32 startMinute = (INT32)(m_scheduleTimes[n].hour * 60 + m_scheduleTimes[n].minute);
		if(nowMinute != startMinute)
			continue;

		// Evita abrir varias veces dentro del mismo minuto.
		if(m_lastScheduleYear == ti.tm_year &&
			m_lastScheduleYDay == ti.tm_yday &&
			m_lastScheduleMinute == nowMinute)
		{
			unguard;
			return;
		}

		m_lastScheduleYear = ti.tm_year;
		m_lastScheduleYDay = ti.tm_yday;
		m_lastScheduleMinute = nowMinute;

		HabilitarRegistro();
		unguard;
		return;
	}

	unguard;
}

void PvPEvents::ResetRuntimeData(bool clearRegister)
{
	if(clearRegister)
	{
		m_usersRegister.clear();
		registeredPlayers = 0;
	}

	m_usersRounds.clear();
	m_usersGrillaClientes.clear();
	m_thirdPlacePlayers.clear();

	Ronda = 1;
	TorneoComenzado = false;
	UpdateFixture = true;
	html_fixture = L"";
	UltimoGanador = L"";

	m_currentMatchType = PvPMatchNone;
	m_semiFinalRound = 0;
	m_fixtureGenerated = false;
	m_matchResolved = false;
	m_finishProcessed = false;
	m_thirdPlaceDone = false;
	m_finalDone = false;
	m_finishTournamentPending = false;
	m_prizesDelivered = false;
	m_participationDelivered = false;
	m_rankPointsDelivered = false;
	m_lastFreePassCharId = 0;

	m_place1 = L"";
	m_place2 = L"";
	m_place3 = L"";
	m_place4 = L"";

	ResetCurrentFight();
}

void PvPEvents::ResetCurrentFight()
{
	peleador1 = NULL;
	peleador2 = NULL;
	peleador1W = L"";
	peleador2W = L"";
	m_currentMatchType = PvPMatchNone;
	m_matchResolved = false;
	m_finishProcessed = false;
}

void PvPEvents::KillBufferNpcs()
{
	if(m_managerServerId)
	{
		CNPC *pNpc = CNPC::GetNPCByServerId(&m_managerServerId);
		if(pNpc && pNpc->pSD->nAlive)
		{
			pNpc->KillNPC();
		}
		m_managerServerId = 0;
	}

	if(m_managerServerId2)
	{
		CNPC *pNpc2 = CNPC::GetNPCByServerId(&m_managerServerId2);
		if(pNpc2 && pNpc2->pSD->nAlive)
		{
			pNpc2->KillNPC();
		}
		m_managerServerId2 = 0;
	}
}

User* PvPEvents::GetUserByCharIdSafe(INT32 charId)
{
	if(charId <= 0)
		return NULL;
	return g_UserDB.GetUserByDBID(charId)->SafeCastUser();
}

User* PvPEvents::GetUserByNameSafe(const std::wstring& player)
{
	int idx = FindRoundIndex(player);
	if(idx >= 0)
		return GetUserByCharIdSafe(m_usersRounds[idx].second.charId);
	return NULL;
}

int PvPEvents::FindRoundIndex(const std::wstring& player)
{
	for(size_t n = 0; n < m_usersRounds.size(); n++)
	{
		if(m_usersRounds[n].first == player)
			return static_cast<int>(n);
	}
	return -1;
}

void PvPEvents::SyncFixture()
{
	m_Lock.Enter();
	m_usersGrillaClientes = m_usersRounds;
	m_Lock.Leave();
	UpdateFixture = true;
}

void PvPEvents::GenerateFixture()
{
	guard;
	m_usersRounds.clear();
	m_usersGrillaClientes.clear();
	m_thirdPlacePlayers.clear();
	m_semiFinalRound = 0;
	m_thirdPlaceDone = false;
	m_finalDone = false;
	m_finishTournamentPending = false;
	m_prizesDelivered = false;
	m_participationDelivered = false;
	m_rankPointsDelivered = false;
	m_place1 = L"";
	m_place2 = L"";
	m_place3 = L"";
	m_place4 = L"";
	Ronda = 1;
	UltimoGanador = L"";

	std::vector<std::pair<std::wstring, PVPUser> > elements = m_usersRegister;
	std::srand(static_cast<unsigned int>(time(NULL)));
	std::random_shuffle(elements.begin(), elements.end());

	int cont = 0;
	for(std::vector<std::pair<std::wstring, PVPUser> >::iterator it = elements.begin(); it != elements.end(); ++it)
	{
		cont++;
		it->second.pos = cont;
		it->second.ronda = 1;
		it->second.descalificado = FALSE;
		it->second.puesto = 0;
		it->second.semifinalLoser = FALSE;
		m_usersRounds.push_back(*it);
		RequestSavePvPEvent(it->second.charId, it->second.ronda, it->second.descalificado, it->second.pos);
	}

	SyncFixture();
	m_fixtureGenerated = true;

	TCHAR FixtureSec[16];
	_itot_s(static_cast<int>(m_usersRounds.size()), FixtureSec, 16, 10);
	wstring announce = Utils::ReplaceString(L"2902;;;EventPvP: Se ha formado el Fixture con [param] participantes.", _T("[param]"), FixtureSec);
	SendMessageDist(announce.c_str());
	unguard;
}

void PvPEvents::AnnounceRound()
{
	TCHAR RondaSec[16];
	_itot_s(static_cast<int>(Ronda), RondaSec, 16, 10);
	wstring announce = Utils::ReplaceString(L"2902;;;EventPvP: Pasamos a la ronda numero [param].", _T("[param]"), RondaSec);
	SendMessageDist(announce.c_str());
}

void PvPEvents::CollectActiveIndexesInRound(int round, std::vector<int>& outIndexes)
{
	outIndexes.clear();
	for(size_t n = 0; n < m_usersRounds.size(); n++)
	{
		if(m_usersRounds[n].second.ronda == round && !m_usersRounds[n].second.descalificado && m_usersRounds[n].second.puesto == 0)
		{
			outIndexes.push_back(static_cast<int>(n));
		}
	}
}

int PvPEvents::CountActiveInRound(int round)
{
	int count = 0;
	for(size_t n = 0; n < m_usersRounds.size(); n++)
	{
		if(m_usersRounds[n].second.ronda == round && !m_usersRounds[n].second.descalificado && m_usersRounds[n].second.puesto == 0)
			count++;
	}
	return count;
}

int PvPEvents::CountTotalActive()
{
	int count = 0;
	for(size_t n = 0; n < m_usersRounds.size(); n++)
	{
		if(!m_usersRounds[n].second.descalificado && m_usersRounds[n].second.puesto == 0)
			count++;
	}
	return count;
}

bool PvPEvents::GetSingleActiveName(std::wstring& player)
{
	player = L"";
	for(size_t n = 0; n < m_usersRounds.size(); n++)
	{
		if(!m_usersRounds[n].second.descalificado && m_usersRounds[n].second.puesto == 0)
		{
			if(player.size() > 0)
				return false;
			player = m_usersRounds[n].first;
		}
	}
	return (player.size() > 0);
}

void PvPEvents::SetPlayerDescalificado(const std::wstring& player, BOOL value)
{
	int idx = FindRoundIndex(player);
	if(idx >= 0)
	{
		m_usersRounds[idx].second.descalificado = value;
		RequestSavePvPEvent(m_usersRounds[idx].second.charId, m_usersRounds[idx].second.ronda, m_usersRounds[idx].second.descalificado, m_usersRounds[idx].second.pos);
	}
	SyncFixture();
}

void PvPEvents::SetPlayerRound(const std::wstring& player, int round)
{
	int idx = FindRoundIndex(player);
	if(idx >= 0)
	{
		m_usersRounds[idx].second.ronda = round;
		m_usersRounds[idx].second.descalificado = FALSE;
		RequestSavePvPEvent(m_usersRounds[idx].second.charId, m_usersRounds[idx].second.ronda, m_usersRounds[idx].second.descalificado, m_usersRounds[idx].second.pos);
	}
	SyncFixture();
}

void PvPEvents::SetPlayerPlace(const std::wstring& player, int place)
{
	int idx = FindRoundIndex(player);
	if(idx >= 0)
	{
		m_usersRounds[idx].second.puesto = place;
		m_usersRounds[idx].second.descalificado = TRUE;
		RequestSavePvPEvent(m_usersRounds[idx].second.charId, m_usersRounds[idx].second.ronda, m_usersRounds[idx].second.descalificado, m_usersRounds[idx].second.pos);
	}

	if(place == 1) m_place1 = player;
	else if(place == 2) m_place2 = player;
	else if(place == 3) m_place3 = player;
	else if(place == 4) m_place4 = player;

	SyncFixture();
}

void PvPEvents::AddSemiFinalLoser(const std::wstring& player)
{
	if(player.size() == 0)
		return;

	int idx = FindRoundIndex(player);
	if(idx >= 0)
	{
		m_usersRounds[idx].second.semifinalLoser = TRUE;
		m_usersRounds[idx].second.descalificado = TRUE;
		RequestSavePvPEvent(m_usersRounds[idx].second.charId, m_usersRounds[idx].second.ronda, m_usersRounds[idx].second.descalificado, m_usersRounds[idx].second.pos);
	}

	bool exists = false;
	for(size_t n = 0; n < m_thirdPlacePlayers.size(); n++)
	{
		if(m_thirdPlacePlayers[n] == player)
		{
			exists = true;
			break;
		}
	}
	if(!exists)
		m_thirdPlacePlayers.push_back(player);

	SyncFixture();
}

void PvPEvents::PrepareUserForFight(User* pUser, int team, const IVector& pos)
{
	if(pUser && pUser->ValidUser())
	{
		pUser->pED->inEventPvpLocked = true;
		pUser->pED->inEventPvp = team;
		pUser->pED->EventPvpDanio = 0;

		CParty *pParty = pUser->GetParty();
		if(pParty)
		{
			pParty->LeaveParty(pUser);
		}

		if(pUser->pSD->nIsObserver)
		{
			PlayerAction::ObserverEnd(pUser);
		}

		pUser->ResetSkillReuse();
		pUser->ResurrectedBy(pUser, 100);
		PlayerAction::OnTeleportToLocation(pUser, pos.x, pos.y, pos.z, false);
		pUser->DispelAllByGM();
	}
}

void PvPEvents::CleanupUserAfterFight(User* pUser)
{
	if(pUser && pUser->ValidUser())
	{
		pUser->pED->EventPvpDanio = 0;
		pUser->pED->inEventPvp = 0;
		pUser->pED->inEventPvpLocked = false;

		PlayerAction::OnTeleportToLocation(pUser, kickOutPos.x, kickOutPos.y, kickOutPos.z, false);
		pUser->ResurrectedBy(pUser, 100);
		pUser->SetUserInfoChanged();
		pUser->SetCharInfoChanged();

		pUser->CastCreature()->abnormalStatusLock.Lock(__FILEW__, __LINE__);
		for(AbnormalDataVector::iterator Iter = pUser->CastCreature()->vAbnormalStatus.begin(); Iter != pUser->CastCreature()->vAbnormalStatus.end(); Iter++)
		{
			if(Iter->pSI)
			{
				if(Iter->pSI->nAbnormalType == 181)
				{
					pUser->CastCreature()->pSD->DeleteAbnormalStatus(Iter->pSI->nAbnormalType);
					pUser->CastCreature()->vAbnormalStatus.erase(Iter);
					pUser->CastCreature()->lpSharedDataLock->Lock(__FILEW__, __LINE__);
					pUser->CastCreature()->ValidateAllOnSIM();
					pUser->CastCreature()->lpSharedDataLock->Unlock();
					pUser->CastCreature()->broadcastInfoPacket = true;
					pUser->CastCreature()->CheckAbnormalVisualEffect();
					pUser->RequestUpdateSpelledInfo();
					pUser->SendAbnormalStatusInfo();
					pUser->SetUserInfoChanged();
					pUser->SetCharInfoChanged();
					break;
				}
			}
		}
		pUser->CastCreature()->abnormalStatusLock.Unlock();
	}
}

void PvPEvents::CleanupCurrentFight()
{
	KillBufferNpcs();
	CleanupUserAfterFight(peleador1);
	CleanupUserAfterFight(peleador2);
	ResetCurrentFight();
}

bool PvPEvents::StartFightByIndexes(int idx1, int idx2, int matchType)
{
	if(idx1 < 0 || idx2 < 0 || idx1 >= static_cast<int>(m_usersRounds.size()) || idx2 >= static_cast<int>(m_usersRounds.size()))
		return false;
	return StartFightByNames(m_usersRounds[idx1].first, m_usersRounds[idx2].first, matchType);
}

bool PvPEvents::StartFightByNames(const std::wstring& player1, const std::wstring& player2, int matchType)
{
	ResetCurrentFight();

	peleador1W = player1;
	peleador2W = player2;
	peleador1 = GetUserByNameSafe(player1);
	peleador2 = GetUserByNameSafe(player2);
	m_currentMatchType = matchType;
	m_matchResolved = false;
	m_finishProcessed = false;

	bool valid1 = (peleador1 && peleador1->ValidUser() && peleador1->pSD->activateOfflineShopTime == 0);
	bool valid2 = (peleador2 && peleador2->ValidUser() && peleador2->pSD->activateOfflineShopTime == 0);

	if(valid1 && peleador1->pSD->nIsObserver)
		PlayerAction::ObserverEnd(peleador1);
	if(valid2 && peleador2->pSD->nIsObserver)
		PlayerAction::ObserverEnd(peleador2);

	if(!valid1 && !valid2)
	{
		EnviarAnnouncePeleaCancelada(NingunoDeLosPeronajesOnlineMsg);
		ResolveBothLose();
		m_stateTime = time(NULL);
		return false;
	}
	else if(!valid1 && valid2)
	{
		EnviarAnnouncePeleaCancelada(PeronajesCharNo1OnlineMsg);
		ResolveCurrentFight(peleador2W, peleador1W, false);
		m_stateTime = time(NULL);
		return false;
	}
	else if(valid1 && !valid2)
	{
		EnviarAnnouncePeleaCancelada(PeronajesCharNo2OnlineMsg);
		ResolveCurrentFight(peleador1W, peleador2W, false);
		m_stateTime = time(NULL);
		return false;
	}

	bool hwid1 = DetectarHwid(peleador1, peleador1W);
	bool hwid2 = DetectarHwid(peleador2, peleador2W);

	if(!hwid1 && !hwid2)
	{
		wstring m_Message = PDescalificadoPor2HwidMsg.size() > 0 ? PDescalificadoPor2HwidMsg : PDescalificadoPor1HwidMsg;
		size_t pos = m_Message.find(L"$char1");
		while(pos != wstring::npos)
		{
			m_Message = m_Message.replace(pos, 6, peleador1W);
			pos = m_Message.find(L"$char1");
		}
		pos = m_Message.find(L"$char2");
		while(pos != wstring::npos)
		{
			m_Message = m_Message.replace(pos, 6, peleador2W);
			pos = m_Message.find(L"$char2");
		}
		SendMessageDist(m_Message.c_str());
		ResolveBothLose();
		m_stateTime = time(NULL);
		return false;
	}
	else if(!hwid1)
	{
		wstring m_Message = PDescalificadoPor1HwidMsg;
		size_t pos = m_Message.find(L"$char1");
		while(pos != wstring::npos)
		{
			m_Message = m_Message.replace(pos, 6, peleador1W);
			pos = m_Message.find(L"$char1");
		}
		SendMessageDist(m_Message.c_str());
		ResolveCurrentFight(peleador2W, peleador1W, false);
		m_stateTime = time(NULL);
		return false;
	}
	else if(!hwid2)
	{
		wstring m_Message = PDescalificadoPor1HwidMsg;
		size_t pos = m_Message.find(L"$char1");
		while(pos != wstring::npos)
		{
			m_Message = m_Message.replace(pos, 6, peleador2W);
			pos = m_Message.find(L"$char1");
		}
		SendMessageDist(m_Message.c_str());
		ResolveCurrentFight(peleador1W, peleador2W, false);
		m_stateTime = time(NULL);
		return false;
	}

	EnviarAPelear(peleador1, peleador2);
	return true;
}

void PvPEvents::PassFreeRandom(std::vector<int>& activeIndexes)
{
	if(activeIndexes.size() == 0)
		return;

	int selectedPos = 0;
	if(activeIndexes.size() > 1)
	{
		selectedPos = std::rand() % static_cast<int>(activeIndexes.size());
		for(size_t n = 0; n < activeIndexes.size(); n++)
		{
			int testPos = (selectedPos + static_cast<int>(n)) % static_cast<int>(activeIndexes.size());
			int testIdx = activeIndexes[testPos];
			if(m_usersRounds[testIdx].second.charId != m_lastFreePassCharId)
			{
				selectedPos = testPos;
				break;
			}
		}
	}

	int idx = activeIndexes[selectedPos];
	peleador1W = m_usersRounds[idx].first;
	peleador2W = L"";
	m_lastFreePassCharId = m_usersRounds[idx].second.charId;

	EnviarAnnouncePeleaCancelada(PaseLibreMsg);
	UserPasarDeRonda(peleador1W);
	m_stateTime = time(NULL);
}

void PvPEvents::HandleNextFight()
{
	guard;

	TorneoComenzado = true;
	ResetCurrentFight();

	for(int loop = 0; loop < 16; loop++)
	{
		if(m_semiFinalRound > 0 && Ronda == m_semiFinalRound && CountActiveInRound(Ronda) == 0)
		{
			if(!m_thirdPlaceDone)
			{
				if(m_thirdPlacePlayers.size() >= 2)
				{
					StartFightByNames(m_thirdPlacePlayers[0], m_thirdPlacePlayers[1], PvPMatchThirdPlace);
					unguard;
					return;
				}
				m_thirdPlaceDone = true;
			}

			if(!m_finalDone)
			{
				Ronda = m_semiFinalRound + 1;
				AnnounceRound();
				continue;
			}
		}

		std::vector<int> activeIndexes;
		CollectActiveIndexesInRound(Ronda, activeIndexes);
		int totalActive = CountTotalActive();

		if(activeIndexes.size() == 0)
		{
			if(totalActive <= 0)
			{
				FinishTournament();
				unguard;
				return;
			}

			std::wstring onlyActive;
			if(totalActive == 1 && GetSingleActiveName(onlyActive))
			{
				SetPlayerPlace(onlyActive, 1);
				UltimoGanador = onlyActive;
				FinishTournament();
				unguard;
				return;
			}

			if(CountActiveInRound(Ronda + 1) > 0)
			{
				Ronda++;
				AnnounceRound();
				continue;
			}

			FinishTournament();
			unguard;
			return;
		}

		if(m_semiFinalRound == 0 && totalActive == 4 && activeIndexes.size() == 4)
		{
			m_semiFinalRound = Ronda;
			m_thirdPlacePlayers.clear();
			m_thirdPlaceDone = false;
			m_finalDone = false;
		}

		if(activeIndexes.size() == 1)
		{
			if(totalActive == 1)
			{
				std::wstring winner = m_usersRounds[activeIndexes[0]].first;
				SetPlayerPlace(winner, 1);
				UltimoGanador = winner;
				FinishTournament();
				unguard;
				return;
			}

			PassFreeRandom(activeIndexes);
			unguard;
			return;
		}

		if((activeIndexes.size() % 2) != 0)
		{
			PassFreeRandom(activeIndexes);
			unguard;
			return;
		}

		int matchType = PvPMatchNormal;
		if(m_semiFinalRound > 0 && Ronda == m_semiFinalRound)
			matchType = PvPMatchSemiFinal;
		else if(totalActive == 2 || (m_semiFinalRound > 0 && Ronda == (m_semiFinalRound + 1)))
			matchType = PvPMatchFinal;

		StartFightByIndexes(activeIndexes[0], activeIndexes[1], matchType);
		unguard;
		return;
	}

	g_Log.Add(CLog::Error, "[%s] Loop de fixture detenido para evitar bloqueo. Ronda[%d] Active[%d]", __FUNCTION__, Ronda, CountTotalActive());
	m_stateTime = time(NULL);
	unguard;
}

void PvPEvents::ReplaceWinnerMessageAndSend(const std::wstring& player)
{
	wstring m_Message = HaGanadoLaPeleaMsg;
	size_t pos = m_Message.find(L"$charName");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 9, player);
		pos = m_Message.find(L"$charName");
	}
	SendMessageDist(m_Message.c_str());
}

void PvPEvents::ResolveCurrentFight(const std::wstring& winner, const std::wstring& loser, bool announceWinner)
{
	if(m_matchResolved)
		return;

	m_matchResolved = true;

	if(announceWinner && winner.size() > 0)
		ReplaceWinnerMessageAndSend(winner);

	if(m_currentMatchType == PvPMatchSemiFinal)
	{
		if(loser.size() > 0)
			AddSemiFinalLoser(loser);
		if(winner.size() > 0)
			UserPasarDeRonda(winner);
	}
	else if(m_currentMatchType == PvPMatchThirdPlace)
	{
		if(winner.size() > 0)
			SetPlayerPlace(winner, 3);
		if(loser.size() > 0)
			SetPlayerPlace(loser, 4);
		m_thirdPlaceDone = true;
	}
	else if(m_currentMatchType == PvPMatchFinal)
	{
		if(winner.size() > 0)
		{
			SetPlayerPlace(winner, 1);
			UltimoGanador = winner;
		}
		if(loser.size() > 0)
			SetPlayerPlace(loser, 2);
		m_finalDone = true;
		m_finishTournamentPending = true;
	}
	else
	{
		if(loser.size() > 0)
			UserDescalificar(loser);
		if(winner.size() > 0)
			UserPasarDeRonda(winner);
	}
}

void PvPEvents::ResolveBothLose()
{
	if(m_currentMatchType == PvPMatchThirdPlace)
	{
		if(peleador1W.size() > 0)
			SetPlayerPlace(peleador1W, 4);
		if(peleador2W.size() > 0)
			SetPlayerPlace(peleador2W, 4);
		m_matchResolved = true;
		m_thirdPlaceDone = true;
		return;
	}

	if(m_currentMatchType == PvPMatchFinal)
	{
		if((std::rand() % 2) == 0)
		{
			SetPlayerPlace(peleador1W, 1);
			SetPlayerPlace(peleador2W, 2);
			UltimoGanador = peleador1W;
		}
		else
		{
			SetPlayerPlace(peleador2W, 1);
			SetPlayerPlace(peleador1W, 2);
			UltimoGanador = peleador2W;
		}
		m_matchResolved = true;
		m_finalDone = true;
		m_finishTournamentPending = true;
		return;
	}

	if(peleador1W.size() > 0)
		UserDescalificar(peleador1W);
	if(peleador2W.size() > 0)
		UserDescalificar(peleador2W);
	m_matchResolved = true;
}

void PvPEvents::ResolveByDamage()
{
	if(m_matchResolved)
		return;

	bool valid1 = (peleador1 && peleador1->ValidUser() && peleador1->pED->inEventPvp > 0);
	bool valid2 = (peleador2 && peleador2->ValidUser() && peleador2->pED->inEventPvp > 0);

	if(!valid1 && !valid2)
	{
		ResolveBothLose();
		return;
	}
	if(valid1 && !valid2)
	{
		ResolveCurrentFight(peleador1W, peleador2W, true);
		return;
	}
	if(!valid1 && valid2)
	{
		ResolveCurrentFight(peleador2W, peleador1W, true);
		return;
	}

	int player1_damage = static_cast<int>(peleador1->pED->EventPvpDanio);
	int player2_damage = static_cast<int>(peleador2->pED->EventPvpDanio);
	int player1_hp = static_cast<int>(peleador1->pSD->fHP);
	int player2_hp = static_cast<int>(peleador2->pSD->fHP);

	std::wstring winner;
	std::wstring loser;
	int winnerDamage = 0;
	int loserDamage = 0;

	if(player1_damage > player2_damage)
	{
		winner = peleador1W;
		loser = peleador2W;
		winnerDamage = player1_damage;
		loserDamage = player2_damage;
	}
	else if(player2_damage > player1_damage)
	{
		winner = peleador2W;
		loser = peleador1W;
		winnerDamage = player2_damage;
		loserDamage = player1_damage;
	}
	else if(player1_hp > player2_hp)
	{
		winner = peleador1W;
		loser = peleador2W;
		winnerDamage = player1_damage;
		loserDamage = player2_damage;
	}
	else if(player2_hp > player1_hp)
	{
		winner = peleador2W;
		loser = peleador1W;
		winnerDamage = player2_damage;
		loserDamage = player1_damage;
	}
	else if((std::rand() % 2) == 0)
	{
		winner = peleador1W;
		loser = peleador2W;
		winnerDamage = player1_damage;
		loserDamage = player2_damage;
	}
	else
	{
		winner = peleador2W;
		loser = peleador1W;
		winnerDamage = player2_damage;
		loserDamage = player1_damage;
	}

	ResolveCurrentFight(winner, loser, true);

	std::wstringstream ss1;
	std::wstringstream ss2;
	ss1 << winnerDamage;
	ss2 << loserDamage;

	wstring m_Message = HaGanadoLaPeleaPorDanioMsg;
	size_t pos = m_Message.find(L"$val1");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 5, ss1.str());
		pos = m_Message.find(L"$val1");
	}
	pos = m_Message.find(L"$val2");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 5, ss2.str());
		pos = m_Message.find(L"$val2");
	}
	SendMessageDist(m_Message.c_str());
}

void PvPEvents::GivePrizeToPlayer(const std::wstring& player, int place)
{
	if(player.size() == 0)
		return;

	int itemId = 0;
	int itemCount = 0;

	if(place == 1)
	{
		itemId = premio1ItemId;
		itemCount = premio1ItemCount;
	}
	else if(place == 2)
	{
		itemId = premio2ItemId;
		itemCount = premio2ItemCount;
	}
	else if(place == 3)
	{
		itemId = premio3ItemId;
		itemCount = premio3ItemCount;
	}
	else if(place == 4)
	{
		itemId = premio4ItemId;
		itemCount = premio4ItemCount;
	}

	if(itemId <= 0 || itemCount <= 0)
		return;

	User* pUser = GetUserByNameSafe(player);
	if(pUser && pUser->ValidUser())
	{
		pUser->AddItemToInventory(itemId, itemCount);
		g_Logger.Add(L"User[%s] Torneo puesto[%d] premio ItemId[%d] Count[%d]", pUser->pSD->wszName, place, itemId, itemCount);
	}
	else
	{
		g_Logger.Add(L"User[%s] Torneo puesto[%d] NO cobro premio offline ItemId[%d] Count[%d]", player.c_str(), place, itemId, itemCount);
	}
}

void PvPEvents::GiveTournamentRankPoints()
{
	guard;

	if(m_rankPointsDelivered)
	{
		unguard;
		return;
	}
	m_rankPointsDelivered = true;

	if(!m_tournamentRankEnabled)
	{
		unguard;
		return;
	}

	bool changed = false;

	// Participacion: se suma a todos los que estuvieron en la grilla.
	if(m_tournamentRankPointsParticipation > 0)
	{
		for(size_t n = 0; n < m_usersRounds.size(); n++)
		{
			if(AddTournamentRankPointsByNameNoSave(m_usersRounds[n].first, m_tournamentRankPointsParticipation, L"participacion"))
				changed = true;
		}
	}

	// Puestos finales: se suman solo cuando el torneo ya definio posiciones.
	if(AddTournamentRankPointsByNameNoSave(m_place1, m_tournamentRankPointsFirst, L"primer puesto")) changed = true;
	if(AddTournamentRankPointsByNameNoSave(m_place2, m_tournamentRankPointsSecond, L"segundo puesto")) changed = true;
	if(AddTournamentRankPointsByNameNoSave(m_place3, m_tournamentRankPointsThird, L"tercer puesto")) changed = true;
	if(AddTournamentRankPointsByNameNoSave(m_place4, m_tournamentRankPointsFourth, L"cuarto puesto")) changed = true;

	if(changed)
		SaveTournamentPoints();

	unguard;
}

void PvPEvents::GiveConfiguredPrizes()
{
	if(m_prizesDelivered)
		return;
	m_prizesDelivered = true;

	GivePrizeToPlayer(m_place1, 1);
	GivePrizeToPlayer(m_place2, 2);
	GivePrizeToPlayer(m_place3, 3);
	GivePrizeToPlayer(m_place4, 4);
}

void PvPEvents::GiveParticipationPrize()
{
	if(m_participationDelivered)
		return;
	m_participationDelivered = true;

	if(premioParticipacionItemId <= 0 || premioParticipacionItemCount <= 0)
		return;

	for(size_t n = 0; n < m_usersRounds.size(); n++)
	{
		User* pUser = GetUserByCharIdSafe(m_usersRounds[n].second.charId);
		if(pUser && pUser->ValidUser())
		{
			pUser->AddItemToInventory(premioParticipacionItemId, premioParticipacionItemCount);
			g_Logger.Add(L"User[%s] Torneo premio participacion ItemId[%d] Count[%d]", pUser->pSD->wszName, premioParticipacionItemId, premioParticipacionItemCount);
		}
		else
		{
			g_Logger.Add(L"User[%s] Torneo NO cobro participacion offline ItemId[%d] Count[%d]", m_usersRounds[n].first.c_str(), premioParticipacionItemId, premioParticipacionItemCount);
		}
	}
}

void PvPEvents::FinishTournament()
{
	guard;

	if(m_place1.size() == 0)
	{
		std::wstring onlyActive;
		if(GetSingleActiveName(onlyActive))
		{
			SetPlayerPlace(onlyActive, 1);
			UltimoGanador = onlyActive;
		}
	}

	GiveConfiguredPrizes();
	GiveParticipationPrize();
	GiveTournamentRankPoints();

	if(m_place1.size() > 0)
	{
		wstring m_Message = HaSalidoCampeonMsg;
		size_t pos = m_Message.find(L"$charName");
		while(pos != wstring::npos)
		{
			m_Message = m_Message.replace(pos, 9, m_place1);
			pos = m_Message.find(L"$charName");
		}
		if(MostrarAnnounces)
		{
			Utils::BroadcastToAllUser_Announce(m_Message.c_str());
		}
	}

	if(EndMessage.size() > 0)
	{
		if(MostrarAnnounces)
		{
			Utils::BroadcastToAllUser_Announce(EndMessage.c_str());
		}
	}

	if(registroAutomatico)
	{
		HabilitarRegistroAutomatico();
	}
	else
	{
		TerminarTorneo();
	}

	unguard;
}


void PvPEvents::Init()
{
	guard;

	TorneoStartWhenFull = false;
	enableRegister = false;
	HwidDetect = false;
	maxPlayers = 64;
	minPlayers = 2;
	MinLevel = 75;
	registeredPlayers = 0;
	TorneoCategoria = CategoryAll;
	Ronda = 1;
	sumarpuntos_torneo = false;
	registroAutomatico = false;

	inscripcionItemId = 0;
	inscripcionItemCount = 0;

	premioItemId = 0;
	premioItemCount = 0;
	premio1ItemId = 0;
	premio1ItemCount = 0;
	premio2ItemId = 0;
	premio2ItemCount = 0;
	premio3ItemId = 0;
	premio3ItemCount = 0;
	premio4ItemId = 0;
	premio4ItemCount = 0;
	premioParticipacionItemId = 0;
	premioParticipacionItemCount = 0;

	m_tournamentPointsFile = L"torneo_puntos.txt";
	m_tournamentRankingHtml = L"torneo_ranking.htm";
	m_tournamentRankingPlaceholder = L"<?torneo_rows?>";
	m_tournamentRankingTopCount = 20;
	m_tournamentRankEnabled = TRUE;
	m_tournamentRankPointsPerWin = 0;
	m_tournamentRankPointsFirst = 10;
	m_tournamentRankPointsSecond = 7;
	m_tournamentRankPointsThird = 5;
	m_tournamentRankPointsFourth = 3;
	m_tournamentRankPointsParticipation = 1;

	m_scheduleEnabled = FALSE;
	for(INT32 n = 0; n < 7; n++)
		m_scheduleDayFlag[n] = FALSE;
	m_scheduleTimes.clear();
	m_lastScheduleYear = -1;
	m_lastScheduleYDay = -1;
	m_lastScheduleMinute = -1;

	m_SuperBuffTimestamp = 0;
	m_SuperBuffId = 0;
	m_SuperBuffLevel = 0;

	m_state = StateNone;
	m_stateTime = time(NULL);
	m_lpEvent = false;
	TorneoComenzado = false;

	RegisterTime = 300;
	prepareTime = 60;
	countDownTime = 30;
	fightTime = 300;
	SleepEntreCadaPelea = 10;
	SleepEntreCadaPeleaTemp = 0;

	BufferNpcClassId = 0;
	m_managerServerId = 0;
	m_managerServerId2 = 0;
	n_EventID = 0;
	UpdateFixture = true;

	ResetRuntimeData(true);

	RequestLoadPvPEvent();
	LoadINI();

	unguard;
}

void PvPEvents::LoadINI()
{
	g_Log.Add(CLog::Blue, "[Load PvPEvents]");

	TCHAR sTemp[0x8000];

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("FightStartRemindMessage"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		fightStartRemindMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("FightStartRemindMessage2"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		fightStartRemindMsg2 = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("RegistrationStartMessage1"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		RegistrationStartMessage1 = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("RegistrationStartMessage2"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		RegistrationStartMessage2 = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("RegistrationRemindMessage"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		RegistrationRemindMessage = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("RegistrationEndMessage"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		RegistrationEndMessage = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("EndMessage"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		EndMessage = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("RegistratrionNontEnoughParticipants"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		RegistratrionNontEnoughParticipants = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PreparationStartMessage"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PreparationStartMessage = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PaseLibreMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PaseLibreMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PreparationRemindMessage"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PreparationRemindMessage = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("NingunoDeLosPeronajesOnlineMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		NingunoDeLosPeronajesOnlineMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PeronajesCharNo1OnlineMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PeronajesCharNo1OnlineMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PeronajesCharNo2OnlineMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PeronajesCharNo2OnlineMsg = sTemp;
	}

	TorneoStartWhenFull = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoStartWhenFull"), 1, g_CustomConfigFile);

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PDescalificadoPor1HwidMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PDescalificadoPor1HwidMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("PDescalificadoPor2HwidMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		PDescalificadoPor2HwidMsg = sTemp;
	}

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("HaGanadoLaPeleaPorDanioMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		HaGanadoLaPeleaPorDanioMsg = sTemp;
	}




	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("ProximaPeleaMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		ProximaPeleaMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("HaGanadoLaPeleaMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		HaGanadoLaPeleaMsg = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("HaSalidoCampeonMsg"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		HaSalidoCampeonMsg = sTemp;
	}


	

	m_SuperBuffTimestamp = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("SuperSkill_Time"), 30, g_CustomConfigFile);
	m_SuperBuffId = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("SuperSkill_Id"), 30, g_CustomConfigFile);
	m_SuperBuffLevel = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("SuperSkill_Level"), 30, g_CustomConfigFile);

	maxPlayers = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("MaxUsers"), 32, g_CustomConfigFile);
	minPlayers = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("MinUsers"), 2, g_CustomConfigFile);

	MinLevel = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("MinLevel"), 75, g_CustomConfigFile);

	RegisterTime = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("RegisterTime"), 300, g_CustomConfigFile);
	countDownTime = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("CountDownTime"), 30, g_CustomConfigFile);
	fightTime = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("FightTime"), 300, g_CustomConfigFile);

	prepareTime = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("prepareTime"), 60, g_CustomConfigFile);

	SleepEntreCadaPelea = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("SleepEntreCadaPelea"), 10, g_CustomConfigFile);
	

	BufferNpcClassId = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("BufferClassId"), 0, g_CustomConfigFile);


	HwidDetect = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("ControlHWID"), 0, g_CustomConfigFile);

	TorneoCategoria = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoCategoria"), 0, g_CustomConfigFile);

	sumarpuntos_torneo = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("SumarPuntosTorneo"), 0, g_CustomConfigFile);


	MostrarAnnounces = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("MostrarAnnounces"), 0, g_CustomConfigFile);



	m_tournamentRankEnabled = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingEnabled"), TRUE, g_CustomConfigFile);
	// Compatibilidad: esta key queda leida, pero el ranking de archivo ya NO suma por victoria.
	m_tournamentRankPointsPerWin = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingPointsPerWin"), 0, g_CustomConfigFile);
	m_tournamentRankPointsFirst = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingPointsFirst"), 10, g_CustomConfigFile);
	m_tournamentRankPointsSecond = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingPointsSecond"), 7, g_CustomConfigFile);
	m_tournamentRankPointsThird = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingPointsThird"), 5, g_CustomConfigFile);
	m_tournamentRankPointsFourth = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingPointsFourth"), 3, g_CustomConfigFile);
	m_tournamentRankPointsParticipation = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingPointsParticipation"), 1, g_CustomConfigFile);
	if(m_tournamentRankPointsFirst < 0) m_tournamentRankPointsFirst = 0;
	if(m_tournamentRankPointsSecond < 0) m_tournamentRankPointsSecond = 0;
	if(m_tournamentRankPointsThird < 0) m_tournamentRankPointsThird = 0;
	if(m_tournamentRankPointsFourth < 0) m_tournamentRankPointsFourth = 0;
	if(m_tournamentRankPointsParticipation < 0) m_tournamentRankPointsParticipation = 0;

	m_tournamentRankingTopCount = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("TorneoRankingTopCount"), 20, g_CustomConfigFile);
	if(m_tournamentRankingTopCount <= 0)
		m_tournamentRankingTopCount = 20;

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("TorneoRankingFile"), 0, sTemp, 8192, g_CustomConfigFile))
		m_tournamentPointsFile = sTemp;
	else
		m_tournamentPointsFile = L"torneo_puntos.txt";

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("TorneoRankingHtml"), 0, sTemp, 8192, g_CustomConfigFile))
		m_tournamentRankingHtml = sTemp;
	else
		m_tournamentRankingHtml = L"torneo_ranking.htm";

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("TorneoRankingPlaceholder"), 0, sTemp, 8192, g_CustomConfigFile))
		m_tournamentRankingPlaceholder = sTemp;
	else
		m_tournamentRankingPlaceholder = L"<?torneo_rows?>";

	LoadTournamentPoints();
	LoadScheduleConfig();

	
	inscripcionItemId = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("inscripcionItemId"), 0, g_CustomConfigFile);
	inscripcionItemCount = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("inscripcionItemCount"), 0, g_CustomConfigFile);
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("inscripcionItemName"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		inscripcionItemName = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("inscripcionItemIcon"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		inscripcionItemIcon = sTemp;
	}


	premioItemId = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("premioItemId"), 0, g_CustomConfigFile);
	premioItemCount = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("premioItemCount"), 0, g_CustomConfigFile);
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("premioItemName"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		premioItemName = sTemp;
	}
	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("premioItemIcon"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		premioItemIcon = sTemp;
	}

	// Premios nuevos. Si no existen, el primer puesto usa premioItemId/premioItemCount para mantener compatibilidad.
	premio1ItemId = PvPEvents_ReadINI2(_T("premio1ItemId"), _T("Premio1ItemId"), premioItemId);
	premio1ItemCount = PvPEvents_ReadINI2(_T("premio1ItemCount"), _T("Premio1ItemCount"), premioItemCount);
	premio2ItemId = PvPEvents_ReadINI2(_T("premio2ItemId"), _T("Premio2ItemId"), 0);
	premio2ItemCount = PvPEvents_ReadINI2(_T("premio2ItemCount"), _T("Premio2ItemCount"), 0);
	premio3ItemId = PvPEvents_ReadINI2(_T("premio3ItemId"), _T("Premio3ItemId"), 0);
	premio3ItemCount = PvPEvents_ReadINI2(_T("premio3ItemCount"), _T("Premio3ItemCount"), 0);
	premio4ItemId = PvPEvents_ReadINI2(_T("premio4ItemId"), _T("Premio4ItemId"), 0);
	premio4ItemCount = PvPEvents_ReadINI2(_T("premio4ItemCount"), _T("Premio4ItemCount"), 0);
	premioParticipacionItemId = PvPEvents_ReadINI2(_T("premioParticipacionItemId"), _T("PremioParticipacionItemId"), 0);
	premioParticipacionItemCount = PvPEvents_ReadINI2(_T("premioParticipacionItemCount"), _T("PremioParticipacionItemCount"), 0);

	premioItemId = premio1ItemId;
	premioItemCount = premio1ItemCount;


	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("KickOutPos"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		tstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);
		tstringstream sstr;
		sstr << pos;
		sstr >> kickOutPos.x >> kickOutPos.y >> kickOutPos.z;
	}

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("BufferPos_1"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		tstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);
		tstringstream sstr;
		sstr << pos;
		sstr >> buffer1_Pos.x >> buffer1_Pos.y >> buffer1_Pos.z;
	}

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("BufferPos_2"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		tstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);
		tstringstream sstr;
		sstr << pos;
		sstr >> buffer2_Pos.x >> buffer2_Pos.y >> buffer2_Pos.z;
	}


	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("Player1_Pos"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		tstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);
		tstringstream sstr;
		sstr << pos;
		sstr >> Player1_Pos.x >> Player1_Pos.y >> Player1_Pos.z;
	}

	memset(sTemp, 0, sizeof(sTemp));
	if(GetPrivateProfileString(_T("TORNEO_PVP"), _T("Player2_Pos"), 0, sTemp, 8192, g_CustomConfigFile))
	{
		tstring pos = sTemp;
		pos = Utils::ReplaceString(pos, _T("/"), _T(" "), true);
		tstringstream sstr;
		sstr << pos;
		sstr >> Player2_Pos.x >> Player2_Pos.y >> Player2_Pos.z;
	}



	registroAutomatico = GetPrivateProfileInt(_T("TORNEO_PVP"), _T("registroAutomatico"), FALSE, g_CustomConfigFile);
	if(m_scheduleEnabled)
	{
		// El calendario abre el registro en los horarios configurados.
		TerminarTorneo();
	}
	else if(registroAutomatico)
	{
		HabilitarRegistroAutomatico();
	}
	else
	{
		TerminarTorneo();
	}
}


void PvPEvents::HabilitarRegistro()
{
	guard;
	CSAutoLock combatEventStartLock(g_CombatEventStartLock);
	if(g_ClanTournament.IsActive())
	{
		g_Log.Add(CLog::Blue, "[PvPEvents] Registration skipped because ClanTournament is active.");
		unguard;
		return;
	}

	m_stateTime = time(NULL);
	enableRegister = true;
	m_lpEvent = true;
	m_state = StateRegistration;

	RequestLoadPvPEvent();
	ResetRuntimeData(true);

	if(MostrarAnnounces)
	{
		Utils::BroadcastToAllUser_Announce(RegistrationStartMessage1.c_str());
		Utils::BroadcastToAllUser_Announce(RegistrationStartMessage2.c_str());
	}

	unguard;
}

void PvPEvents::HabilitarRegistroAutomatico()
{
	guard;
	CSAutoLock combatEventStartLock(g_CombatEventStartLock);
	if(g_ClanTournament.IsActive())
	{
		unguard;
		return;
	}

	m_stateTime = time(NULL);
	enableRegister = false;
	m_lpEvent = true;
	m_state = StateRegistrationAutomatico;
	RequestLoadPvPEvent();

	ResetRuntimeData(true);

	unguard;
}


void PvPEvents::CerrarRegistro()
{
	guard;
	enableRegister = false;
	m_fixtureGenerated = false;
	m_stateTime = time(NULL);
	m_state = StateGenerarFixture;
	unguard;
}

void PvPEvents::TerminarTorneo()
{
	guard;
	enableRegister = false;
	m_lpEvent = false;
	KillBufferNpcs();
	CleanupUserAfterFight(peleador1);
	CleanupUserAfterFight(peleador2);
	ResetRuntimeData(true);
	m_state = StateNone;
	m_stateTime = time(NULL);
	unguard;
}


void PvPEvents::SetMaxPlayers(int maxUsers)
{
	maxPlayers = maxUsers;
}

void PvPEvents::SetMinPlayers(int minUsers)
{
	minPlayers = minUsers;
}

void PvPEvents::TimerExpired()
{
	guard;

	time_t currentTime = time(NULL);
	CheckScheduleStart(currentTime);

	Lock();
	if(m_lpEvent)
	{

		switch(m_state)
		{
		case StateRegistration:
			{
				time_t diff = (m_stateTime + RegisterTime) - currentTime;
				if(diff > 0)
				{
					if(RegistrationRemindMessage.size() > 0 && (diff == 60 || diff == 30 || diff == 10))
					{
						TCHAR remainSec[16];
						_itot_s(static_cast<int>(diff), remainSec, 16, 10);
						if(MostrarAnnounces)
						{
							wstring announce = Utils::ReplaceString(RegistrationRemindMessage, _T("[param]"), remainSec);
							Utils::BroadcastToAllUser_Announce(announce.c_str());
						}
					}
				}
				else
				{
					enableRegister = false;

					if(RegistrationEndMessage.size() > 0)
					{	
						if(MostrarAnnounces)
						{
							Utils::BroadcastToAllUser_Announce(RegistrationEndMessage.c_str());
						}
					}

					if(minPlayers > 0 && minPlayers > static_cast<int>(m_usersRegister.size()))
					{
						if(RegistratrionNontEnoughParticipants.size() > 0)
						{
							if(MostrarAnnounces)
							{
								Utils::BroadcastToAllUser_Announce(RegistratrionNontEnoughParticipants.c_str());
							}
						}
						m_state = StateDelete;
						m_stateTime = time(NULL);
						break;
					}

					m_fixtureGenerated = false;
					m_stateTime = time(NULL);
					m_state = StateGenerarFixture;
				}
				break;
			}
		case StateRegistrationAutomatico:
			{
				time_t diff = (m_stateTime + 30) - currentTime;
				if(diff > 0)
				{
					if(diff == 1)
					{
						int contador = 0;

						m_Lock.Enter();
						for(std::vector<std::pair<std::wstring, PVPUser> >::iterator it = m_usersRegister.begin(); it != m_usersRegister.end(); )
						{
							bool borrar = false;
							User* pUser = GetUserByCharIdSafe(it->second.charId);
							if(pUser && pUser->ValidUser())
							{
								if(contador < maxPlayers && pUser->pSD->activateOfflineShopTime == 0 && pUser->inventory.HaveItemByClassID(inscripcionItemId, inscripcionItemCount))
									contador++;
								else
									borrar = true;
							}
							else
							{
								borrar = true;
							}

							if(borrar)
							{
								it = m_usersRegister.erase(it);
								if(registeredPlayers > 0)
									registeredPlayers--;
							}
							else
							{
								++it;
							}
						}
						m_Lock.Leave();

						if(contador >= maxPlayers && maxPlayers > 0)
						{
							enableRegister = false;

							if(RegistrationEndMessage.size() > 0)
							{
								if(MostrarAnnounces)
								{
									Utils::BroadcastToAllUser_Announce(RegistrationEndMessage.c_str());
								}
							}

							m_Lock.Enter();
							for(std::vector<std::pair<std::wstring, PVPUser> >::iterator it = m_usersRegister.begin(); it != m_usersRegister.end(); ++it)
							{
								User* pUser = GetUserByCharIdSafe(it->second.charId);
								if(pUser && pUser->ValidUser())
								{
									if(pUser->DeleteItemInInventory(inscripcionItemId, inscripcionItemCount))
										g_Logger.Add(L"User[%s] Pago Inscripcion Torneo ItemId[%d] Count[%d]", pUser->pSD->wszName, inscripcionItemId, inscripcionItemCount);
									else
										g_Logger.Add(L"User[%s] !!!NO!!! Pago Inscripcion Torneo ItemId[%d] Count[%d]", pUser->pSD->wszName, inscripcionItemId, inscripcionItemCount);

									PlayerAction::OnTeleportToLocation(pUser, kickOutPos.x, kickOutPos.y, kickOutPos.z, false);
								}
							}
							m_Lock.Leave();

							m_fixtureGenerated = false;
							m_stateTime = time(NULL);
							m_state = StateGenerarFixture;
						}
					}
				}
				else
				{
					m_stateTime = time(NULL);
					m_state = StateRegistrationAutomatico;
				}
				break;
			}
		case StateGenerarFixture:
			{
				if(!m_fixtureGenerated)
				{
					GenerateFixture();
				}

				time_t diff = (m_stateTime + prepareTime) - currentTime;
				if(diff > 0)
				{
					if(PreparationRemindMessage.size() > 0 && (diff == 30 || diff == 10 || diff == 5))
					{
						TCHAR remainSec[16];
						_itot_s(static_cast<int>(diff), remainSec, 16, 10);
						wstring announce = Utils::ReplaceString(PreparationRemindMessage, _T("[param]"), remainSec);
						SendMessageDist(announce.c_str());
					}
				}
				else
				{
					m_stateTime = time(NULL);
					m_state = StatePrepararInicioTorneo;
				}
				break;
			}
		case StatePrepararInicioTorneo:
			{
				time_t diff = (m_stateTime + SleepEntreCadaPelea) - currentTime;
				if(diff <= 0)
				{
					HandleNextFight();
				}
				break;
			}
		case StatePrepare:
			{
				KillBufferNpcs();
				if(BufferNpcClassId)
				{
					map<wstring, wstring> aiParams;
					aiParams.insert(pair<wstring, wstring>(L"fnHi", L"buffer_npc_torneo.htm"));
					m_managerServerId = NpcServer::SpawnNpcEx(BufferNpcClassId, buffer1_Pos.x, buffer1_Pos.y, buffer1_Pos.z, aiParams);
					m_managerServerId2 = NpcServer::SpawnNpcEx(BufferNpcClassId, buffer2_Pos.x, buffer2_Pos.y, buffer2_Pos.z, aiParams);
				}

				m_stateTime = time(NULL);
				m_state = StateCountDown;
				break;
			}
		case StateCountDown:
			{
				time_t diff = (m_stateTime + countDownTime) - currentTime;
				if(diff > 0)
				{
					if(fightStartRemindMsg.size() > 0 && (diff == 60 || diff == 30 || diff == 15 || diff == 10 || diff < 6))
					{
						TCHAR remainSec[16];
						_itot_s(static_cast<int>(diff), remainSec, 16, 10);
						wstring announce = Utils::ReplaceString(fightStartRemindMsg, _T("[param]"), remainSec);
						SendMessageDist(announce.c_str());
					}

					if(diff == 10)
					{
						KillBufferNpcs();
					}
				}
				else
				{
					KillBufferNpcs();
					if(EnCondicionesDePelear())
					{
						SendMessageDist(fightStartRemindMsg2.c_str());
						m_stateTime = time(NULL);
						m_state = StateFight;
					}
					else
					{
						CleanupCurrentFight();
						m_stateTime = time(NULL);
						m_state = StatePrepararInicioTorneo;
					}
				}
				break;
			}
		case StateFight:
			{
				time_t diff = (m_stateTime + fightTime) - currentTime;
				if(diff > 0)
				{
					if(!EnCondicionesDePelear())
					{
						CleanupCurrentFight();
						m_stateTime = time(NULL);
						m_state = StatePrepararInicioTorneo;
					}
				}
				else
				{
					m_stateTime = time(NULL);
					m_finishProcessed = false;
					m_state = StateFinish;
				}
				break;
			}
		case StateFinish:
			{
				if(!m_finishProcessed)
				{
					m_finishProcessed = true;
					ResolveByDamage();
				}

				time_t diff = (m_stateTime + 8) - currentTime;
				if(diff <= 0)
				{
					bool finishNow = m_finishTournamentPending;
					CleanupCurrentFight();
					if(finishNow)
					{
						FinishTournament();
					}
					else
					{
						m_stateTime = time(NULL);
						m_state = StatePrepararInicioTorneo;
					}
				}
				break;
			}
		case StateDelete:
			{
				TerminarTorneo();
				break;
			}
		default:
			break;
		}
	}
	Unlock();

	unguard;
}

void PvPEvents::EnviarAnnouncePeleaCancelada(wstring m_Message)
{
	size_t pos = m_Message.find(L"$char1");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 6, peleador1W);
		pos = m_Message.find(L"$char1");
	}
	pos = m_Message.find(L"$char2");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 6, peleador2W);
		pos = m_Message.find(L"$char2");
	}
	SendMessageDist(m_Message.c_str());
}



bool PvPEvents::EnCondicionesDePelear()
{
	guard;

	bool valid1 = (peleador1 && peleador1->ValidUser() && peleador1->pSD->activateOfflineShopTime == 0);
	bool valid2 = (peleador2 && peleador2->ValidUser() && peleador2->pSD->activateOfflineShopTime == 0);

	if(valid1 && valid2)
	{
		bool zone1 = (peleador1->pED->inZoneCustomEventPvp != 0);
		bool zone2 = (peleador2->pED->inZoneCustomEventPvp != 0);

		if(zone1 && zone2)
		{
			peleador1->pED->inEventPvpLocked = false;
			peleador2->pED->inEventPvpLocked = false;
			unguard;
			return true;
		}
		else if(!zone1 && !zone2)
		{
			EnviarAnnouncePeleaCancelada(NingunoDeLosPeronajesOnlineMsg);
			ResolveBothLose();
		}
		else if(!zone1 && zone2)
		{
			EnviarAnnouncePeleaCancelada(PeronajesCharNo1OnlineMsg);
			ResolveCurrentFight(peleador2W, peleador1W, false);
		}
		else
		{
			EnviarAnnouncePeleaCancelada(PeronajesCharNo2OnlineMsg);
			ResolveCurrentFight(peleador1W, peleador2W, false);
		}
	}
	else if(!valid1 && !valid2)
	{
		EnviarAnnouncePeleaCancelada(NingunoDeLosPeronajesOnlineMsg);
		ResolveBothLose();
	}
	else if(!valid1 && valid2)
	{
		EnviarAnnouncePeleaCancelada(PeronajesCharNo1OnlineMsg);
		ResolveCurrentFight(peleador2W, peleador1W, false);
	}
	else if(valid1 && !valid2)
	{
		EnviarAnnouncePeleaCancelada(PeronajesCharNo2OnlineMsg);
		ResolveCurrentFight(peleador1W, peleador2W, false);
	}

	unguard;
	return false;
}


void PvPEvents::MensajeGanadorPelea(wstring player)
{
	wstring m_Message = HaGanadoLaPeleaMsg;		//wstring m_Message = L"Evento: $charName a ganado la pelea!" ;
	size_t pos = m_Message.find(L"$charName");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 9, player);
		pos = m_Message.find(L"$charName");
	}
	SendMessageDist(m_Message.c_str());
}

void PvPEvents::UserDescalificar(wstring player)
{
	guard;
	SetPlayerDescalificado(player, TRUE);
	unguard;
}

void PvPEvents::UserPasarDeRonda(wstring player)
{
	guard;

	int idx = FindRoundIndex(player);
	if(idx >= 0)
	{
		m_usersRounds[idx].second.ronda++;
		m_usersRounds[idx].second.descalificado = FALSE;
		RequestSavePvPEvent(m_usersRounds[idx].second.charId, m_usersRounds[idx].second.ronda, m_usersRounds[idx].second.descalificado, m_usersRounds[idx].second.pos);

		User* pUser = GetUserByCharIdSafe(m_usersRounds[idx].second.charId);
		if(pUser && pUser->ValidUser())
			SumarPunto(pUser);
	}

	UltimoGanador = player;
	SyncFixture();

	unguard;
}

bool PvPEvents::DetectarHwid(User* pUser, wstring player)
{
	bool ret = true;

	if(HwidDetect)
	{
		m_Lock.Enter();
		for (vector<pair<wstring, PVPUser>>::iterator iter = m_usersRounds.begin(); iter != m_usersRounds.end(); ++iter) {
			if (iter->first == player) {
				if (!(iter->second.Hwid == pUser->pSocket->pED->longHWID.ToString())) {
					g_Log.Add(CLog::Error, "[%s] [%S] - [%S] - [%S]!", __FUNCTION__, player.c_str(), iter->second.Hwid.c_str(), pUser->pSocket->pED->longHWID.ToString().c_str());
					ret = false;
				}
				break;
			}
		}
		m_Lock.Leave();

//		g_Log.Add(CLog::Error, "[%s] [%S] - [%S] - [%S]!", __FUNCTION__, player.c_str(), iter->second.Hwid.c_str(), pUser->pSocket->pED->longHWID.ToString().c_str());
	}

	return ret;
}


void PvPEvents::OnDie(User *pUser, CCreature *pEnemy, bool empateAtk)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return;
	}

	if(pUser->pED->inEventPvp <= 0 || m_matchResolved)
	{
		unguard;
		return;
	}

	User* pWinner = NULL;
	wstring winnerName = L"";
	wstring loserName = L"";

	if(pUser == peleador1)
	{
		pWinner = peleador2;
		winnerName = peleador2W;
		loserName = peleador1W;
	}
	else if(pUser == peleador2)
	{
		pWinner = peleador1;
		winnerName = peleador1W;
		loserName = peleador2W;
	}
	else if(pEnemy && pEnemy->ValidUser())
	{
		User* pEnemyUser = pEnemy->GetUser();
		if(pEnemyUser == peleador1)
		{
			pWinner = peleador1;
			winnerName = peleador1W;
			loserName = peleador2W;
		}
		else if(pEnemyUser == peleador2)
		{
			pWinner = peleador2;
			winnerName = peleador2W;
			loserName = peleador1W;
		}
	}

	if(pWinner && pWinner->ValidUser() && pWinner->pED->inEventPvp > 0)
	{
		if(CSkillInfo *pSI = g_SkillDB.GetSkillInfo(2025, 1))
		{
			pSI->ActivateSkill(pWinner, pWinner);
			CSkillFx::BroadcastAutoCastSkill(pWinner->CastCreature()->nObjectID, pWinner->CastCreature()->nObjectID, 2025, 1, &pWinner->CastCreature()->pSD->Pos);
		}

		ResolveCurrentFight(winnerName, loserName, true);

		if(!empateAtk)
		{
			m_stateTime = time(NULL);
			m_finishProcessed = true;
			m_state = StateFinish;
		}
	}

	unguard;
}

bool PvPEvents::EnviarAPelear(User* pUser1, User* pUser2)
{
	guard;

	if(!pUser1 || !pUser1->ValidUser() || !pUser2 || !pUser2->ValidUser())
	{
		unguard;
		return false;
	}

	PrepareUserForFight(pUser1, 1, Player1_Pos);
	PrepareUserForFight(pUser2, 2, Player2_Pos);

	wstring m_Message = ProximaPeleaMsg;
	size_t pos = m_Message.find(L"$char1");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 6, peleador1W);
		pos = m_Message.find(L"$char1");
	}

	pos = m_Message.find(L"$char2");
	while(pos != wstring::npos)
	{
		m_Message = m_Message.replace(pos, 6, peleador2W);
		pos = m_Message.find(L"$char2");
	}

	SendMessageDist(m_Message.c_str());

	m_stateTime = time(NULL);
	m_state = StatePrepare;

	unguard;
	return true;
}


bool PvPEvents::CommandCacheD(wstring wsParams)
{
	guard;

	unguard;
	return true;
}

void PvPEvents::SendMessageDist(const WCHAR* wAnnounce)
{
	FVector pos;
	pos.x = Player1_Pos.x;
	pos.y = Player1_Pos.y;
	pos.z = Player1_Pos.z;
		
	Utils::BroadcastToAllUser_AnnounceDist(wAnnounce, 20000, pos);
//	L2Server::BroadcastToNeighborDist(NULL, &pos, 40960, msg.GetSize(), msg.GetBuff());
}

void PvPEvents::LoadTournamentPoints()
{
	guard;

	std::map<INT32, PvPTournamentRankInfo> loaded;

	if(m_tournamentPointsFile.empty())
	{
		m_Lock.Enter();
		m_tournamentPoints.clear();
		m_Lock.Leave();
		unguard;
		return;
	}

	FILE* f = NULL;
	_wfopen_s(&f, m_tournamentPointsFile.c_str(), L"rt, ccs=UNICODE");
	if(f)
	{
		wchar_t lineBuf[8192];
		while(fgetws(lineBuf, (int)(sizeof(lineBuf) / sizeof(lineBuf[0])), f))
		{
			std::wstring line = lineBuf;
			PvPEvents_TrimRight(line);

			if(line.empty())
				continue;
			if(line[0] == L'#')
				continue;

			// Formato: charId 	 points 	 charName
			size_t p1 = line.find(L'\t');
			if(p1 == std::wstring::npos)
				continue;

			size_t p2 = line.find(L'\t', p1 + 1);
			if(p2 == std::wstring::npos)
				continue;

			std::wstring sId = line.substr(0, p1);
			std::wstring sPts = line.substr(p1 + 1, p2 - (p1 + 1));
			std::wstring sName = line.substr(p2 + 1);
			PvPEvents_TrimRight(sName);

			INT32 charId = (INT32)_wtoi(sId.c_str());
			INT32 points = (INT32)_wtoi(sPts.c_str());

			if(charId <= 0)
				continue;
			if(points < 0)
				points = 0;

			PvPTournamentRankInfo info;
			info.charName = sName;
			info.points = points;
			loaded[charId] = info;
		}

		fclose(f);
	}

	m_Lock.Enter();
	m_tournamentPoints = loaded;
	m_Lock.Leave();

	g_Log.Add(CLog::Blue, "Loaded tournament points: [%d] players from [%S].", (int)loaded.size(), m_tournamentPointsFile.c_str());

	unguard;
}

void PvPEvents::SaveTournamentPoints()
{
	guard;

	if(m_tournamentPointsFile.empty())
	{
		unguard;
		return;
	}

	std::vector<PvPTournamentRankRow> snapshot;

	m_Lock.Enter();
	snapshot.reserve(m_tournamentPoints.size());
	std::map<INT32, PvPTournamentRankInfo>::const_iterator it;
	for(it = m_tournamentPoints.begin(); it != m_tournamentPoints.end(); ++it)
	{
		PvPTournamentRankRow r;
		r.charId = it->first;
		r.charName = it->second.charName;
		r.points = it->second.points;
		snapshot.push_back(r);
	}
	m_Lock.Leave();

	std::wstring tmpFile = m_tournamentPointsFile + L".tmp";

	FILE* f = NULL;
	_wfopen_s(&f, tmpFile.c_str(), L"wt, ccs=UNICODE");
	if(!f)
	{
		unguard;
		return;
	}

	fputws(L"# charId\tpoints\tcharName\r\n", f);

	for(size_t n = 0; n < snapshot.size(); n++)
	{
		fwprintf(f, L"%d\t%d\t%s\r\n", snapshot[n].charId, snapshot[n].points, snapshot[n].charName.c_str());
	}

	fclose(f);

	MoveFileExW(tmpFile.c_str(), m_tournamentPointsFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);

	unguard;
}

void PvPEvents::AddTournamentRankPoints(User* pUser, INT32 delta)
{
	guard;

	if(!m_tournamentRankEnabled)
	{
		unguard;
		return;
	}

	if(!pUser || !pUser->ValidUser() || delta <= 0)
	{
		unguard;
		return;
	}

	INT32 total = 0;

	m_Lock.Enter();
	PvPTournamentRankInfo& info = m_tournamentPoints[(INT32)pUser->nDBID];
	if(pUser->pSD->wszName[0])
		info.charName = pUser->pSD->wszName;
	if(info.charName.empty())
		info.charName = L"-";
	info.points += delta;
	total = info.points;
	m_Lock.Leave();

	SaveTournamentPoints();

	g_Logger.Add(L"User[%s] sumo [%d] puntos de torneo ranking archivo. Total[%d]", pUser->pSD->wszName, delta, total);

	unguard;
}

bool PvPEvents::AddTournamentRankPointsByNameNoSave(const std::wstring& player, INT32 delta, const WCHAR* reason)
{
	guard;

	if(!m_tournamentRankEnabled)
	{
		unguard;
		return false;
	}

	if(player.size() == 0 || delta <= 0)
	{
		unguard;
		return false;
	}

	INT32 charId = 0;
	std::wstring charName = player;

	int idx = FindRoundIndex(player);
	if(idx >= 0)
	{
		charId = m_usersRounds[idx].second.charId;
		if(m_usersRounds[idx].first.size() > 0)
			charName = m_usersRounds[idx].first;
	}

	User* pUser = NULL;
	if(charId > 0)
		pUser = GetUserByCharIdSafe(charId);

	if(pUser && pUser->ValidUser())
	{
		charId = (INT32)pUser->nDBID;
		if(pUser->pSD->wszName[0])
			charName = pUser->pSD->wszName;
	}

	if(charId <= 0)
	{
		unguard;
		return false;
	}

	if(charName.empty())
		charName = L"-";

	INT32 total = 0;

	m_Lock.Enter();
	PvPTournamentRankInfo& info = m_tournamentPoints[charId];
	info.charName = charName;
	info.points += delta;
	total = info.points;
	m_Lock.Leave();

	if(reason && reason[0])
	{
		g_Logger.Add(L"User[%s] sumo [%d] puntos ranking torneo por [%s]. Total[%d]", charName.c_str(), delta, reason, total);
	}
	else
	{
		g_Logger.Add(L"User[%s] sumo [%d] puntos ranking torneo. Total[%d]", charName.c_str(), delta, total);
	}

	unguard;
	return true;
}

void PvPEvents::AddTournamentRankPointsByName(const std::wstring& player, INT32 delta, const WCHAR* reason)
{
	guard;

	if(AddTournamentRankPointsByNameNoSave(player, delta, reason))
		SaveTournamentPoints();

	unguard;
}

void PvPEvents::ShowTournamentRanking(User* pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return;
	}

	const WCHAR* wHtml = g_HtmlCache.Get(m_tournamentRankingHtml.c_str());
	if(!wHtml)
	{
		g_Log.Add(CLog::Error, "[%s] Cannot find [%S]!", __FUNCTION__, m_tournamentRankingHtml.c_str());
		unguard;
		return;
	}

	std::wstring html(wHtml);
	std::vector<PvPTournamentRankRow> rows;

	m_Lock.Enter();
	rows.reserve(m_tournamentPoints.size());
	std::map<INT32, PvPTournamentRankInfo>::const_iterator it;
	for(it = m_tournamentPoints.begin(); it != m_tournamentPoints.end(); ++it)
	{
		if(it->second.points <= 0)
			continue;

		PvPTournamentRankRow r;
		r.charId = it->first;
		r.charName = it->second.charName;
		r.points = it->second.points;
		if(r.charName.empty())
			r.charName = L"-";
		rows.push_back(r);
	}
	m_Lock.Leave();

	std::sort(rows.begin(), rows.end(), PvPEvents_TournamentRankSort);

	std::wstringstream ss;
	int shown = 0;
	for(size_t n = 0; n < rows.size() && shown < m_tournamentRankingTopCount; n++, shown++)
	{
		ss << L"<tr>"
		   << L"<td width=30 align=center>" << (shown + 1) << L"</td>"
		   << L"<td width=140 align=left>" << rows[n].charName << L"</td>"
		   << L"<td width=50 align=center>" << rows[n].points << L"</td>"
		   << L"</tr>\r\n";
	}

	std::wstring rowsHtml = ss.str();
	if(rowsHtml.empty())
		rowsHtml = L"<tr><td width=30 align=center>1</td><td width=140 align=left>-</td><td width=50 align=center>0</td></tr>\r\n";

	html = Utils::ReplaceString(html, m_tournamentRankingPlaceholder.c_str(), rowsHtml.c_str(), true);
	pUser->ShowHTML(m_tournamentRankingHtml.c_str(), html.c_str(),0);

	unguard;
}

/*
void PvPEvents::SumarPunto(User* pUser)
{
	guard;

	if(pUser && pUser->ValidUser() && sumarpuntos_torneo)
	{
		pUser->pED->EventPvpPointsTotal += 1;
		pUser->pED->EventPvpPointsTemporal += 1;
		//pUser->pED->EventPvpCategoria = Categoria;
		RequestSavePvPEventUserVars(pUser);
	}

	unguard;
}
*/

void PvPEvents::SumarPunto(User* pUser)
{
	guard;

	// Sistema viejo desactivado.
	// El ranking nuevo suma puntos solamente al finalizar el torneo,
	// dentro de GiveTournamentRankPoints().
	(void)pUser;

	unguard;
}


void PvPEvents::RequestLoadPvPEvent()
{
	g_DB.Send("chd", 0xF9, CI_REQUEST_LOAD_PVPEVENT, 0);		//n_EventID en ves de 0 proximamente para reanudar un torneo tras caida del server
}

void PvPEvents::RequestSavePvPEvent(int charId, int ronda, bool descalificado, int pos)
{
	g_DB.Send("chddddd", 0xF9, CI_REQUEST_SAVE_PVPEVENT, n_EventID, charId, ronda, descalificado, pos);
}

bool PvPEvents::ReplyLoadPvPEvent(CDBSocket *pSocket, const unsigned char* packet, UINT packetId)
{
	INT32 EventId;
	INT32 UsersCount;

	packet = Disassemble(packet, "dd", &EventId, &UsersCount);
	if(UsersCount > 0)
	{
		//AGREGAR USUARIOS AL TORNEO SI LOS HAY
		g_PvPEvents.n_EventID = EventId;
	}
	else
	{
		g_PvPEvents.n_EventID = EventId+1;
	}

	return true;
}


void PvPEvents::RequestLoadPvPEventUserVars(UINT charId)
{
	g_DB.Send("chd", 0xF9, CI_REQUEST_LOAD_PVPEVENT_PLAYER_VARS, charId);
}

bool PvPEvents::ReplyLoadPvPEventUserVars(CDBSocket *pSocket, const unsigned char* packet, UINT packetId)
{
	INT32 charId;
	INT32 PointsTotal;
	INT32 PointsTemporal;
	INT32 Categoria;
	WCHAR wHash[33];

	packet = Disassemble(packet, "ddddS", &charId, &PointsTotal, &PointsTemporal, &Categoria, sizeof(wHash), wHash);

	if(User *pUser = g_UserDB.GetUserByDBID(charId)->SafeCastUser())
	{
		pUser->pED->EventPvpPointsTotal = PointsTotal;
		pUser->pED->EventPvpPointsTemporal = PointsTemporal;
		pUser->pED->EventPvpCategoria = Categoria;

		for(UINT n=0;n<32;n++)
		{
			pUser->pED->EventPvplongHWID.hash[n] = static_cast<BYTE>(wHash[n]);
		}
	}

	return true;
}

void PvPEvents::RequestSavePvPEventUserVars(User* pUser)
{
	if(pUser->ValidUser())
	{
		int charId = pUser->nDBID;
		int puntosTotal = pUser->pED->EventPvpPointsTotal;
		int puntosTemp = pUser->pED->EventPvpPointsTemporal;
		int category = pUser->pED->EventPvpCategoria;

		const WCHAR* hwidReal = pUser->pSocket->pED->longHWID.ToString().c_str();
		if(!(pUser->pED->EventPvplongHWID.ToString() == L"00000000000000000000000000000000"))
			hwidReal = pUser->pED->EventPvplongHWID.ToString().c_str();


		g_DB.Send("chddddS", 0xF9, CI_REQUEST_SAVE_PVPEVENT_PLAYER_VARS, charId, puntosTotal, puntosTemp, category, hwidReal);
	}
}

//	INT32 EventPvpPointsTotal;
//	INT32 EventPvpPointsTemporal;
//	INT32 EventPvpCategoria;


bool PvPEvents::Bypass(User* pUser, wstring wBypass)
{


	if( wBypass.find(L"pvp_event?") == 0)
	{
		UserExCommandPvPEvents(pUser, wBypass);
		return true;
	}else if( wBypass.find(L"pvp_event_register?") == 0)
	{
		Register(pUser);
		return true;
	}else if(wBypass.find(L"pvp_event_unregister?") == 0)
	{
		UnRegister(pUser);
		return true;
	}else if(wBypass.find(L"pvp_event_habilitarRegistro?") == 0)
	{
		HabilitarRegistro();
		return true;
	}else if(wBypass.find(L"pvp_event_cerrarRegistro?") == 0)
	{
		CerrarRegistro();
		return true;
	}else if(wBypass.find(L"pvp_event_set_maxUsers?") == 0)
	{
		UINT maxUsers = Parser::GetBypassValueInt(wBypass.c_str(), L"cantidad");
		SetMaxPlayers(maxUsers);
		return true;
	}else if(wBypass.find(L"pvp_event_terminar?") == 0)
	{
		TerminarTorneo();
		return true;
	}else if(wBypass.find(L"pvp_event_no_sumar?") == 0)
	{
		sumarpuntos_torneo = false;
		pUser->SendSystemMessage(L"EN TORNEO NO SUMARA PUNTOS DE LIGA");
		return true;
	}else if(wBypass.find(L"pvp_event_si_sumar?") == 0)
	{
		sumarpuntos_torneo = true;
		pUser->SendSystemMessage(L"EN TORNEO SI SUMARA PUNTOS DE LIGA");
		return true;
	}else if(wBypass.find(L"pvp_event_forzar_proxima?") == 0)
	{
		pUser->SendSystemMessage(L"FORZANDO Y DEBUG");


		m_stateTime = time(NULL);
		SleepEntreCadaPeleaTemp = 1000;
		m_state = StatePrepararInicioTorneo;
		TorneoComenzado = true;

		return true;
	}else if(wBypass.find(L"pvp_event_get_ranking?") == 0)
	{
		ShowTournamentRanking(pUser);
		return true;
	}else if(wBypass.find(L"pvp_event_reload_ranking?") == 0)
	{
		LoadTournamentPoints();
		ShowTournamentRanking(pUser);
		return true;
	}else if(wBypass.find(L"pvp_event_get_grilla?") == 0)
	{
		UINT grilla = Parser::GetBypassValueInt(wBypass.c_str(), L"grilla");

		grilla *=64;
		
			//const WCHAR *wHtml = g_HTMLCacheManager.GetHTMLFile( L"torneo_grilla.htm", pUser->pSD->bLang);
			const WCHAR *wHtml = g_HtmlCache.Get(L"torneo_grilla.htm");
			if(wHtml)
			{
				if(UpdateFixture)
				{
					UpdateFixture = false;

					wstring html(wHtml);

					int count = 0;
					m_Lock.Enter();
					//for (std::map<std::wstring, PVPUser>::iterator it = m_usersGrillaClientes.begin(); it != m_usersGrillaClientes.end(); ++it) 
					for (std::vector<std::pair<std::wstring, PVPUser> >::iterator it = m_usersGrillaClientes.begin(); it != m_usersGrillaClientes.end(); ++it)
					{
						wstring playerName = it->first; // Obtener el nombre del jugador

						bool shouldShorten = false; // Bandera para determinar si se debe acortar el nombre

						size_t consecutiveCount = 1; // Contador para caracteres consecutivos
						wchar_t prevChar = playerName[0]; // Carácter previo inicializado con el primer carácter

						for (size_t i = 1; i < playerName.length(); i++) {
							if (playerName[i] == prevChar) {
								consecutiveCount++;
								if (consecutiveCount > 7) {
									shouldShorten = true;
									break;
								}
							} else {
								consecutiveCount = 1;
								prevChar = playerName[i];
							}
						}

						if (shouldShorten) {
							// Acortar el nombre agregando "..." al final
							playerName = playerName.substr(0, 4) + L"...";
						}

						
						if (it->second.ronda >= 1) {
							html = Utils::ReplaceString(html, L"RONDA_1", playerName, false);
						}
						if (it->second.ronda >= 2) {
							html = Utils::ReplaceString(html, L"RONDA_2", playerName, false);
						}
						if (it->second.ronda >= 3) {
							html = Utils::ReplaceString(html, L"RONDA_3", playerName, false);
						}
						if (it->second.ronda >= 4) {
							html = Utils::ReplaceString(html, L"RONDA_4", playerName, false);
						}
						if (it->second.ronda >= 5) {
							html = Utils::ReplaceString(html, L"RONDA_5", playerName, false);
						}
						if (it->second.ronda >= 6) {
							html = Utils::ReplaceString(html, L"RONDA_6", playerName, false);
						}
						if (it->second.ronda >= 7) {
							html = Utils::ReplaceString(html, L"RONDA_7", playerName, false);
						}
					}
					m_Lock.Leave();

					html = Utils::ReplaceString(html, L"RONDA_1", L"", true);
					html = Utils::ReplaceString(html, L"RONDA_2", L"", true);
					html = Utils::ReplaceString(html, L"RONDA_3", L"", true);
					html = Utils::ReplaceString(html, L"RONDA_4", L"", true);
					html = Utils::ReplaceString(html, L"RONDA_5", L"", true);
					html = Utils::ReplaceString(html, L"RONDA_6", L"", true);
					html = Utils::ReplaceString(html, L"RONDA_7", L"", true);

					html_fixture = html;

					ShowBoard(pUser, html.c_str());
				}
				else
				{

					//pUser->ShowBoard(html_fixture.c_str());
					ShowBoard(pUser, html_fixture.c_str());
				}
			}


		return true;
	}

	return false;
}



void PvPEvents::ShowBoard(User* pUser, const WCHAR *wHtml)
{
		wstring html(wHtml);
		html = Utils::ReplaceString(html, L"\t", L"", true);
		size_t html_size = html.size() * 2;

		if(html_size < 8180)
		{
			wstringstream htmlStream1;
			htmlStream1 << L"101" << L"\b" << html.substr(0,4090);
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream1.str().c_str() );
				
			wstringstream htmlStream2;
			htmlStream2 << L"102" << L"\b";
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream2.str().c_str() );

			wstringstream htmlStream3;
			htmlStream3 << L"103" << L"\b";
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream3.str().c_str() );
		}
		else if(html_size < 8180 * 2)
		{
			wstringstream htmlStream1;
			htmlStream1 << L"101" << L"\b" << html.substr(0,4090);
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream1.str().c_str() );
				
			wstringstream htmlStream2;
			htmlStream2 << L"102" << L"\b" << html.substr(4090,html.size());
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream2.str().c_str() );

			wstringstream htmlStream3;
			htmlStream3 << L"103" << L"\b";
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream3.str().c_str() );
		}
		else if(html_size < 8180 * 3)
		{
			wstringstream htmlStream1;
			htmlStream1 << L"101" << L"\b" << html.substr(0,4090);
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream1.str().c_str() );
				
			wstringstream htmlStream2;
			htmlStream2 << L"102" << L"\b" << html.substr(4090,4090);
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream2.str().c_str() );
				
			wstringstream htmlStream3;
			htmlStream3 << L"103" << L"\b" << html.substr(8180,4090);
			pUser->pSocket->Send("ccSSSSSSSSS", 0x6E, 0x01, L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", L"bypass _auction_show", htmlStream3.str().c_str() );
		}
		else
		{
			g_Log.Add(CLog::Error, "[%s] The html is REAL BIG![%d]!", __FUNCTION__, html_size);
		}
}


bool PvPEvents::UnRegister(User *pUser)
{
	guard;

	if(enableRegister || m_state == StateRegistrationAutomatico)
	{
		wstringstream name;
		name << pUser->pSD->wszName;
		wstring charname;
		name >> charname;


//		map<wstring, PVPUser>::iterator Iter = m_usersRegister.find(charname);
//		if(Iter!= m_usersRegister.end())
		m_Lock.Enter();
		for (vector<pair<wstring, PVPUser>>::iterator Iter = m_usersRegister.begin(); Iter != m_usersRegister.end(); ++Iter) {
			if (Iter->first == charname)
			{
				m_usersRegister.erase(Iter);
				registeredPlayers -= 1;
				//RequestSavePvPEventRegister(pUser->pSD->wszName, pUser->pSocket->pED->longHWID.ToWchar(), 2);	//2 eliminar
				pUser->SendSystemMessage(L"Ya no estas anotado al evento!");

				const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent.htm");
				wstring html(wHtml);
				html = Utils::ReplaceString(html, L"<?playername?>", pUser->pSD->wszName , true);
				html = Utils::ReplaceString(html, L"<?maxPlayers?>", maxPlayers, true);
				html = Utils::ReplaceString(html, L"<?registeredPlayers?>", g_PvPEvents.registeredPlayers, true);

				html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", inscripcionItemCount, true);
				html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", inscripcionItemName, true);
				html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", inscripcionItemIcon, true);

				html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", premioItemCount, true);
				html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", premioItemName, true);
				html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", premioItemIcon, true);

				pUser->ShowHTML(L"pvpevent.htm", html.c_str(), 0);

				m_Lock.Leave();
				unguard;
				return true;
			}
		}
		m_Lock.Leave();
	}

	unguard;
	return false;
}




bool PvPEvents::UserExCommandPvPEvents(User *pUser, wstring params)
{
	guard;
	if(g_torneo)
	{
		if (pUser->pED->tvtUser.status == TvT::UserNone)
		{
			if (g_PvPEvents.enableRegister || g_PvPEvents.m_state == StateRegistrationAutomatico)
			{
				const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent.htm");
				if(wHtml)
				{

					wstringstream name;
					name << pUser->pSD->wszName;
					wstring charname;
					name >> charname;

					g_PvPEvents.m_Lock.Enter();
					for (vector<pair<wstring, PVPUser>>::iterator Iter = g_PvPEvents.m_usersRegister.begin(); Iter != g_PvPEvents.m_usersRegister.end(); ++Iter) {
						if (Iter->first == charname)
						{
							const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_anotado.htm");
							wstring html(wHtml);
							html = Utils::ReplaceString(html, L"<?playername?>", Iter->first , true);
							html = Utils::ReplaceString(html, L"<?maxPlayers?>", g_PvPEvents.maxPlayers, true);
							html = Utils::ReplaceString(html, L"<?registeredPlayers?>", g_PvPEvents.registeredPlayers, true);

							if(g_PvPEvents.TorneoCategoria == 0)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
							else if(g_PvPEvents.TorneoCategoria == 1)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
							else if(g_PvPEvents.TorneoCategoria == 2)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primer", true);
							else if(g_PvPEvents.TorneoCategoria == 3)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);
							else if(g_PvPEvents.TorneoCategoria == 30)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Todas", true);

							html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
							html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
							html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

							html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
							html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
							html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);



							pUser->ShowHTML(L"pvpevent_anotado.htm", html.c_str(), 0);

							g_PvPEvents.m_Lock.Leave();
							unguard;
							return true;
						}
					}
					g_PvPEvents.m_Lock.Leave();

					//for(map<wstring, PVPUser>::iterator Iter = g_PvPEvents.m_usersRegister.begin();Iter!=g_PvPEvents.m_usersRegister.end();Iter++)
					g_PvPEvents.m_Lock.Enter();
					for (vector<pair<wstring, PVPUser>>::iterator Iter = g_PvPEvents.m_usersRegister.begin(); Iter != g_PvPEvents.m_usersRegister.end(); ++Iter) 
					{
						if(Iter->second.Hwid == pUser->pSocket->pED->longHWID.ToString() && g_PvPEvents.HwidDetect)
						{
							const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_anotado_hwid.htm");
							wstring html(wHtml);
							html = Utils::ReplaceString(html, L"<?playername?>", Iter->first , true);
							html = Utils::ReplaceString(html, L"<?maxPlayers?>", g_PvPEvents.maxPlayers, true);
							html = Utils::ReplaceString(html, L"<?registeredPlayers?>", g_PvPEvents.registeredPlayers, true);

							if(g_PvPEvents.TorneoCategoria == 0)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
							else if(g_PvPEvents.TorneoCategoria == 1)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
							else if(g_PvPEvents.TorneoCategoria == 2)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primer", true);
							else if(g_PvPEvents.TorneoCategoria == 3)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);
							else if(g_PvPEvents.TorneoCategoria == 30)
								html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Todas", true);


							html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
							html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
							html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

							html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
							html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
							html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);


							pUser->ShowHTML(L"pvpevent_anotado_hwid.htm", html.c_str(), 0);

							g_PvPEvents.m_Lock.Leave();
							unguard;
							return false;
						}
					}
					g_PvPEvents.m_Lock.Leave();

					wstring html(wHtml);
					html = Utils::ReplaceString(html, L"<?maxPlayers?>", g_PvPEvents.maxPlayers, true);
					html = Utils::ReplaceString(html, L"<?registeredPlayers?>", g_PvPEvents.registeredPlayers, true);
					html = Utils::ReplaceString(html, L"<?CategoryPlayer?>", pUser->pED->EventPvpCategoria, true);


					if(g_PvPEvents.TorneoCategoria == 0)
						html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
					else if(g_PvPEvents.TorneoCategoria == 1)
						html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
					else if(g_PvPEvents.TorneoCategoria == 2)
						html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primer", true);
					else if(g_PvPEvents.TorneoCategoria == 3)
						html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);
					else if(g_PvPEvents.TorneoCategoria == 30)
						html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Todas", true);

					html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
					html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
					html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

					html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
					html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
					html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);


					pUser->ShowHTML(L"pvpevent.htm", html.c_str(), 0);
				}else
				{
					g_Log.Add(CLog::Error, "[%s] Cannot find pvpevent.htm!", __FUNCTION__);
				}

			}
			else
			{
				wstring wHtml = g_HtmlCache.Get(L"pvpevent_cerrado.htm");
				PlayerAction::ShowHTML(pUser, L"pvpevent_cerrado.htm", wHtml.c_str(), 0);
			}
		}
		else
		{
			wstring wHtml = g_HtmlCache.Get(L"pvpevent_cerrado.htm");
			PlayerAction::ShowHTML(pUser, L"pvpevent_cerrado.htm", wHtml.c_str(), 0);
		}
	}


	unguard;
	return false;
}

bool PvPEvents::InEvent(User *pUser)
{
	guard;

	wstringstream name;
	name << pUser->pSD->wszName;
	wstring charname;
	name >> charname;

	bool resgistrado = false;

	m_Lock.Enter();

	//map<wstring, PVPUser>::iterator Iter = m_usersRegister.find(charname);
	for (vector<pair<wstring, PVPUser>>::iterator Iter = m_usersRegister.begin(); Iter != m_usersRegister.end(); ++Iter) {
		if (Iter->first == charname)
		{
			resgistrado = true;
		}
	}

	if(resgistrado)
	{
		for (vector<pair<wstring, PVPUser>>::iterator Iter2 = m_usersRounds.begin(); Iter2 != m_usersRounds.end(); ++Iter2) {
			if (Iter2->first == charname) {
				if(!Iter2->second.descalificado)
				{
					m_Lock.Leave();
					unguard;
					return true;
				}
			}
		}
	}
	m_Lock.Leave();

	unguard;
	return false;
}

void PvPEvents::CheckStartWhenFull()
{
    guard;

    if(!TorneoStartWhenFull)
    {
        unguard;
        return;
    }

    if(!enableRegister)
    {
        unguard;
        return;
    }

    if(m_state != StateRegistration)
    {
        unguard;
        return;
    }

    if(maxPlayers <= 0)
    {
        unguard;
        return;
    }

    INT32 count = 0;

    m_Lock.Enter();
    count = static_cast<INT32>(m_usersRegister.size());
    m_Lock.Leave();

    if(count < maxPlayers)
    {
        unguard;
        return;
    }

    enableRegister = false;

    if(RegistrationEndMessage.size() > 0)
    {
		if(MostrarAnnounces)
		{
		    Utils::BroadcastToAllUser_Announce(RegistrationEndMessage.c_str());
		}
    }

    m_stateTime = time(NULL);
    m_state = StateGenerarFixture;

    g_Log.Add(CLog::Blue, "[%s] Tournament registration completed. Players[%d/%d]. Starting fixture.",
        __FUNCTION__, count, maxPlayers);

    unguard;
}

bool PvPEvents::Register(User *pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return false;
	}

	if(g_ClanTournament.IsUserParticipant(pUser))
	{
		pUser->SendSystemMessage(L"Ya estas participando en el torneo de clanes.");
		unguard;
		return true;
	}

	if(!(enableRegister || m_state == StateRegistrationAutomatico))
	{
		unguard;
		return true;
	}

	if(!pUser->inventory.HaveItemByClassID(inscripcionItemId, inscripcionItemCount))
	{
		CSystemMessage msg1(SystemMessage::S1_POPUP);
		msg1.AddText(L"No tienes los items necesarios.");
		pUser->pSocket->SendSystemMessage(&msg1);

		unguard;
		return true;
	}

	wstringstream name;
	name << pUser->pSD->wszName;
	wstring charname;
	name >> charname;

	//=========================================================
	// 1) Verificar si el personaje ya esta registrado
	//=========================================================
	bool alreadyRegistered = false;
	wstring alreadyRegisteredName = L"";
	INT32 registeredCountSnapshot = 0;

	m_Lock.Enter();

	for(vector<pair<wstring, PVPUser> >::iterator Iter = m_usersRegister.begin(); Iter != m_usersRegister.end(); ++Iter)
	{
		if(Iter->first == charname)
		{
			alreadyRegistered = true;
			alreadyRegisteredName = Iter->first;
			break;
		}
	}

	registeredCountSnapshot = registeredPlayers;

	m_Lock.Leave();

	if(alreadyRegistered)
	{
		const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_anotado.htm");
		if(wHtml)
		{
			wstring html(wHtml);

			html = Utils::ReplaceString(html, L"<?playername?>", alreadyRegisteredName, true);
			html = Utils::ReplaceString(html, L"<?maxPlayers?>", g_PvPEvents.maxPlayers, true);
			html = Utils::ReplaceString(html, L"<?registeredPlayers?>", registeredCountSnapshot, true);

			if(g_PvPEvents.TorneoCategoria == 0)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
			else if(g_PvPEvents.TorneoCategoria == 1)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
			else if(g_PvPEvents.TorneoCategoria == 2)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primer", true);
			else if(g_PvPEvents.TorneoCategoria == 3)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);
			else if(g_PvPEvents.TorneoCategoria == 30)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Todas", true);

			html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
			html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
			html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

			html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
			html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
			html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);

			pUser->ShowHTML(L"pvpevent_anotado.htm", html.c_str(), 0);
		}

		unguard;
		return true;
	}

	//=========================================================
	// 2) Verificar HWID ya registrado
	//=========================================================
	bool hwidAlreadyRegistered = false;
	wstring hwidRegisteredName = L"";

	if(g_PvPEvents.HwidDetect)
	{
		wstring currentHwid = pUser->pSocket->pED->longHWID.ToString();

		m_Lock.Enter();

		for(vector<pair<wstring, PVPUser> >::iterator Iter = m_usersRegister.begin(); Iter != m_usersRegister.end(); ++Iter)
		{
			if(Iter->second.Hwid == currentHwid)
			{
				hwidAlreadyRegistered = true;
				hwidRegisteredName = Iter->first;
				break;
			}
		}

		registeredCountSnapshot = registeredPlayers;

		m_Lock.Leave();
	}

	if(hwidAlreadyRegistered)
	{
		const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_anotado_hwid.htm");
		if(wHtml)
		{
			wstring html(wHtml);

			html = Utils::ReplaceString(html, L"<?playername?>", hwidRegisteredName, true);
			html = Utils::ReplaceString(html, L"<?maxPlayers?>", g_PvPEvents.maxPlayers, true);
			html = Utils::ReplaceString(html, L"<?registeredPlayers?>", registeredCountSnapshot, true);

			if(g_PvPEvents.TorneoCategoria == 0)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
			else if(g_PvPEvents.TorneoCategoria == 1)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
			else if(g_PvPEvents.TorneoCategoria == 2)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primer", true);
			else if(g_PvPEvents.TorneoCategoria == 3)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);
			else if(g_PvPEvents.TorneoCategoria == 30)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Todas", true);

			html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
			html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
			html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

			html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
			html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
			html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);

			pUser->ShowHTML(L"pvpevent_anotado_hwid.htm", html.c_str(), 0);
		}

		pUser->SendSystemMessage(L"Ya estas registrado en el evento.");

		unguard;
		return true;
	}

	//=========================================================
	// 3) Verificar HWID historico del personaje
	//=========================================================
	if(!(pUser->pED->EventPvplongHWID.ToString() == L"00000000000000000000000000000000"))
	{
		if(memcmp(pUser->pED->EventPvplongHWID.hash, pUser->pSocket->pED->longHWID.hash, 32) && g_PvPEvents.HwidDetect)
		{
			const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_invalidHwid.htm");
			if(wHtml)
			{
				wstring html(wHtml);
				pUser->ShowHTML(L"pvpevent_invalidHwid.htm", html.c_str(), 0);
			}

			pUser->SendSystemMessage(L"No puedes registrar a este Personaje ya que ha jugado su primera ves en una PC diferente.");

			unguard;
			return true;
		}
	}

	//=========================================================
	// 4) Verificar categoria
	//=========================================================
	if((TorneoCategoria != CategoryAll) && TorneoCategoria != pUser->pED->EventPvpCategoria)
	{
		const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_errorCategoria.htm");
		if(wHtml)
		{
			wstring html(wHtml);

			html = Utils::ReplaceString(html, L"<?playername?>", pUser->pSD->wszName, true);
			html = Utils::ReplaceString(html, L"<?CategoryPlayer?>", pUser->pED->EventPvpCategoria, true);

			if(g_PvPEvents.TorneoCategoria == 0)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
			else if(g_PvPEvents.TorneoCategoria == 1)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
			else if(g_PvPEvents.TorneoCategoria == 2)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primera", true);
			else if(g_PvPEvents.TorneoCategoria == 3)
				html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);

			html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
			html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
			html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

			html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
			html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
			html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);

			pUser->ShowHTML(L"pvpevent_errorCategoria.htm", html.c_str(), 0);
		}

		pUser->SendSystemMessage(L"No puedes participar en este torneo.");

		unguard;
		return true;
	}

	//=========================================================
	// 5) Registrar jugador
	//=========================================================
	bool registeredOk = false;
	bool tournamentFull = false;
	INT32 registeredAfter = 0;

	PVPUser mapa;
	mapa.charId = pUser->nDBID;
	mapa.Hwid = pUser->pSocket->pED->longHWID.ToString();
	mapa.descalificado = 0;
	mapa.ronda = 1;
	mapa.pos = 0;
	mapa.puesto = 0;
	mapa.semifinalLoser = FALSE;

	m_Lock.Enter();

	if(registeredPlayers < maxPlayers)
	{
		m_usersRegister.push_back(std::make_pair(pUser->pSD->wszName, mapa));

		registeredPlayers += 1;
		registeredAfter = registeredPlayers;

		registeredOk = true;

		if(maxPlayers > 0 && registeredPlayers >= maxPlayers)
			tournamentFull = true;
	}

	m_Lock.Leave();

	if(!registeredOk)
	{
		const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_agotado.htm");
		if(wHtml)
		{
			wstring html(wHtml);
			pUser->ShowHTML(L"pvpevent_agotado.htm", html.c_str(), 0);
		}

		pUser->SendSystemMessage(L"Ya no queda lugar para continuar registrando.");

		unguard;
		return true;
	}

	pUser->SendSystemMessage(L"Ya te inscribi en el evento. Muchas Suerte!");

	RequestSavePvPEventUserVars(pUser);

	const WCHAR* wHtml = g_HtmlCache.Get(L"pvpevent_anotado.htm");
	if(wHtml)
	{
		wstring html(wHtml);

		html = Utils::ReplaceString(html, L"<?playername?>", pUser->pSD->wszName, true);
		html = Utils::ReplaceString(html, L"<?maxPlayers?>", g_PvPEvents.maxPlayers, true);
		html = Utils::ReplaceString(html, L"<?registeredPlayers?>", registeredAfter, true);

		if(g_PvPEvents.TorneoCategoria == 0)
			html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Amateur", true);
		else if(g_PvPEvents.TorneoCategoria == 1)
			html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Segunda", true);
		else if(g_PvPEvents.TorneoCategoria == 2)
			html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Primer", true);
		else if(g_PvPEvents.TorneoCategoria == 3)
			html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Master", true);
		else if(g_PvPEvents.TorneoCategoria == 30)
			html = Utils::ReplaceString(html, L"<?CategoryTorneo?>", L"Todos", true);

		html = Utils::ReplaceString(html, L"<?InscripcionTorneoCount?>", g_PvPEvents.inscripcionItemCount, true);
		html = Utils::ReplaceString(html, L"<?InscripcionTorneoName?>", g_PvPEvents.inscripcionItemName, true);
		html = Utils::ReplaceString(html, L"<?InscripcionTorneoIcon?>", g_PvPEvents.inscripcionItemIcon, true);

		html = Utils::ReplaceString(html, L"<?PremioTorneoCount?>", g_PvPEvents.premioItemCount, true);
		html = Utils::ReplaceString(html, L"<?PremioTorneoName?>", g_PvPEvents.premioItemName, true);
		html = Utils::ReplaceString(html, L"<?PremioTorneoIcon?>", g_PvPEvents.premioItemIcon, true);

		pUser->ShowHTML(L"pvpevent_anotado.htm", html.c_str(), 0);
	}

	// IMPORTANTE:
	// Esto va FUERA del lock.
	// Si el cupo se lleno, cierra registro y pasa a generar fixture.
	if(tournamentFull)
	{
		CheckStartWhenFull();
	}

	unguard;
	return true;
}

bool PvPEvents::BuilderCommand::EventManager(User *pUser, wstring wParams)
{
	guard;
		wstringstream paramStream(wParams);
		int team = 0, x = 0, y = 0, z = 0;
		if(paramStream >> team >> x >> y >> z)
		{
			User *pTarget = User::GetUserBySID(&pUser->targetId);
			if(pTarget->ValidUser())
			{
				pTarget->pED->inEventPvp = team;
				pTarget->SetUserInfoChanged();
				pTarget->SetCharInfoChanged();

				if (team != 0)
					PlayerAction::OnTeleportToLocation(pTarget, (int)x, (int)y, (int)z, false);
			}
			else
				pUser->SendSystemMessage(L"El target no es User*");
		}
		else
			pUser->SendSystemMessage(L"//ep [team 0/1/2] [locX] [locY] [locZ]");
	unguard;
	return true;
}

void PvPEvents::ValidateTerritory(User* pUser)
{
	guard;

	if(pUser->ValidUser())
	{
		TerritoryData& td = pUser->pSD->pExData->territoryData;
		//BlockItems zone
		if(pUser->pED->inZoneCustomEventPvp)
		{
			if(td.territoryId[TORNEO_PVP_ZONE] == 0)
			{
				pUser->pED->inZoneCustomEventPvp = false;
			}
		}else
		{
			if(td.territoryId[TORNEO_PVP_ZONE])
			{
				pUser->pED->inZoneCustomEventPvp = true;
				//check items
				CTorneoPvPTerritory *pTerritory = g_TerritoryChecker.GetTerritory(td.territoryId[TORNEO_PVP_ZONE])->SafeCastTorneoPvP();
				if(pTerritory)
				{
					if(!pTerritory->CanEnterLevel(pUser->pSD->nLevel))
					{
						IVector ipos(pTerritory->GetKickOutLocation());
						pUser->SendSystemMessage(L"No tienes el nivel para ingresar a esta zona!");
						PlayerAction::OnTeleportToLocation(pUser, ipos.x, ipos.y, ipos.z, false);
					}

					if(!pTerritory->CanEnterClase(pUser->pSD->nClass))
					{
						IVector ipos(pTerritory->GetKickOutLocation());
						pUser->SendSystemMessage(L"Tu clase no puede ingresar a esta zona!");
						PlayerAction::OnTeleportToLocation(pUser, ipos.x, ipos.y, ipos.z, false);
					}

					if (!pUser->pED->inEventPvp && !pUser->pSD->nBuilder)
					{
						IVector ipos(pTerritory->GetKickOutLocation());
						pUser->SendSystemMessage(L"No puedes ingresar a la zona de arena!");
						PlayerAction::OnTeleportToLocation(pUser, ipos.x, ipos.y, ipos.z, false);
					}
				}
			}
		}
	}


/*

	if(pUser->ValidUser())
	{
		TerritoryData& td = pUser->pSD->pExData->territoryData;
		//BlockItems zone
		if(pUser->pSD->nInBlockItemsZone || pUser->pED->inZoneCustomEventPvp)
		{
			//pUser->SendSystemMessage(L"estas adentro");
			if(td.territoryId[EVENT_PVP_ZONE] == 0)
			{
				//pUser->SendSystemMessage(L"salisto 0");
				pUser->pSD->nInBlockItemsZone = 0;
				//pUser->pED->inZoneCustomEventPvp = false;
			}
			else
			{
				CEventPvPTerritory *pTerritory = g_TerritoryChecker.GetTerritory(td.territoryId[EVENT_PVP_ZONE])->SafeCastEventPvP();
				if(pTerritory)
				{
					for(int n=0;n<18;n++)
					{
						int nItemIndex = pUser->pSD->nEquipment[n];
						if(nItemIndex > 0)
						{
							CSharedItemData *pSID = CSharedItemData::FromIndex(nItemIndex);
							if(pSID)
							{
								if(CItemInfo *pWI = pSID->GetItemInfo())
								{
									if(pTerritory->IsBlocked(pWI->nCrystalType) && pTerritory->ItemsEscluidos(pSID->nItemID))
									{
										pUser->UnEquipItem(n);
									}
									else if(pTerritory->CanUseEnchant(pSID->nEnchantLevel))
									{
										pUser->UnEquipItem(n);
									}
								}
							}
						}
					}
				}
			}
		}else
		{
			if(td.territoryId[EVENT_PVP_ZONE])
			{
				//pUser->SendSystemMessage(L"Entraste a zona evento");
				pUser->pSD->nInBlockItemsZone = td.territoryId[EVENT_PVP_ZONE];
				//pUser->pED->inZoneCustomEventPvp = true;
				//check items
				CEventPvPTerritory *pTerritory = g_TerritoryChecker.GetTerritory(td.territoryId[EVENT_PVP_ZONE])->SafeCastEventPvP();
				if(pTerritory)
				{
					if(!pTerritory->CanEnterLevel(pUser->pSD->nLevel))
					{
						IVector ipos(pTerritory->GetKickOutLocation());
						pUser->SendSystemMessage(L"No tienes el nivel para ingresar a esta zona!");
						PlayerAction::OnTeleportToLocation(pUser, ipos.x, ipos.y, ipos.z, false);
					}

					if(!pTerritory->CanEnterClase(pUser->pSD->nClass))
					{
						IVector ipos(pTerritory->GetKickOutLocation());
						pUser->SendSystemMessage(L"Tu clase no puede ingresar a esta zona!");
						PlayerAction::OnTeleportToLocation(pUser, ipos.x, ipos.y, ipos.z, false);
					}

			//		if (!pUser->pED->inEventPvp && !pUser->pSD->nBuilder)
			//		{
			//			IVector ipos(pTerritory->GetKickOutLocation());
			//			pUser->SendSystemMessage(L"No puedes ingresar a la zona de arena!");
			//			PlayerAction::OnTeleportToLocation(pUser, ipos.x, ipos.y, ipos.z, false);
			//		}

					for(int n=0;n<18;n++)
					{
						int nItemIndex = pUser->pSD->nEquipment[n];
						if(nItemIndex > 0)
						{
							CSharedItemData *pSID = CSharedItemData::FromIndex(nItemIndex);
							if(pSID)
							{
								if(CItemInfo *pWI = pSID->GetItemInfo())
								{
									if(pTerritory->IsBlocked(pWI->nCrystalType) && pTerritory->ItemsEscluidos(pSID->nItemID))
									{
										pUser->UnEquipItem(n);
									}
									else if(pTerritory->ItemsBlocqueados(pSID->nItemID))
									{
										pUser->UnEquipItem(n);
									}
									else if(pTerritory->CanUseEnchant(pSID->nEnchantLevel))
									{
										pUser->UnEquipItem(n);
									}

								}
							}
						}
					}

					if(pUser->ValidUser())
					{
						if(pUser->pSD->pExData->hair[0] != -1)
						{
							CItemSP itemsp;
							CItem::FindItemSp(itemsp, pUser->pSD->pExData->hair[0]);
							if(CItem* pItem = itemsp.get())
							{
								if(pItem->IsValidItem())
								{
									if(pTerritory->ItemsBlocqueados(pItem->pSID->nItemID))
									{
										PlayerAction::UnequipItem(pUser, 18);
									}
								}
							}
						}

						if(pUser->pSD->pExData->hair[1] != -1)
						{
							CItemSP itemsp;
							CItem::FindItemSp(itemsp, pUser->pSD->pExData->hair[1]);
							if(CItem* pItem = itemsp.get())
							{
								if(pItem->IsValidItem())
								{
									if(pTerritory->ItemsBlocqueados(pItem->pSID->nItemID))
									{
										PlayerAction::UnequipItem(pUser, 19);
									}
								}
							}
						}

						if(pUser->pSD->nEquipment[16] != -1)
						{
							CItemSP itemsp;
							CItem::FindItemSp(itemsp, pUser->pSD->nEquipment[16]);
							if(CItem* pItem = itemsp.get())
							{
								if(pItem->IsValidItem())
								{
									if(pTerritory->ItemsBlocqueados(pItem->pSID->nItemID))
									{
										PlayerAction::UnequipItem(pUser, 16);
									}
								}
							}
						}
					}

				}
			}
		}
	}

	*/

	unguard;
}
