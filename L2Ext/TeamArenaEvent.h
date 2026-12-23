#ifndef __TEAM_ARENA_EVENT_H__
#define __TEAM_ARENA_EVENT_H__
#pragma once

#include "StdAfx.h"
#include <vector>
#include <string>
#include <time.h>

class User;
class CCreature;

struct ScheduleInfo
{
	BOOL enabled;
	BOOL dayFlag[7];
	INT32 startHour;
	INT32 startMinute;
	INT32 endHour;
	INT32 endMinute;

	ScheduleInfo()
	{
		enabled = FALSE;
		memset(dayFlag, 0, sizeof(dayFlag));
		startHour = 0;
		startMinute = 0;
		endHour = 0;
		endMinute = 0;
	}
};

class TeamArenaEvent
{
public:
	struct Loc
	{
		INT32 x;
		INT32 y;
		INT32 z;

		Loc();
	};

	struct TeamMember
	{
		INT32 charId;
		std::wstring name;
		std::wstring hwid;

		TeamMember();
	};

	struct TeamData
	{
		UINT teamId;
		INT32 leaderId;
		std::wstring leaderName;
		INT32 modeSize;					// 1..9
		std::vector<TeamMember> members;
		BOOL inMatch;
		UINT matchId;
		time_t registerTime;

		TeamData();
	};

class ArenaData
{
public:
	INT32 arenaIndex;
	INT32 arenaId;

	Loc team1Pos;
	Loc team2Pos;

	Loc buffer1Pos;
	Loc buffer2Pos;

	UINT buffer1ServerId;
	UINT buffer2ServerId;

	BOOL inUse;
	UINT matchId;

	ArenaData()
	{
		arenaIndex = 0;
		arenaId = 0;

		buffer1ServerId = 0;
		buffer2ServerId = 0;

		inUse = FALSE;
		matchId = 0;
	}
};

	enum MatchState
	{
		MS_NONE = 0,
		MS_PREPARE = 1,
		MS_FIGHT = 2
	};

	struct MatchData
	{
		UINT matchId;
		UINT arenaId;
		UINT team1Id;
		UINT team2Id;
		INT32 modeSize;
		MatchState state;
		time_t stateTime;
		time_t team1AllDeadSince;
		time_t team2AllDeadSince;
		INT32 winner; // 0 none, 1 team1, 2 team2, 3 draw

		INT32 lastPrepareAnnounceSecond;

		MatchData();
	};

private:
	CSLock m_Lock;

	BOOL m_enabled;
	BOOL m_registrationOpen;
	BOOL m_hwidCheck;
	BOOL m_entryPerMember;
	BOOL m_AnnounceGeneral;

	INT32 m_prepareTime;
	INT32 m_fightTime;
	INT32 m_deadConfirmTime;

	INT32 m_entryItemId;
	INT32 m_entryItemCount;

	INT32 m_rewardItemId;
	INT32 m_rewardItemCount;

	INT32 m_rewardTieItemId;
	INT32 m_rewardTieItemCount;

	UINT m_nextTeamId;
	UINT m_nextMatchId;

	BOOL m_registrationOpenDefault;

	Loc m_returnPos;

	std::vector<INT32> m_allowedModes;
	std::vector<TeamData> m_teams;
	std::vector<ArenaData> m_arenas;
	std::vector<MatchData> m_matches;
	volatile BOOL m_hasActiveMatches;

	std::wstring m_msgQueue;
	std::wstring m_msgStart;
	std::wstring m_msgFight;
	std::wstring m_msgWin;
	std::wstring m_msgDraw;
	std::wstring m_msgOpen;
	std::wstring m_msgClosed;

public:
	TeamArenaEvent();

	void Init();
	void LoadINI();
	void TimerExpired();

	bool Bypass(User* pUser, std::wstring wBypass);

	bool Register(User* pUser, INT32 modeSize);
	bool Unregister(User* pUser);

	void OnDie(User* pUser, CCreature* pEnemy);
	void OnResurrect(CCreature* pUser);
	void ValidateTerritory(User* pUser);

