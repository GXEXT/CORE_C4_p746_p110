#include "stdafx.h"
#include "DoorData.h"
#include "User.h"
#include <limits.h>

CDoorData g_DoorData;

extern BOOL g_DoorInActionTarget[16];

struct GXDoorFastThreadContext
{
	BOOL active;
	LONG generation;
	double originX;
	double originY;
	double originZ;
	double safeRadiusSq;
};

static GXDoorFastThreadContext g_DoorFastThreadContext[16] = { 0 };

static bool GX_DoorFastThreadCanSkip(UINT threadIndex, const FVector& position)
{
	if(threadIndex >= 16)
		return false;

	const GXDoorFastThreadContext& context = g_DoorFastThreadContext[threadIndex];

	if(!context.active || context.safeRadiusSq <= 0.0)
		return false;

	if(context.generation != g_DoorData.GetGeneration())
		return false;

	const double dx = position.x - context.originX;
	const double dy = position.y - context.originY;
	const double dz = position.z - context.originZ;
	const double distanceSq = (dx * dx) + (dy * dy) + (dz * dz);

	return distanceSq < context.safeRadiusSq;
}

CDoorFastBypassScope::CDoorFastBypassScope(User *pUser)
	: m_ThreadIndex(GetThreadIndex()),
	  m_HasThreadSlot(FALSE),
	  m_PreviousActive(FALSE),
	  m_PreviousGeneration(0),
	  m_PreviousOriginX(0.0),
	  m_PreviousOriginY(0.0),
	  m_PreviousOriginZ(0.0),
	  m_PreviousSafeRadiusSq(0.0)
{
	if(m_ThreadIndex < 16)
	{
		m_HasThreadSlot = TRUE;

		GXDoorFastThreadContext& context = g_DoorFastThreadContext[m_ThreadIndex];

		m_PreviousActive = context.active;
		m_PreviousGeneration = context.generation;
		m_PreviousOriginX = context.originX;
		m_PreviousOriginY = context.originY;
		m_PreviousOriginZ = context.originZ;
		m_PreviousSafeRadiusSq = context.safeRadiusSq;

		// A nested action must never inherit the outer user's cache by accident.
		context.active = FALSE;
		context.generation = 0;
		context.originX = 0.0;
		context.originY = 0.0;
		context.originZ = 0.0;
		context.safeRadiusSq = 0.0;

		if(pUser && pUser->ValidUser())
		{
			GXDoorFastCache cache;

			if(pUser->GetDoorFastCache(cache) &&
			   cache.valid &&
			   cache.safeRadiusSq > 0.0 &&
			   cache.generation == g_DoorData.GetGeneration())
			{
				context.active = TRUE;
				context.generation = cache.generation;
				context.originX = cache.originX;
				context.originY = cache.originY;
				context.originZ = cache.originZ;
				context.safeRadiusSq = cache.safeRadiusSq;
			}
		}
	}
}

CDoorFastBypassScope::~CDoorFastBypassScope()
{
	if(m_HasThreadSlot && m_ThreadIndex < 16)
	{
		GXDoorFastThreadContext& context = g_DoorFastThreadContext[m_ThreadIndex];

		context.active = m_PreviousActive;
		context.generation = m_PreviousGeneration;
		context.originX = m_PreviousOriginX;
		context.originY = m_PreviousOriginY;
		context.originZ = m_PreviousOriginZ;
		context.safeRadiusSq = m_PreviousSafeRadiusSq;
	}
}

bool CDoorFastBypassScope::CanSkip(const FVector& position) const
{
	if(!m_HasThreadSlot)
		return false;

	return GX_DoorFastThreadCanSkip(m_ThreadIndex, position);
}

CDoorData::CDoorData()
	: m_Enabled(FALSE),
	  m_FastCacheEnabled(TRUE),
	  m_SearchRange(1400.0),
	  m_MissingHpPercent(0.0),
	  m_BlockRideRange(0.0),
	  m_FastCacheSafetyMargin(64.0),
	  m_AffectCloseCombat(FALSE),
	  m_Disable2ndSkillGeoCheck(FALSE),
	  m_Generation(0)
{
	InitializeCriticalSection(&m_DataLock);
}

CDoorData::~CDoorData()
{
	DeleteCriticalSection(&m_DataLock);
}

