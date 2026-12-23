#pragma once
#include "DoorGeo.h"

class User;

struct DoorInfo
{
	UINT objectId;	//static object id
	CDoorGeo doorGeo;
	CDoor *pObject;
	DoorInfo() : pObject(0), objectId(0) {};
};

// Publishes a per-user DoorData fast-cache to the current L2Server worker.
// Nested scopes are supported: the previous worker context is restored on exit.
class CDoorFastBypassScope
{
	UINT m_ThreadIndex;
	BOOL m_HasThreadSlot;
	BOOL m_PreviousActive;
	LONG m_PreviousGeneration;
	double m_PreviousOriginX;
	double m_PreviousOriginY;
	double m_PreviousOriginZ;
	double m_PreviousSafeRadiusSq;

	CDoorFastBypassScope(const CDoorFastBypassScope&);
	CDoorFastBypassScope& operator=(const CDoorFastBypassScope&);

public:
	explicit CDoorFastBypassScope(User *pUser);
	~CDoorFastBypassScope();

	bool CanSkip(const FVector& position) const;
};

class CDoorData
{
	BOOL m_Enabled;
	BOOL m_FastCacheEnabled;
	vector<DoorInfo*> m_Doors;
	double m_SearchRange;
	double m_MissingHpPercent;
	double m_BlockRideRange;
	double m_FastCacheSafetyMargin;
	BOOL m_AffectCloseCombat;
	BOOL m_Disable2ndSkillGeoCheck;
	volatile LONG m_Generation;
	CRITICAL_SECTION m_DataLock;

	inline void LockData() { EnterCriticalSection(&m_DataLock); }
	inline void UnlockData() { LeaveCriticalSection(&m_DataLock); }
	void LoadData();
public:
	CDoorData();
	~CDoorData();

	void Init();
	void GatherNearestDoors(FVector l1, vector<DoorInfo*>& doors, double range);
	bool BuildFastCache(const FVector& position, double& safeRadiusSq, LONG& generation);
	bool CanSee(FVector l1, FVector l2);
	static bool OnGeoCanSee(PVOID pInstance, FVector pos1, FVector pos2);
	static bool ReturnTrue();
	bool IsIntersection(FVector l1, FVector l2, FVector b1, FVector b2);
	inline BOOL IsEnabled() { return m_Enabled; };
	inline BOOL IsFastCacheEnabled() { return m_FastCacheEnabled; };
	inline BOOL IsAffectCloseCombat() { return m_AffectCloseCombat; };
	inline double GetBlockRideRange() { return m_BlockRideRange; };
	inline double GetRequiredCacheRange()
	{
		return (m_SearchRange > m_BlockRideRange) ? m_SearchRange : m_BlockRideRange;
	};
	inline LONG GetGeneration()
	{
		return InterlockedCompareExchange(&m_Generation, 0, 0);
	};
};

extern CDoorData g_DoorData;