	bool CanAttack(User* pAttacker, User* pTarget);
	bool CanTarget(User* pUser, User* pTarget);
	bool CanUseSkill(User* pUser, User* pTarget);


	std::vector<ScheduleInfo> m_schedules;

	void LoadSchedules();
	BOOL IsRegistrationTime();

	void BroadcastMatch(UINT matchId, const char* format, ...);

	void DecoratePartyEventHtml(std::wstring& html);


	INT32 m_bufferNpcClassId;

	void SpawnArenaBuffers(ArenaData& arena);
	void DespawnArenaBuffers(ArenaData& arena);
	BOOL IsValidLoc(const Loc& loc);

	void SendPrepareCountdown(MatchData& match, INT32 diff);

	bool GetMatchInFight(User* pAttacker, User* pTarget);
	bool IsActive();
	bool IsUserRegisteredOrActive(INT32 charId);

private:
	void LoadModes();
	void LoadReturnPos();
	void LoadArenas();
	void LoadPos(const WCHAR* section, const WCHAR* key, Loc& out);

	bool IsModeAllowed(INT32 modeSize);
	bool IsTeamArenaZone(INT32 zoneId);

	User* GetUserByCharId(INT32 charId);

	INT32 GetTeamIndexById(UINT teamId);
	INT32 GetArenaIndexById(UINT arenaId);
	INT32 GetMatchIndexById(UINT matchId);

	TeamData* GetTeamById(UINT teamId);
	ArenaData* GetArenaById(UINT arenaId);
	MatchData* GetMatchById(UINT matchId);

	void ShowStatus(User* pUser);
	UINT GetQueuedTeamsCount();
	INT32 GetRegisteredUsersCount(INT32 mode, BOOL onlyQueued);
	INT32 GetRegisteredTeamsCount(INT32 mode, BOOL onlyQueued);


	void SendMessageToLeader(const TeamData& team, const WCHAR* wMsg);
	void SendMessageToTeam(const TeamData& team, const WCHAR* wMsg);
	void BroadcastArenaMessage(const ArenaData& arena, const WCHAR* wAnnounce);

	bool IsUserAlreadyRegistered(INT32 charId);
	TeamData* GetTeamByMember(INT32 charId);

	bool BuildTeamFromUser(User* pUser, INT32 modeSize, TeamData& outTeam);
	bool ValidateTeamForQueue(const TeamData& team);
	bool ValidateTeamForStart(TeamData& team);
	bool ChargeEntry(TeamData& team);
	void RefundEntry(TeamData& team);
	void RewardTeam(const TeamData& team);
	void RewardTeamTie(const TeamData& team);

	void CleanupInvalidQueuedTeams();

	ArenaData* GetFreeArena();
	TeamData* GetFirstQueuedTeam(INT32 modeSize, UINT excludeTeamId);
	void TryStartMatches();
	std::wstring GetTeamMembersList(const TeamData& team);
	bool StartMatch(ArenaData& arena, TeamData& team1, TeamData& team2);

	void TeleportTeam(TeamData& team, const Loc& pos, UINT matchId, UINT teamId, INT32 side, INT32 modeSize, INT32 zoneId);
	void ProcessMatches();
	void UnlockTeam(TeamData& team);

	void RefreshAliveState(TeamData& team, UINT matchId, INT32 zoneId);
	bool IsUserAliveInMatch(User* pUser, UINT matchId, INT32 zoneId);
	INT32 CountAliveMembers(const TeamData& team);
	INT32 EvaluateWinner(MatchData& match, TeamData& team1, TeamData& team2, time_t currentTime);

	void FinishMatch(UINT matchId, INT32 winner);
	void TeleportTeamOut(const TeamData& team);
	void ClearTeamUsers(const TeamData& team);
	void ForceRemoveBrokenMatch(UINT matchId);

	void RemoveTeamById(UINT teamId);
	void RemoveMatchById(UINT matchId);

	// ========= ADAPTAR A TU CORE =========
	bool IsPartyLeader(User* pUser);
	bool GetPartyMembers(User* pLeader, std::vector<User*>& members);
	// =====================================
};

extern TeamArenaEvent g_TeamArenaEvent;

#endif