void CDoorData::Init()
{
	// Odd generation means that DoorData is being rebuilt. Existing user caches
	// immediately fall back to the exact DoorData path until publication ends.
	InterlockedIncrement(&m_Generation);

	m_Enabled = FALSE;
	m_SearchRange = 1400.0;
	Sleep(500);
	const TCHAR* section = _T("DoorData");
	BOOL enabled = GetPrivateProfileInt(section, _T("Enabled"), 0, g_ConfigFile);
	m_SearchRange = GetPrivateProfileDouble(section, _T("SearchRange"), 1400.0, g_ConfigFile);
	m_BlockRideRange = GetPrivateProfileDouble(section, _T("BlockRideRange"), 0, g_ConfigFile);
	m_FastCacheEnabled = GetPrivateProfileInt(section, _T("FastCacheEnabled"), 1, g_ConfigFile);
	m_FastCacheSafetyMargin = GetPrivateProfileDouble(section, _T("FastCacheSafetyMargin"), 64.0, g_ConfigFile);
	double value = GetPrivateProfileDouble(section, _T("SeeThroughDoorByHp"), 0.0, g_ConfigFile);
	m_AffectCloseCombat = GetPrivateProfileInt(section, _T("AffectCloseCombat"), 0, g_ConfigFile);
	m_Disable2ndSkillGeoCheck = GetPrivateProfileInt(section, _T("Disable2ndSkillGeoCheck"), 0, g_ConfigFile);

	if(m_SearchRange < 0.0)
		m_SearchRange = 0.0;
	if(m_BlockRideRange < 0.0)
		m_BlockRideRange = 0.0;
	if(m_FastCacheSafetyMargin < 0.0)
		m_FastCacheSafetyMargin = 0.0;

	if(value == 0)
	{
		m_MissingHpPercent = 0;
	}else
	{
		m_MissingHpPercent = 1.0 / value;
	}
	if(enabled)
	{
		LockData();
		m_Doors.clear();	// special memory leak to avoid crash in case if some door info would be in use
		LoadData();
		m_Enabled = enabled;
		UnlockData();

		//CAttackAction::OnStart
		g_HookManager.WriteCall(0x6A1E0D, CDoorData::OnGeoCanSee);
		g_HookManager.WriteCall(0x6B41D0, CDoorData::OnGeoCanSee);
		if(!m_Disable2ndSkillGeoCheck)
		{
			g_HookManager.WriteCall(0x6B7695, CDoorData::OnGeoCanSee);
		}else
		{
			g_HookManager.WriteCall(0x6B7695, CDoorData::ReturnTrue);
		}
		g_HookManager.WriteCall(0x8C1495, CDoorData::OnGeoCanSee);
	}

	// Publish an even stable generation after all fields and the door list exist.
	InterlockedIncrement(&m_Generation);

	if(enabled)
	{
		g_Log.Add(CLog::Blue,
			"[%s] Loaded [%d] doors. FastCache[%d] SafetyMargin[%.0f] Generation[%d].",
			__FUNCTION__, m_Doors.size(), m_FastCacheEnabled,
			m_FastCacheSafetyMargin, GetGeneration());
	}
}

bool CDoorData::ReturnTrue()
{
	return true;
}

bool CDoorData::OnGeoCanSee(PVOID pInstance, FVector pos1, FVector pos2)
{
	CTL;

	typedef bool (*f)(PVOID, FVector, FVector);
	bool ret = f(0x5CFAC0L)(pInstance, pos1, pos2);

	if(ret)
	{
		ret = g_DoorData.CanSee(pos1, pos2);
	}

	return ret;
}

