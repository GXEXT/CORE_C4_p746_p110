#pragma once
#include "TerritoryEx.h"

struct GXNickNameZoneCache;


class CTerritoryChecker
{
	protected:
		CRITICAL_SECTION clanUsersLock;
		CRITICAL_SECTION TerritoryLock;
		CRITICAL_SECTION PvPZoneUsersLock;
		CRITICAL_SECTION m_usersLock;
	private:
		inline void Lock() { EnterCriticalSection(&clanUsersLock); }
		inline void Unlock() { LeaveCriticalSection(&clanUsersLock); }

		inline void LockPvPZone() { EnterCriticalSection(&PvPZoneUsersLock); }
		inline void UnlockPvPZone() { LeaveCriticalSection(&PvPZoneUsersLock); }

		inline void LockTerritory() { EnterCriticalSection(&TerritoryLock); }
		inline void UnlockTerritory() { LeaveCriticalSection(&TerritoryLock); }
		// Static territories loaded from TerritoryData.txt.
		map<int, CTerritoryEx*> mData;

		// Runtime territories created by raid/event logic. They are deliberately
		// kept outside mData so a TerritoryData.txt reload cannot remove them.
		map<int, CTerritoryEx*> mDynamicData;

		CTerritoryEx* FindTerritoryNoLock(int ID);
		void DeleteDynamicTerritoryNoLock(int ID);
		void SetDynamicTerritoryNoLock(int ID, CTerritoryEx *pTerritory);

public:
	CTerritoryChecker();
	~CTerritoryChecker();
	void Initialize();
	void ReadData(string sFile);
	void GetTerritories(CCreature *pCreature, TerritoryData& td);
	int IsInTerritory(CCreature *pCreature, TerritoryType type);
	int IsInTerritory(FVector& Pos, TerritoryType type);
	void ValidateRideTerritory(CCreature *pCreature);
	CTerritoryEx* GetTerritory(int ID);
	bool CopyNickNameChangeZone(UINT territoryId, GXNickNameZoneCache& output);
	void AddZonePvP(int npcId, int x, int y, int z);
	void DeleteZonePvP(int npcId);

	void AddZonePvP2(int npcId, int x, int y, int z);
	void DeleteZonePvP2(int npcId);

	std::map<int, int> clanUserCountsMap;

	map<UINT, User*> m_users;

	std::map<UINT, User*> UsersInZonePvPMap;
	void AddUserPvPZone(User *pUser);
	void DelUserPvPZone(User *pUser);
	void AutoAttackPvPZone(User *pUser);


	std::map<UINT, int> m_OptimizationZoneUserMap;

	COptimizationTerritory* GetOptimizationTerritory(User *pUser, int *pTerritoryId);
	void ValidateOptimizationTerritory(User *pUser);
	void SendOptimizationTerritory(User *pUser, COptimizationTerritory *pTerritory);
	void SendDefaultOptimizationTerritory(User *pUser);


	int ClanIdMaxCounts;
	void updateClanUserCount(int clanId, int count);
	int getClanWithMaxUsers();
	int getClanUserCount(int clanId);
	void setClanUserCountTittle(User* pUser);
	void Res(User* pUser);
	void Die(User* pUser);


	inline void LockTerritoryHwidUsers() { EnterCriticalSection(&m_usersLock); }
	inline void UnlockTerritoryHwidUsers() { LeaveCriticalSection(&m_usersLock); }

};

extern CTerritoryChecker g_TerritoryChecker;