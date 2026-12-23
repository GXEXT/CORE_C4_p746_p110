#ifndef __CLAN_TOURNAMENT_H__
#define __CLAN_TOURNAMENT_H__
#pragma once

#include "StdAfx.h"
#include <vector>
#include <map>
#include <set>
#include <string>
#include <time.h>

class User;
class CCreature;
class CSkillInfo;

// Serializa la comprobacion y reserva de todos los eventos de combate que
// comparten jugadores. Los lectores de estado siguen siendo lock-free.
extern CSLock g_CombatEventStartLock;

enum ClanTournamentState
{
	ClanTournamentStateNone = 0,
	ClanTournamentStateRegistration = 1,
	ClanTournamentStateFixture = 2,
	ClanTournamentStateBetweenMatches = 3,
	ClanTournamentStatePrepare = 4,
	ClanTournamentStateFight = 5,
	ClanTournamentStateFinishMatch = 6
};

enum ClanTournamentMatchType
{
	ClanTournamentMatchNone = 0,
	ClanTournamentMatchNormal = 1,
	ClanTournamentMatchSemiFinal = 2,
	ClanTournamentMatchThirdPlace = 3,
	ClanTournamentMatchFinal = 4
};

struct ClanTournamentLoc
{
	INT32 x;
	INT32 y;
	INT32 z;

	ClanTournamentLoc() : x(0), y(0), z(0) {}
};

struct ClanTournamentScheduleTime
{
	INT32 hour;
	INT32 minute;

	ClanTournamentScheduleTime() : hour(0), minute(0) {}
};

struct ClanTournamentClan
{
	INT32 clanId;
	std::wstring clanName;
	INT32 leaderCharId;
	std::wstring leaderName;
	INT32 position;
	INT32 round;
	INT32 place;
	BOOL eliminated;
	BOOL semifinalLoser;
	BOOL entryPaid;
	std::vector<INT32> participants;

	ClanTournamentClan()
		: clanId(0), leaderCharId(0), position(0), round(1), place(0),
		  eliminated(FALSE), semifinalLoser(FALSE), entryPaid(FALSE)
	{
	}
};

struct ClanTournamentRankInfo
{
	std::wstring clanName;
	INT32 points;

	ClanTournamentRankInfo() : points(0) {}
};

struct ClanTournamentRankRow
{
	INT32 clanId;
	std::wstring clanName;
	INT32 points;

	ClanTournamentRankRow() : clanId(0), points(0) {}
};

class ClanTournament
{
	CSLock m_Lock;

	BOOL m_enabled;
	BOOL m_registrationOpen;
	BOOL m_showAnnouncements;
	BOOL m_startWhenFull;
	BOOL m_refundEntryOnCancel;

	volatile ClanTournamentState m_state;
	time_t m_stateTime;

	INT32 m_registerTime;
	INT32 m_fixtureTime;
	INT32 m_betweenMatchesTime;
	INT32 m_countDownTime;
	INT32 m_fightTime;
	INT32 m_allDeadConfirmTime;
	INT32 m_finishDelay;

	INT32 m_minClans;
	INT32 m_maxClans;
	INT32 m_minClanLevel;
	INT32 m_minMembersPerClan;

	INT32 m_waitingZoneId;
	INT32 m_arenaZoneId;

	ClanTournamentLoc m_returnPos;
	ClanTournamentLoc m_team1Pos;
	ClanTournamentLoc m_team2Pos;
	ClanTournamentLoc m_buffer1Pos;
	ClanTournamentLoc m_buffer2Pos;

	INT32 m_formationColumns;
	INT32 m_formationSpacingX;
	INT32 m_formationSpacingY;
	INT32 m_team1RowDirection;
	INT32 m_team2RowDirection;

	INT32 m_bufferNpcClassId;
	UINT m_buffer1ServerId;
	UINT m_buffer2ServerId;

	INT32 m_entryItemId;
	INT32 m_entryItemCount;
	std::wstring m_entryItemName;
	std::wstring m_entryItemIcon;

	INT32 m_prize1ItemId;
	INT32 m_prize1ItemCount;
	INT32 m_prize2ItemId;
	INT32 m_prize2ItemCount;
	INT32 m_prize3ItemId;
	INT32 m_prize3ItemCount;
	INT32 m_prize4ItemId;
	INT32 m_prize4ItemCount;
	INT32 m_participationItemId;
	INT32 m_participationItemCount;
	std::wstring m_prizeItemName;
	std::wstring m_prizeItemIcon;