void CDoorData::LoadData()
{
	CTL;
	
	LPBYTE lpFile = 0;
	UINT size = ReadFileBinary(g_ChangeFolders.DoorData_txt.c_str(), lpFile);

	if(lpFile)
	{
		UINT lineCounter = 0;
		wstringstream file((PWCHAR)&lpFile[2]);
		wstring line;
		while(getline(file, line))
		{
			lineCounter++;
			if(line.find(L"door_begin") == 0)
			{
				DoorInfo *pInfo = new DoorInfo();

				wstring name = line;
				
				name = Parser::Replace(name, L'[', L' ');
				name = Parser::Replace(name, L']', L' ');

				wstringstream paramStream(name);
				paramStream >> name >> name;

				pInfo->objectId = Parser::ParseOptionInt(line, L"editor_id");
				wstring pos = Parser::ParseOptionString(line, L"pos");
				FVector position;
				if(pos.size() > 2)
				{
					pos = Parser::Replace(pos, L'{', L' ');
					pos = Parser::Replace(pos, L'}', L' ');
					pos = Parser::Replace(pos, L';', L' ');

					wstringstream posStream(pos);
					posStream >> position.x >> position.y >> position.z;
				}

				wstring range = Parser::ParseOptionString(line, L"range");
				if(range.size() > 2)
				{
					range = Parser::Replace(range, L'{', L' ');
					range = Parser::Replace(range, L'}', L' ');
					range = Parser::Replace(range, L';', L' ');

					wstringstream posStream(range);
					FVector range[4];
					for(UINT n=0;n<4;n++)
					{
						posStream >> range[n].x >> range[n].y >> range[n].z;
					}
					if(pos.size() < 4)
					{
						position = range[0];
						position.z += 200;
					}
					pInfo->doorGeo.Init(range, position, pInfo->objectId);
				}

				if(pInfo->objectId > 0)
				{
					pInfo->pObject = g_DoorDB.GetDoor(name.c_str());
				}

				if(pInfo->objectId && pInfo->pObject)
				{
					bool exist = false;
					for(UINT n=0;n<m_Doors.size();n++)
					{
						if(m_Doors[n]->objectId == pInfo->objectId)
						{
							exist = true;
							g_Log.Add(CLog::Error, "[%s] Duplicated door[%d] - line[%d]!", __FUNCTION__, pInfo->objectId, lineCounter);
							break;
						}
					}
					if(!exist)
					{
						m_Doors.push_back(pInfo);
					}else
					{
						delete pInfo;
					}
				}else
				{
					delete pInfo;
				}
			}
		}

		delete [] lpFile;
	}

}

void CDoorData::GatherNearestDoors(FVector l1, std::vector<DoorInfo*> &doors, double range)
{
	CTL;

	if(!m_Enabled || range <= 0.0)
		return;

	const double rangeSq = range * range;

	LockData();

	for(UINT n = 0; n < m_Doors.size(); n++)
	{
		DoorInfo *pInfo = m_Doors[n];
		if(!pInfo)
			continue;

		const FVector& pos2 = pInfo->doorGeo.GetPos();
		const double dx = pos2.x - l1.x;

		if(dx < range && dx > -range)
		{
			const double dy = pos2.y - l1.y;

			if(dy < range && dy > -range)
			{
				const double dz = pos2.z - l1.z;
				const double distSq = (dx * dx) + (dy * dy) + (dz * dz);

				if(distSq < rangeSq)
				{
					doors.push_back(pInfo);
				}
			}
		}
	}

	UnlockData();
}

bool CDoorData::BuildFastCache(const FVector& position, double& safeRadiusSq, LONG& generation)
{
	CTL;

	safeRadiusSq = 0.0;
	generation = GetGeneration();

	if(!m_Enabled || !m_FastCacheEnabled || (generation & 1))
		return false;

	bool found = false;
	double nearestSq = 0.0;

	LockData();

	for(UINT n = 0; n < m_Doors.size(); n++)
	{
		DoorInfo *pInfo = m_Doors[n];
		if(!pInfo)
			continue;

		const FVector& doorPos = pInfo->doorGeo.GetPos();
		const double dx = doorPos.x - position.x;
		const double dy = doorPos.y - position.y;
		const double dz = doorPos.z - position.z;
		const double distanceSq = (dx * dx) + (dy * dy) + (dz * dz);

		if(!found || distanceSq < nearestSq)
		{
			nearestSq = distanceSq;
			found = true;
		}
	}

	UnlockData();

	const LONG finalGeneration = GetGeneration();
	if(finalGeneration != generation || (finalGeneration & 1))
		return false;

	generation = finalGeneration;

	if(!found)
	{
		const double unlimitedRadius = 2147480000.0;
		safeRadiusSq = unlimitedRadius * unlimitedRadius;
		return true;
	}

	const double requiredRange = GetRequiredCacheRange() + m_FastCacheSafetyMargin;
	const double nearestDistance = sqrt(nearestSq);
	const double safeRadius = nearestDistance - requiredRange;

	if(safeRadius > 0.0)
	{
		safeRadiusSq = safeRadius * safeRadius;
	}

	return true;
}

/* Not working properly - it's axis aligned box 
int inline GetIntersection( double fDst1, double fDst2, FVector P1, FVector P2, FVector &Hit)
{
	if ( (fDst1 * fDst2) >= 0.0f) return 0;
	if ( fDst1 == fDst2) return 0; 
	Hit = P1 + (P2-P1) * ( -fDst1/(fDst2-fDst1) );
	return 1;
}

int inline InBox( FVector Hit, FVector B1, FVector B2, const int Axis)
{
	if ( Axis==1 && Hit.z > B1.z && Hit.z < B2.z && Hit.y > B1.y && Hit.y < B2.y) return 1;
	if ( Axis==2 && Hit.z > B1.z && Hit.z < B2.z && Hit.x > B1.x && Hit.x < B2.x) return 1;
	if ( Axis==3 && Hit.x > B1.x && Hit.x < B2.x && Hit.y > B1.y && Hit.y < B2.y) return 1;
	return 0;
}

bool CheckLineBox( FVector B1, FVector B2, FVector L1, FVector L2, FVector &Hit)
{
	if (L2.x < B1.x && L1.x < B1.x) return false;
	if (L2.x > B2.x && L1.x > B2.x) return false;
	if (L2.y < B1.y && L1.y < B1.y) return false;
	if (L2.y > B2.y && L1.y > B2.y) return false;
	if (L2.z < B1.z && L1.z < B1.z) return false;
	if (L2.z > B2.z && L1.z > B2.z) return false;
	if (L1.x > B1.x && L1.x < B2.x &&
		L1.y > B1.y && L1.y < B2.y &&
		L1.z > B1.z && L1.z < B2.z) 
	{
		Hit = L1; 
		return true;
	}
	if ( (GetIntersection( L1.x-B1.x, L2.x-B1.x, L1, L2, Hit) && InBox( Hit, B1, B2, 1 ))
		|| (GetIntersection( L1.y-B1.y, L2.y-B1.y, L1, L2, Hit) && InBox( Hit, B1, B2, 2 )) 
		|| (GetIntersection( L1.z-B1.z, L2.z-B1.z, L1, L2, Hit) && InBox( Hit, B1, B2, 3 )) 
		|| (GetIntersection( L1.x-B2.x, L2.x-B2.x, L1, L2, Hit) && InBox( Hit, B1, B2, 1 )) 
		|| (GetIntersection( L1.y-B2.y, L2.y-B2.y, L1, L2, Hit) && InBox( Hit, B1, B2, 2 )) 
		|| (GetIntersection( L1.z-B2.z, L2.z-B2.z, L1, L2, Hit) && InBox( Hit, B1, B2, 3 )))
	{
		return true;
	}

	return false;
}
*/

bool CDoorData::CanSee(FVector l1, FVector l2)
{
	CTL;

	bool ret = true;
	if(m_Enabled)
	{
		UINT threadIndex = GetThreadIndex();
		if(threadIndex < 16)
		{
			if(g_DoorInActionTarget[threadIndex])
				return true;

			if(GX_DoorFastThreadCanSkip(threadIndex, l1))
				return true;

			vector<DoorInfo*> doors;
			GatherNearestDoors(l1, doors, m_SearchRange);
			if(doors.size() > 0)
			{
				FVector hit;
				for(UINT n=0;n<doors.size();n++)
				{
					if(doors[n]->doorGeo.InLineCollision(l1, l2, hit))
					{
						bool isDamaged = false;
						bool isOpen = false;
						try
						{
							CDoor *pDoor = doors[n]->pObject;
							if(pDoor)
							{
								if(pDoor->pSD->isOpen)
								{
									isOpen = true;
								}else if(pDoor->pSD->breakable)
								{
									if(m_MissingHpPercent > 0)
									{
										if((m_MissingHpPercent * pDoor->pSD->hp) < pDoor->pSD->maxHp)
										{
											isDamaged = true;
										}
									}else if(pDoor->pSD->hp == 0.0)
									{
										isDamaged = true;
									}
								}
							}
						}catch(...)
						{
							g_Log.Add(CLog::Error, "[%s] exception caught door id [%d]!", __FUNCTION__, doors[n]->objectId);
						}
						if(!isOpen && !isDamaged)
						{
							ret = false;
						}
						break;
					}
				}
			}
		}
	}

	return ret;
}