	BOOL m_rankEnabled;
	INT32 m_rankTopCount;
	INT32 m_rankPointsFirst;
	INT32 m_rankPointsSecond;
	INT32 m_rankPointsThird;
	INT32 m_rankPointsFourth;
	INT32 m_rankPointsParticipation;
	std::wstring m_rankFile;
	std::wstring m_rankHtml;
	std::wstring m_rankPlaceholder;
	std::map<INT32, ClanTournamentRankInfo> m_rankPoints;

	std::wstring m_boardHtml;
	std::wstring m_fixtureHtml;
	std::wstring m_fixturePlaceholder;

	BOOL m_scheduleEnabled;
	BOOL m_scheduleDayFlag[7];
	std::vector<ClanTournamentScheduleTime> m_scheduleTimes;
	INT32 m_lastScheduleYear;
	INT32 m_lastScheduleYDay;
	INT32 m_lastScheduleMinuteOfDay;

	std::wstring m_msgRegistrationOpen;
	std::wstring m_msgRegistrationClose;
	std::wstring m_msgRegistrationRemind;
	std::wstring m_msgNotEnoughClans;
	std::wstring m_msgFixtureReady;
	std::wstring m_msgNextFight;
	std::wstring m_msgCountdown;
	std::wstring m_msgFight;
	std::wstring m_msgWinner;
	std::wstring m_msgWalkover;
	std::wstring m_msgBothAbsent;
	std::wstring m_msgFreePass;
	std::wstring m_msgChampion;
	std::wstring m_msgEnd;

	std::vector<ClanTournamentClan> m_registeredClans;
	std::vector<ClanTournamentClan> m_clans;
	std::vector<INT32> m_thirdPlaceClans;

	INT32 m_round;
	INT32 m_initialByesRemaining;
	INT32 m_semiFinalRound;
	INT32 m_currentClan1Id;
	INT32 m_currentClan2Id;
	std::wstring m_currentClan1Name;
	std::wstring m_currentClan2Name;
	ClanTournamentMatchType m_currentMatchType;
	UINT m_currentMatchId;
	UINT m_nextMatchId;
	std::vector<INT32> m_currentTeam1;
	std::vector<INT32> m_currentTeam2;
	std::set<INT32> m_currentDropped;
	// Sobrevive a ResetCurrentMatch para restaurar a quien sigue offline.
	std::map<INT32, ClanTournamentLoc> m_pendingCleanup;
	time_t m_team1AllDeadSince;
	time_t m_team2AllDeadSince;
	BOOL m_matchResolved;
	BOOL m_finishTournamentPending;
	BOOL m_thirdPlaceDone;
	BOOL m_finalDone;
	BOOL m_prizesDelivered;
	BOOL m_participationDelivered;
	BOOL m_rankDelivered;
	INT32 m_lastFreePassClanId;

	INT32 m_place1ClanId;
	INT32 m_place2ClanId;
	INT32 m_place3ClanId;
	INT32 m_place4ClanId;
	std::wstring m_place1Name;
	std::wstring m_place2Name;
	std::wstring m_place3Name;
	std::wstring m_place4Name;

	void ResetTournament(BOOL clearRegistration, BOOL refundEntries);
	void ResetCurrentMatch();
	void CleanupCurrentMatch();
	void CleanupParticipant(INT32 charId);
	BOOL RestoreParticipantState(User* pUser, const ClanTournamentLoc& returnPos);
	void KillBufferNpcs();
	void SpawnBufferNpcs();

	void LoadSchedule();
	void ParseScheduleTimes(const std::wstring& value, INT32 fallbackMinute);
	void CheckSchedule(time_t currentTime);
	BOOL IsScheduleDayEnabled(INT32 day) const;

	BOOL ValidateConfiguration(User* pUser, BOOL showMessage);
	INT32 GetClanTournamentZoneId(User* pUser);
	BOOL IsUserInConfiguredZone(User* pUser, INT32 configuredZoneId);
	BOOL IsEligibleWaitingMember(User* pUser, INT32 clanId);
	void CollectClanMembers(INT32 clanId, std::vector<INT32>& members);
	void AddParticipantsToClan(INT32 clanId, const std::vector<INT32>& members);
	BOOL EnsureChampionEligibility(INT32 clanId);
	void TeleportTeam(std::vector<INT32>& members, INT32 clanId, INT32 side, const ClanTournamentLoc& pos);
	void UnlockCurrentTeams();

	INT32 FindRegisteredClanIndex(INT32 clanId) const;
	INT32 FindClanIndex(INT32 clanId) const;
	ClanTournamentClan* GetClan(INT32 clanId);
	const ClanTournamentClan* GetClanConst(INT32 clanId) const;
	void GenerateFixture();
	void CollectActiveIndexes(INT32 round, std::vector<INT32>& indexes) const;
	INT32 CountActiveInRound(INT32 round) const;
	INT32 CountTotalActive() const;
	BOOL GetSingleActiveClan(INT32& clanId) const;
	void SetClanEliminated(INT32 clanId, BOOL eliminated);
	void SetClanRound(INT32 clanId, INT32 round);
	void SetClanPlace(INT32 clanId, INT32 place);
	void AddSemiFinalLoser(INT32 clanId);
	void PassFreeClan(std::vector<INT32>& activeIndexes);
	void HandleNextMatch();
	BOOL StartMatchByIndexes(INT32 index1, INT32 index2, ClanTournamentMatchType matchType);
	BOOL StartMatch(INT32 clan1Id, INT32 clan2Id, ClanTournamentMatchType matchType);
	void ResolveCurrentMatch(INT32 winnerClanId, INT32 loserClanId, BOOL announceWinner);
	void ResolveBothAbsent();
	void ResolveByStatus();
	void FinishTournament();

	BOOL IsParticipantAlive(INT32 charId, INT32 clanId, INT32 side);
	INT32 CountAlive(const std::vector<INT32>& members, INT32 clanId, INT32 side);
	double SumAliveHP(const std::vector<INT32>& members, INT32 clanId, INT32 side);
	INT32 EvaluateWinner(time_t currentTime);

	void GiveClanPrize(INT32 clanId, INT32 place);
	void GiveConfiguredPrizes();
	void GiveParticipationPrize();
	void GiveRankPoints();
	void AddRankPoints(INT32 clanId, const std::wstring& clanName, INT32 points, const WCHAR* reason);
	void LoadRankPoints();
	void SaveRankPoints();

	void SendAnnouncement(const std::wstring& message, BOOL global);
	void SendMatchAnnouncement(const std::wstring& message);
	std::wstring ReplaceClanTokens(std::wstring message) const;
	std::wstring GetStateName() const;
	void ShowBoard(User* pUser);
	void ShowFixture(User* pUser, INT32 page);
	void ShowRanking(User* pUser, INT32 page);

	BOOL ChargeEntry(User* pLeader);
	void RefundEntry(ClanTournamentClan& clan);
	void RefundAllEntries();

	void OpenRegistration(BOOL manualStart, User* pAdmin);
	void CloseRegistration(User* pAdmin);
	void CancelTournament(BOOL announceCancel);

public:
	ClanTournament();

	void Init();
	void LoadINI();
	void TimerExpired();
	bool Bypass(User* pUser, std::wstring bypass);
	void ValidateTerritory(User* pUser);
	void OnEnterWorld(User* pUser);
	void OnLeaveWorld(User* pUser);
	bool ExecuteResurrection(CCreature* pTarget, CCreature* pSource, INT32 percent);

	bool CanAttack(User* pAttacker, User* pTarget);
	bool CanTarget(User* pUser, User* pTarget) const;
	bool CanUseSkill(User* pUser, User* pTarget, CSkillInfo* pSkillInfo = NULL);
	bool CanApplySkill(CCreature* pSource, CCreature* pTarget, CSkillInfo* pSkillInfo);
	bool AreOpponents(User* pUser, User* pOther);
	bool CanTeleport(User* pUser, INT32 destinationZoneId) const;
	bool CanUseEventBuffer(User* pUser, UINT npcObjectId) const;
	INT32 GetZoneIdAt(INT32 x, INT32 y, INT32 z) const;
	bool IsActive() const;
	bool IsUserParticipant(User* pUser) const;

	static bool AdminCommand(User* pUser, std::wstring params);
};

extern ClanTournament g_ClanTournament;

#endif
