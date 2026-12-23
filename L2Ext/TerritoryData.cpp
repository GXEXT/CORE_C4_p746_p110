#include "StdAfx.h"
#include "TerritoryData.h"
#include "CliExt.h"
#include "AntiRejunteAudit.h"
#include "ClanTournament.h"

extern INT32 g_ZonePvPSpawnBossRadio;
extern BOOL g_ZonePvPSpawnBossBarakiel;


extern BOOL g_ZonePvPAutoAttackRejunte;
extern INT32 g_ZonePvPAutoAttackRejunteDist;
extern double g_ZonePvPAutoAttackRejunteDamage;
extern INT32 g_ZonePvPAutoAttackRejunteTimeProtection;
extern double g_ZonePvPAutoAttackRejunteMinimo;
extern double g_ZonePvPAutoAttackRejunteResta;



extern int GX_CFG_WEAPON_EFFECT_RANGE;
extern int GX_CFG_PROJECTILE_SOULSHOT_HIDE_ENABLED;
extern int GX_CFG_SOULSHOT_VISUAL_HIDE_ENABLED;
extern int GX_CFG_REMOTE_GL2_RENDER_ACTOR_LIMIT;


CTerritoryChecker::CTerritoryChecker()
{
	InitializeCriticalSection(&clanUsersLock);
	InitializeCriticalSection(&TerritoryLock);
	InitializeCriticalSection(&PvPZoneUsersLock);
	InitializeCriticalSection(&m_usersLock);
}

CTerritoryChecker::~CTerritoryChecker()
{
	DeleteCriticalSection(&clanUsersLock);
	DeleteCriticalSection(&TerritoryLock);
	DeleteCriticalSection(&PvPZoneUsersLock);
	DeleteCriticalSection(&m_usersLock);
}

void CTerritoryChecker::Initialize()
{
	g_Log.Add(CLog::Blue, "[%s] Loading Data...", __FUNCTION__);
	ReadData(g_ChangeFolders.TerritoryData_txt);
}



CTerritoryEx *CTerritoryChecker::FindTerritoryNoLock(int ID)
{
	map<int, CTerritoryEx*>::iterator DynamicIter = mDynamicData.find(ID);
	if(DynamicIter != mDynamicData.end())
	{
		return DynamicIter->second;
	}

	map<int, CTerritoryEx*>::iterator StaticIter = mData.find(ID);
	if(StaticIter != mData.end())
	{
		return StaticIter->second;
	}

	return NULL;
}

void CTerritoryChecker::DeleteDynamicTerritoryNoLock(int ID)
{
	map<int, CTerritoryEx*>::iterator Iter = mDynamicData.find(ID);
	if(Iter != mDynamicData.end())
	{
		CTerritoryEx *pTerritory = Iter->second;
		mDynamicData.erase(Iter);

		if(pTerritory)
		{
			delete pTerritory;
		}
	}
}

void CTerritoryChecker::SetDynamicTerritoryNoLock(int ID, CTerritoryEx *pTerritory)
{
	DeleteDynamicTerritoryNoLock(ID);

	if(pTerritory)
	{
		mDynamicData[ID] = pTerritory;
	}
}

void CTerritoryChecker::DeleteZonePvP(int npcId)
{
	bool permitir = true;
	if(npcId == 1025325)       //blinding_fire_barakiel
	{
		if(!g_ZonePvPSpawnBossBarakiel)
			permitir = false;
	}

	if(npcId == 1025467)       //gorgolos
	{
		permitir = false;
	}




	if(g_ZonePvPSpawnBossRadio > 0 && permitir)
	{
		const int npcId1 = npcId + 100000000;
		const int npcId2 = npcId + 200000000;

		LockTerritory();
		DeleteDynamicTerritoryNoLock(npcId1);
		DeleteDynamicTerritoryNoLock(npcId2);
		UnlockTerritory();
	}
}

void CTerritoryChecker::AddZonePvP(int npcId, int x, int y, int z)
{
	bool permitir = true;
	if(npcId == 1025325)       //blinding_fire_barakiel
	{
		if(!g_ZonePvPSpawnBossBarakiel)
			permitir = false;
	}

	if(npcId == 1025467)       //gorgolos
	{
		permitir = false;
	}


	if(g_ZonePvPSpawnBossRadio > 0 && permitir)
	{
		const int x1 = x + g_ZonePvPSpawnBossRadio;
		const int y1 = y + g_ZonePvPSpawnBossRadio;
		const int z1 = z + g_ZonePvPSpawnBossRadio;

		const int x2 = x - g_ZonePvPSpawnBossRadio;
		const int y2 = y - g_ZonePvPSpawnBossRadio;
		const int z2 = z - g_ZonePvPSpawnBossRadio;

		const int npcId1 = npcId + 100000000;
		const int npcId2 = npcId + 200000000;

		CTerritoryEx *pTerritory = new CTerritoryEx();
		pTerritory->Set(x2, x1, y2, y1, z2, z1, PVP_ZONE);

		CNickNameChangeTerritory *pTerritory2 = new CNickNameChangeTerritory();
		pTerritory2->Set(x2, x1, y2, y1, z2, z1, NICKNAME_CHANGE_ZONE);
		pTerritory2->SetColor(16711935);
		pTerritory2->SetHidePledge(0);

		string sName;
		wchar_t wName[512];
		memset(wName, 0, sizeof(wName));
		_AnsiToUnicode(sName.c_str(), wName);
		pTerritory2->SetNickName(wName);

		LockTerritory();
		SetDynamicTerritoryNoLock(npcId1, pTerritory);
		SetDynamicTerritoryNoLock(npcId2, pTerritory2);
		UnlockTerritory();
	}
}

void CTerritoryChecker::DeleteZonePvP2(int npcId)
{
	if(g_ZonePvPSpawnBossRadio > 0)
	{
		const int npcId1 = npcId + 100000000;
		const int npcId2 = npcId + 200000000;

		LockTerritory();
		DeleteDynamicTerritoryNoLock(npcId1);
		DeleteDynamicTerritoryNoLock(npcId2);
		UnlockTerritory();
	}
}

void CTerritoryChecker::AddZonePvP2(int npcId, int x, int y, int z)
{
	if(g_ZonePvPSpawnBossRadio > 0)
	{
		const int x1 = x + g_ZonePvPSpawnBossRadio;
		const int y1 = y + g_ZonePvPSpawnBossRadio;
		const int z1 = z + g_ZonePvPSpawnBossRadio;

		const int x2 = x - g_ZonePvPSpawnBossRadio;
		const int y2 = y - g_ZonePvPSpawnBossRadio;
		const int z2 = z - g_ZonePvPSpawnBossRadio;

		const int npcId1 = npcId + 100000000;
		const int npcId2 = npcId + 200000000;

		CTerritoryEx *pTerritory = new CTerritoryEx();
		pTerritory->Set(x2, x1, y2, y1, z2, z1, PVP_ZONE);

		CNickNameChangeTerritory *pTerritory2 = new CNickNameChangeTerritory();
		pTerritory2->Set(x2, x1, y2, y1, z2, z1, NICKNAME_CHANGE_ZONE);
		pTerritory2->SetColor(16711935);
		pTerritory2->SetHidePledge(0);

		string sName;
		wchar_t wName[512];
		memset(wName, 0, sizeof(wName));
		_AnsiToUnicode(sName.c_str(), wName);
		pTerritory2->SetNickName(wName);

		LockTerritory();
		SetDynamicTerritoryNoLock(npcId1, pTerritory);
		SetDynamicTerritoryNoLock(npcId2, pTerritory2);
		UnlockTerritory();
	}
}


// Función para actualizar la cantidad de personas para un clan en la zona
void CTerritoryChecker::updateClanUserCount(int clanId, int count) {

	Lock();
    clanUserCountsMap[clanId] += count;
	Unlock();

	ClanIdMaxCounts = getClanWithMaxUsers();
}

void CTerritoryChecker::AddUserPvPZone(User *pUser)
{
	if(g_ZonePvPAutoAttackRejunte)
	{
		if(pUser->ValidUser())
		{
			LockPvPZone();
			try
			{
				pUser->pED->nInCustomAntiRejunteZoneTime = time(0) + g_ZonePvPAutoAttackRejunteTimeProtection;
				UsersInZonePvPMap.insert(pair<UINT, User*>(pUser->nDBID, pUser));
			}catch(...)
			{
				EXCEPTION_LOG;
			}
			UnlockPvPZone();
		}
	}
}


void CTerritoryChecker::AutoAttackPvPZone(User *pUser)
{
	if(g_ClanTournament.IsUserParticipant(pUser))
		return;
	if(g_ZonePvPAutoAttackRejunte)
	{
		if(pUser->ValidUser())
		{
			time_t now = time(0);
			if(pUser->pSD->nAlive && !pUser->pSD->bHide && pUser->pED->nInCustomAntiRejunteZoneTime < now)
			{
				try
				{
					typedef double (*gdb)(CCreature*, CCreature*, double, int, bool);
					gdb _gdb = (gdb) 0x00513970;


//double __fastcall CCreature::GotDamage(CCreature *this, CCreature *pEnemy, long double dDamage, bool bCanKill, int eDamageType, bool bCanDie)
				//	typedef double (*gdb2)(CCreature*, CCreature*, double, bool, int, bool);
				//	gdb2 _gdb2 = (gdb2) 0x00513330;



					LockPvPZone();
					std::map<UINT, User*> UsersInZonePvPMap2 = UsersInZonePvPMap;
					UnlockPvPZone();

					for(map<UINT, User*>::iterator Iter = UsersInZonePvPMap2.begin();Iter!=UsersInZonePvPMap2.end();Iter++)
					{
						if(User *pUser2 = Iter->second->GetUser())
						{
							if(g_ClanTournament.IsUserParticipant(pUser2))
								continue;
							if(pUser2->pSD->nAlive && !pUser2->pSD->bHide)
							{
								if(pUser2->pED->nInCustomAntiRejunteZoneTime < now)
								{

								//	CPledge *pPledge1 = pUser->GetPledge() 
								//	CPledge *pPledge2 = pUser->GetPledge() 
									//pUser->GetPledge()->pSD->nDBID

									if (pUser->GetPledge() != pUser2->GetPledge())
									{
										if(pUser->CheckDistance(pUser2, g_ZonePvPAutoAttackRejunteDist))
										{
											bool clanActivo = false;
											double clanDamage = 0;
											if(CPledge *pPledge1 = pUser->GetPledge())
											{
												if(CPledge *pPledge2 = pUser2->GetPledge())
												{
													pPledge2->pSD->pPledgeEx->m_Lock.Enter();
													clanDamage = pPledge2->pSD->pPledgeEx->ClansPowerData[pPledge1->pSD->nDBID];
													pPledge2->pSD->pPledgeEx->m_Lock.Leave();

													if(clanDamage < g_ZonePvPAutoAttackRejunteMinimo)
													{
														_gdb(pUser2->CastCreature(), pUser->CastCreature(), g_ZonePvPAutoAttackRejunteDamage, 6, 1);
													}
													else
													{
														pPledge2->pSD->pPledgeEx->m_Lock.Enter();
														if(pPledge2->pSD->pPledgeEx->ClansPowerData[pPledge1->pSD->nDBID] > g_ZonePvPAutoAttackRejunteResta)
														{
															pPledge2->pSD->pPledgeEx->ClansPowerData[pPledge1->pSD->nDBID] -= g_ZonePvPAutoAttackRejunteResta;
														}
														pPledge2->pSD->pPledgeEx->m_Lock.Leave();
													}
													clanActivo = true;
												}
											}

											if(!clanActivo)
											{
									//			_gdb(pUser2->CastCreature(), pUser->CastCreature(), g_ZonePvPAutoAttackRejunteDamage, 6, 1);
											}
										}
									}
								}
							}
						}
					}
				}catch(...)
				{
					EXCEPTION_LOG;
				}
				
			}
		}
	}
}


void CTerritoryChecker::DelUserPvPZone(User *pUser)
{
	if(g_ZonePvPAutoAttackRejunte)
	{
		if(pUser->ValidUser())
		{
			LockPvPZone();
			try
			{
				map<UINT, User*>::iterator it = UsersInZonePvPMap.find(pUser->nDBID);
				if(it != UsersInZonePvPMap.end())
				{
					UsersInZonePvPMap.erase(it);
				}
			}catch(...)
			{
				g_Log.Add(CLog::Error, "[%s] Exception Detected!", __FUNCTION__);
			}
			UnlockPvPZone();
		}
	}
}




// Función para actualizar la cantidad de personas para un clan en la zona
void CTerritoryChecker::Die(User* pUser) {

	if(pUser->pED->nInCustomEventClanZone)
	{
		CPledge *pPledge = pUser->GetPledge();
		if(pPledge && pPledge->pSD)
		{
			if(ClanIdMaxCounts == pPledge->pSD->nDBID)
			{
				pUser->pED->m_TimeResTeleport = time(0) + 60;
			}

			updateClanUserCount(pPledge->pSD->nDBID, -1);
		}
	}
}


// Función para actualizar la cantidad de personas para un clan en la zona
void CTerritoryChecker::Res(User* pUser) {

	if(pUser->pED->nInCustomEventClanZone)
	{
		CPledge *pPledge = pUser->GetPledge();
		if(pPledge && pPledge->pSD)
		{
			updateClanUserCount(pPledge->pSD->nDBID, 1);
		}
	}
}



// Función para obtener el clan con la mayor cantidad de personas en la zona
int CTerritoryChecker::getClanWithMaxUsers() {
    int maxClanId = -1;
    int maxUserCount = -1;

	Lock();

    for (std::map<int, int>::iterator it = clanUserCountsMap.begin(); it != clanUserCountsMap.end(); ++it) {
        int clanId = it->first;
        int userCount = it->second;

        if (userCount > maxUserCount) {
            maxUserCount = userCount;
            maxClanId = clanId;
        }
    }

	Unlock();

    return maxClanId;
}

int CTerritoryChecker::getClanUserCount(int clanId) {
    Lock();
    int userCount = 0;
    std::map<int, int>::iterator it = clanUserCountsMap.find(clanId);
    if (it != clanUserCountsMap.end()) {
        userCount = it->second;
    }
    Unlock();
    return userCount;
}

void CTerritoryChecker::setClanUserCountTittle(User* pUser) {

	if(pUser->pED->nInCustomEventClanZone)
	{
		CPledge *pPledge = pUser->GetPledge();
		if(pPledge && pPledge->pSD)
		{
			Lock();
			std::map<int, int>::iterator it = clanUserCountsMap.find(pPledge->pSD->nDBID);
			if (it != clanUserCountsMap.end()) {
				std::wstringstream wss;
				wss << pPledge->pSD->wszClanName <<":" << " [ " << it->second << " ]";
				wstring value = wss.str();
				const WCHAR * value2 = value.c_str();
				wcscpy(pUser->wTitle, value2);

				pUser->SetUserInfoChanged();
				pUser->SetCharInfoChanged();
			}
			Unlock();
		}
	}
}

static std::string GetOptionStringExact(const std::string& line, const char* optionName)
{
	std::string key = std::string(optionName) + "=";

	size_t pos = 0;

	while((pos = line.find(key, pos)) != std::string::npos)
	{
		if(pos == 0 || line[pos - 1] == ' ' || line[pos - 1] == '\t')
			break;

		pos += key.size();
	}

	if(pos == std::string::npos)
		return "";

	pos += key.size();

	size_t end = pos;

	while(end < line.size())
	{
		if(line[end] == ' ' || line[end] == '\t' || line[end] == '\r' || line[end] == '\n')
			break;

		end++;
	}

	return line.substr(pos, end - pos);
}



static int GetOptionIntExactDef(const std::string& line, const char* optionName, int defaultValue)
{
	std::string value = GetOptionStringExact(line, optionName);

	if(value.size() == 0)
		return defaultValue;

	return atoi(value.c_str());
}

void CTerritoryChecker::ReadData(std::string sFile)
{
	try
	{

		ClanIdMaxCounts = 0;
		clanUserCountsMap.clear();

		ifstream file(sFile.c_str());
		if(file)
		{
			// Parse the TXT into a private static snapshot. Runtime raid zones
			// live in mDynamicData and are never touched by this reload.
			map<int, CTerritoryEx*> newData;
			string sLine;
			INT32 ID = 0;
			while(getline(file, sLine))
			{
				//ParseData
				if(sLine.find("begin") == 0)
				{
					//read base data
					ID++;
					if(sLine.find("begin_ex") == 0)
					{
						vector<FVector> vPoints;
						double z[2] = {0, 0};
						double zRange[2] = {0, 0};
						//begin_ex	Points={{46519;185624;-3550;-3540};{45893;186328;-3570;-3560};{45323;186305;-3580;-3570};{44754;184903;-3520;-3510};{44783;183980;-3530;-3510};{45427;181958;-3490;-3470};{46216;181782;-3490;-3480};{47796;182653;-3510;-3500};{48153;184005;-3550;-3540};{47604;184686;-3550;-3540};{47623;185092;-3510;-3500};{47198;185330;-3500;-3490};{46973;184349;-3560;-3550}}	Type=MINING_ZONE	MiningDataId=1	end_ex
						string points = Parser::ParseOptionString(sLine, "Points");
						points = Parser::Replace(points, '{', ' ');
						points = Parser::Replace(points, '}', ' ');
						points = Parser::Replace(points, ';', ' ');
						bool first = true;
						FVector pos;
						stringstream paramStream;
						paramStream << points;
						while(paramStream >> pos.x >> pos.y >> z[0] >> z[1])
						{
							pos.z = (z[0] + z[1]) / 2;
							vPoints.push_back(pos);
							if(first)
							{
								if(z[0] < z[1])
								{
									zRange[0] = z[0];
									zRange[1] = z[1];
								}else
								{
									zRange[1] = z[0];
									zRange[0] = z[0];
								}
							}else
							{
								if(z[0] < z[1])
								{
									if(zRange[0] > z[0])
									{
										zRange[0] = z[0];
									}
									if(zRange[1] < z[1])
									{
										zRange[1] = z[1];
									}
								}else
								{
									if(zRange[0] > z[1])
									{
										zRange[0] = z[1];
									}
									if(zRange[1] < z[0])
									{
										zRange[1] = z[0];
									}
								}
							}
							

						}

						string sType = Parser::ParseOptionString(sLine, "Type");

						if(sType == "GET_OFF_WYVERN")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(FORBIDDEN_FLY_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_SUMMONING_PC")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(FORBIDDEN_RECALL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOBLESS_ZONE")
						{
							CNoblessTerritory *pTerritory = new CNoblessTerritory();
							pTerritory->SetType(NOBLESS_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_RIDE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(FORBIDDEN_RIDE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "GLUDIO_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(GLUDIO_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DION_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(DION_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "GIRAN_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(GIRAN_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "OREN_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(OREN_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "ADEN_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(ADEN_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "INNADRIL_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(INNADRIL_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "GODDARD_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(GODDARD_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "RUNE_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(RUNE_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SCHUTTGARD_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(SCHUTTGARD_CASTLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_OFFLINE_SHOP")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(FORBIDDEN_OFFLINE_SHOP_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_TRADE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(FORBIDDEN_TRADE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_VOTE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(FORBIDDEN_VOTE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "TRADE_GEODATA_CHECK")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(TRADE_GEODATA_CHECK_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SSQ_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(SSQ_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PRESERVE_ABNORMAL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(PRESERVE_ABNORMAL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "EVENT_TEAM_PVP_ZONE")
						{
							CEventTeamTerritory *pTerritory = new CEventTeamTerritory();
							pTerritory->SetType(EVENT_TEAM_PVP_ZONE);

							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}

							pTerritory->AddZRange(zRange[0], zRange[1]);

							INT32 arenaId = CParser::GetValueInt(sLine, "ArenaId");
							pTerritory->SetArenaId(arenaId);

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "CLAN_TOURNAMENT_ZONE")
						{
							CClanTournamentTerritory *pTerritory = new CClanTournamentTerritory();
							pTerritory->SetType(CLAN_TOURNAMENT_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
								pTerritory->AddPoint(vPoints[n]);
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetZoneId(CParser::GetValueInt(sLine, "ZoneId"));
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								INT32 kickX = 0, kickY = 0, kickZ = 0;
								if(locStream >> kickX >> kickY >> kickZ)
									pTerritory->SetKickOutPos(kickX, kickY, kickZ);
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_NOBLESS")
						{
							CNoNobleZoneTerritory *pTerritory = new CNoNobleZoneTerritory();
							pTerritory->SetType(NO_NOBLESS);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);


							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}


							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "HORARIO_ZONE")
						{
							CHorarioZoneTerritory *pTerritory = new CHorarioZoneTerritory();
							pTerritory->SetType(HORARIO_ZONE);

							for(INT32 n = 0; n < vPoints.size(); n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}

							pTerritory->AddZRange(zRange[0], zRange[1]);

							std::string sHour = GetOptionStringExact(sLine, "Hour");

							if(sHour.size() > 0)
							{
								// Nuevo formato:
								// Hour={{16:00-17:59};{22:00-23:59}}
								pTerritory->LoadHourRanges(sHour);
							}
							else
							{
								// Formato viejo compatible:
								// HourInit=22 MinuteInit=0 HourEnd=23 MinuteEnd=59
								pTerritory->SetHourInit(CParser::GetValueInt(sLine, "HourInit"));
								pTerritory->SetHourEnd(CParser::GetValueInt(sLine, "HourEnd"));

								pTerritory->SetMinuteInit(CParser::GetValueInt(sLine, "MinuteInit"));
								pTerritory->SetMinuteEnd(CParser::GetValueInt(sLine, "MinuteEnd"));
							}

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;

								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(PVP_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SKILL_BACKUP_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(SKILL_BACKUP_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "ZONE_ANTI_REJUNTE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(ZONE_ANTI_REJUNTE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_ZONE_STEAL")
						{
							CPvPZoneStealTerritory *pTerritory = new CPvPZoneStealTerritory();
							pTerritory->SetType(PVP_ZONE_STEAL);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetporPorcentaje(CParser::GetValueInt(sLine, "Porcentaje"));
							pTerritory->SetSpoiler(CParser::GetValueInt(sLine, "IsSpoiler"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "FACTION_ZONE")
						{
							CFactionZoneTerritory *pTerritory = new CFactionZoneTerritory();
							pTerritory->SetType(FACTION_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							string loc2 = Parser::ParseOptionString(sLine, "RedTeamPos");
							if(loc2.size() > 0)
							{
								loc2 = Parser::Replace(loc2, '/', ' ');
								stringstream locStream2(loc2);
								IVector pos2;
								if(locStream2 >> pos2.x >> pos2.y >> pos2.z)
								{
									pTerritory->SetRedTeamPos(pos2.x, pos2.y, pos2.z);
								}
							}
							string loc2_2 = Parser::ParseOptionString(sLine, "RedTeamPos2");
							if(loc2_2.size() > 0)
							{
								loc2_2 = Parser::Replace(loc2_2, '/', ' ');
								stringstream locStream2_2(loc2_2);
								IVector pos2_2;
								if(locStream2_2 >> pos2_2.x >> pos2_2.y >> pos2_2.z)
								{
									pTerritory->SetRedTeamPos2(pos2_2.x, pos2_2.y, pos2_2.z);
								}
							}
							string loc2_3 = Parser::ParseOptionString(sLine, "RedTeamPos3");
							if(loc2_3.size() > 0)
							{
								loc2_3 = Parser::Replace(loc2, '/', ' ');
								stringstream locStream2_3(loc2_3);
								IVector pos2_3;
								if(locStream2_3 >> pos2_3.x >> pos2_3.y >> pos2_3.z)
								{
									pTerritory->SetRedTeamPos3(pos2_3.x, pos2_3.y, pos2_3.z);
								}
							}
							string loc2_4 = Parser::ParseOptionString(sLine, "RedTeamPos4");
							if(loc2_4.size() > 0)
							{
								loc2_4 = Parser::Replace(loc2_4, '/', ' ');
								stringstream locStream2_4(loc2_4);
								IVector pos2_4;
								if(locStream2_4 >> pos2_4.x >> pos2_4.y >> pos2_4.z)
								{
									pTerritory->SetRedTeamPos4(pos2_4.x, pos2_4.y, pos2_4.z);
								}
							}
							string loc3 = Parser::ParseOptionString(sLine, "GreenTeamPos");
							if(loc3.size() > 0)
							{
								loc3 = Parser::Replace(loc3, '/', ' ');
								stringstream locStream3(loc3);
								IVector pos3;
								if(locStream3 >> pos3.x >> pos3.y >> pos3.z)
								{
									pTerritory->SetGreenTeamPos(pos3.x, pos3.y, pos3.z);
								}
							}
							string loc3_2 = Parser::ParseOptionString(sLine, "GreenTeamPos2");
							if(loc3_2.size() > 0)
							{
								loc3_2 = Parser::Replace(loc3_2, '/', ' ');
								stringstream locStream3_2(loc3_2);
								IVector pos3_2;
								if(locStream3_2 >> pos3_2.x >> pos3_2.y >> pos3_2.z)
								{
									pTerritory->SetGreenTeamPos2(pos3_2.x, pos3_2.y, pos3_2.z);
								}
							}
							string loc3_3 = Parser::ParseOptionString(sLine, "GreenTeamPos3");
							if(loc3_3.size() > 0)
							{
								loc3_3 = Parser::Replace(loc3_3, '/', ' ');
								stringstream locStream3_3(loc3_3);
								IVector pos3_3;
								if(locStream3_3 >> pos3_3.x >> pos3_3.y >> pos3_3.z)
								{
									pTerritory->SetGreenTeamPos3(pos3_3.x, pos3_3.y, pos3_3.z);
								}
							}
							string loc3_4 = Parser::ParseOptionString(sLine, "GreenTeamPos4");
							if(loc3_4.size() > 0)
							{
								loc3_4 = Parser::Replace(loc3_4, '/', ' ');
								stringstream locStream3_4(loc3_4);
								IVector pos3_4;
								if(locStream3_4 >> pos3_4.x >> pos3_4.y >> pos3_4.z)
								{
									pTerritory->SetGreenTeamPos4(pos3_4.x, pos3_4.y, pos3_4.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DAILY_PVP")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(DAILY_PVP);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}
						else if(sType == "BUFF_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(BUFF_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SHOW_HP_TITLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(SHOW_HP_TITLE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_DROP_ITEM_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_DROP_ITEM_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOCHARSHOWZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NOCHARSHOWZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOPKZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NOPKZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "EVENT_PENALTY_CLAN_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(EVENT_PENALTY_CLAN_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_TRADE_ITEM_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_TRADE_ITEM_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_BUY_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_BUY_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_SELL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_SELL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_CRAFT_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_CRAFT_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "JAIL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(JAIL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DISPEL_ALL_ZONE")
						{
							CDispelAllTerritory *pTerritory = new CDispelAllTerritory();
							pTerritory->SetType(DISPEL_ALL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							BOOL onEnter = CParser::GetValueInt(sLine, "OnEnterOnly");
							pTerritory->SetOnEnterOnly(onEnter);
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_PARTY_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_PARTY_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "ANTI_RECALL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(ANTI_RECALL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_SCHEME_BUFFER_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(BLOCK_SCHEME_BUFFER_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_RANK_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(PVP_RANK_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_DOWN_EXP_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_DOWN_EXP_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_VISUAL_EFFECT_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_VISUAL_EFFECT_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NICKNAME_CHANGE_ZONE")
						{
							CNickNameChangeTerritory *pTerritory = new CNickNameChangeTerritory();
							pTerritory->SetType(NICKNAME_CHANGE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string sName = CParser::GetValueString(sLine, "NickName");
							DWORD Color = CParser::GetValueInt(sLine, "Color");
							INT32 Team = CParser::GetValueInt(sLine, "Team");
							DWORD HidePledge = CParser::GetValueInt(sLine, "HidePledge");
							wchar_t wName[512]; memset(wName, 0, sizeof(wName));
							_AnsiToUnicode(sName.c_str(), wName);
							pTerritory->SetNickName(wName);
							pTerritory->SetColor(Color);
							pTerritory->SetTeam(Team);
							pTerritory->SetHidePledge(HidePledge);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_ITEMS_ZONE")
						{
							CBlockItemsTerritory *pTerritory = new CBlockItemsTerritory();
							pTerritory->SetType(BLOCK_ITEMS_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);

							string sGradeList = CParser::GetValueString(sLine, "GradeList");
							sGradeList = CParser::Replace(sGradeList, ';', ' ');
							stringstream sstr2;
							sstr2 << sGradeList;
							string Grade = "";
							int GradeID = 0;
							while(sstr2 >> Grade)
							{
								wstring wGrade = StringToWString(Grade);
								if(!wcscmp(wGrade.c_str(), L"NONE"))
									GradeID = 0;
								else if(!wcscmp(wGrade.c_str(), L"D"))
									GradeID = 1;
								else if(!wcscmp(wGrade.c_str(), L"C"))
									GradeID = 2;
								else if(!wcscmp(wGrade.c_str(), L"B"))
									GradeID = 3;
								else if(!wcscmp(wGrade.c_str(), L"A"))
									GradeID = 4;
								else if(!wcscmp(wGrade.c_str(), L"S"))
									GradeID = 5;
								else 
									GradeID = 0;


								pTerritory->AddGrade(GradeID);
								GradeID = 0;
							}

							string sItemList = CParser::GetValueString(sLine, "ItemExludeList");
							sItemList = CParser::Replace(sItemList, ';', ' ');
							stringstream sstr3;
							sstr3 << sItemList;
							int ItemID = 0;
							while(sstr3 >> ItemID)
							{
								pTerritory->AddItemExlude(ItemID);
								ItemID = 0;
							}

							string sItemList2 = CParser::GetValueString(sLine, "BlockItemList");
							sItemList2 = CParser::Replace(sItemList2, ';', ' ');
							stringstream sstr4;
							sstr4 << sItemList2;
							int ItemID2 = 0;
							while(sstr4 >> ItemID2)
							{
								pTerritory->AddItemBlock(ItemID2);
								ItemID = 0;
							}


							int enchant = Parser::ParseOptionInt(sLine, "MaxEnchant", 65535);
							pTerritory->SetMaxEnchant(enchant);


							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "TORNEO_PVP_ZONE")
						{
							CTorneoPvPTerritory *pTerritory = new CTorneoPvPTerritory();
							pTerritory->SetType(TORNEO_PVP_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);

							int lev = Parser::ParseOptionInt(sLine, "MinLevel", 0);
							pTerritory->SetMinLevel(lev);

							int level = Parser::ParseOptionInt(sLine, "MaxLevel", 100);
							pTerritory->SetMaxLevel(level);

							string sClase = CParser::GetValueString(sLine, "Clase");
							wstring wClase = StringToWString(sClase);
							if(!wcscmp(wClase.c_str(), L"ALL"))
								 pTerritory->SetClase(999);
							else if(!wcscmp(wClase.c_str(), L"WARRIOR"))
								pTerritory->SetClase(1);
							else if(!wcscmp(wClase.c_str(), L"MAGO"))
								pTerritory->SetClase(2);
							else 
								pTerritory->SetClase(999);

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_SKILLS_ZONE")
						{
							CBlockSkillsTerritory *pTerritory = new CBlockSkillsTerritory();
							pTerritory->SetType(BLOCK_SKILLS_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string sSkillList = CParser::GetValueString(sLine, "SkillList");
							sSkillList = CParser::Replace(sSkillList, ';', ' ');
							stringstream sstr;
							sstr << sSkillList;
							int SkillID = 0;
							while(sstr >> SkillID)
							{
								pTerritory->AddSkill(SkillID);
								SkillID = 0;
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "LEVEL_RESTRICTION_ZONE")
						{
							CLevelRestrictionTerritory *pTerritory = new CLevelRestrictionTerritory();
							pTerritory->SetType(LEVEL_RESTRICTION_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							int level = Parser::ParseOptionInt(sLine, "MinLevel", 0);
							pTerritory->SetMinLevel(level);
							level = Parser::ParseOptionInt(sLine, "MaxLevel", 80);
							pTerritory->SetMaxLevel(level);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "HWID_LIMIT_ZONE")
						{
							CHwidLimitTerritory *pTerritory = new CHwidLimitTerritory();
							pTerritory->SetType(HWID_LIMIT_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							int level = Parser::ParseOptionInt(sLine, "MinLevel", 0);
							pTerritory->SetMinLevel(level);
							level = Parser::ParseOptionInt(sLine, "MaxLevel", 80);
							pTerritory->SetMaxLevel(level);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}

							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "RESPAWN_ZONE")
						{
							CRespawnTerritory *pTerritory = new CRespawnTerritory();
							pTerritory->SetType(RESPAWN_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							
							//begin_ex	Type=RESPAWN_ZONE	HpRatio=100	CpRatio=100	MpRatio=100	ProtectBuffs=1	RespawnPos={{46519;185624;-3550;-3540};{45893;186328;-3570;-3560};{45323;186305;-3580;-3570}}	Points={{46519;185624;-3550;-3540};{45893;186328;-3570;-3560};{45323;186305;-3580;-3570};{44754;184903;-3520;-3510};{44783;183980;-3530;-3510};{45427;181958;-3490;-3470};{46216;181782;-3490;-3480};{47796;182653;-3510;-3500};{48153;184005;-3550;-3540};{47604;184686;-3550;-3540};{47623;185092;-3510;-3500};{47198;185330;-3500;-3490};{46973;184349;-3560;-3550}} end_ex
							int hpRatio = Parser::ParseOptionInt(sLine, "HpRatio");
							int cpRatio = Parser::ParseOptionInt(sLine, "CpRatio");
							int mpRatio = Parser::ParseOptionInt(sLine, "MpRatio");
							bool protectBuffs = Parser::ParseOptionInt(sLine, "ProtectBuffs", 0) ? true : false;
							pTerritory->SetHpRatio(hpRatio);
							pTerritory->SetMpRatio(mpRatio);
							pTerritory->SetCpRatio(cpRatio);
							pTerritory->SetProtectBuffs(protectBuffs);

							string respawn = Parser::ParseOptionString(sLine, "RespawnPos");
							respawn = Parser::Replace(respawn, ';', ' ');
							respawn = Parser::Replace(respawn, '{', ' ');
							respawn = Parser::Replace(respawn, '}', ' ');
							stringstream respawnStream(respawn);
							IVector pos;
							while(respawnStream >> pos.x >> pos.y >> pos.z)
							{
								pTerritory->AddRespawn(pos.x, pos.y, pos.z);
								pos.x = pos.y = pos.z = 0;
							}
							
							newData[ID] = pTerritory;
						}else if(sType == "ITEMDROP_ZONE")
						{
							CItemDropTerritory *pTerritory = new CItemDropTerritory();
							pTerritory->SetType(ITEMDROP_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							
							//begin_ex	Type=ITEM_DROP	itemId=100	itemMin=100	itemMax=100 end_ex
							int itemId = Parser::ParseOptionInt(sLine, "itemId");
							int itemMin = Parser::ParseOptionInt(sLine, "itemMin");
							int itemMax = Parser::ParseOptionInt(sLine, "itemMax");
							double itemChance = CParser::GetValueDouble(sLine, "itemChance");

							string itemList = CParser::GetValueString(sLine, "ArmorList");
							itemList = CParser::Replace(itemList, ';', ' ');

							stringstream sstr;
							sstr << itemList;
							int armorSet = 0;
							double armorchance = 1.0;
							int count = 0;
							while(sstr >> armorSet >> armorchance)
							{
								pTerritory->ItemArmorSet[count] = armorSet;
								pTerritory->ArmorRate[count] = armorchance;

								armorSet = 0;
								armorchance = 1.0;
								count++;
							}

							pTerritory->SetItemId(itemId);
							pTerritory->SetItemMin(itemMin);
							pTerritory->SetItemMax(itemMax);
							pTerritory->SetItemChance(itemChance);
							
							
							newData[ID] = pTerritory;
						}else if(sType == "REQUIRED_ITEM_ZONE")
						{
							CRequiredItemTerritory *pTerritory = new CRequiredItemTerritory();
							pTerritory->SetType(REQUIRED_ITEM_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string itemList = CParser::GetValueString(sLine, "ItemList");
							itemList = CParser::Replace(itemList, ';', ' ');
							itemList = CParser::Replace(itemList, '{', ' ');
							itemList = CParser::Replace(itemList, '}', ' ');
							stringstream sstr;
							sstr << itemList;
							int itemId = 0;
							while(sstr >> itemId)
							{
								pTerritory->AddItem(itemId);
								itemId = 0;
							}
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "INSTANCE_ZONE")
						{
							CInstanceTerritory *pTerritory = new CInstanceTerritory();
							pTerritory->SetType(INSTANCE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetInstanceId(Parser::ParseOptionInt(sLine, "InstanceId"));
							pTerritory->SetAllowedTime(Parser::ParseOptionInt(sLine, "AllowedTime"));
							pTerritory->SetReuseTime(Parser::ParseOptionInt(sLine, "ReuseTime"));
							pTerritory->SetByHWID(Parser::ParseOptionInt(sLine, "LockHwid"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								loc = Parser::Replace(loc, '\\', ' ');
								loc = Parser::Replace(loc, ',', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_RESTART_ZONE")
						{
							CNoRestartTerritory *pTerritory = new CNoRestartTerritory();
							pTerritory->SetType(NO_RESTART_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutLocation(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PARTY_ZONE")
						{
							CPartyTerritory *pTerritory = new CPartyTerritory();
							pTerritory->SetType(PARTY_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							int members = Parser::ParseOptionInt(sLine, "MinMembers", 2);
							pTerritory->SetMinMembers(members);
							members = Parser::ParseOptionInt(sLine, "MaxMembers", 9);
							pTerritory->SetMaxMembers(members);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "RACE_CHANGE_ZONE")
						{
							CRaceChangeTerritory *pTerritory = new CRaceChangeTerritory();
							pTerritory->SetType(RACE_CHANGE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							INT32 Race = CParser::GetValueInt(sLine, "Race");
							INT32 Sex = CParser::GetValueInt(sLine, "Sex");
							pTerritory->SetData(Race >= 0 ? Race : UINT_MAX, Sex >= 0 ? Sex : UINT_MAX);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}
						else if(sType == "BLOCK_APPEARENCE_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(BLOCK_APPEARENCE_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}
						else if(sType == "NO_OL_BUFFS_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(NO_OL_BUFFS_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_CHAT_ZONE")
						{
							CBlockChatTerritory *pTerritory = new CBlockChatTerritory();
							pTerritory->SetType(BLOCK_CHAT_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetData(CParser::GetValueInt(sLine, "All"), CBlockChatTerritory::ALL);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Shout"), CBlockChatTerritory::SHOUT);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Tell"), CBlockChatTerritory::TELL);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Party"), CBlockChatTerritory::PARTY);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Clan"), CBlockChatTerritory::CLAN);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Trade"), CBlockChatTerritory::TRADE);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Alliance"), CBlockChatTerritory::ALLIANCE);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Hero"), CBlockChatTerritory::HERO);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Msn"), CBlockChatTerritory::MSN);
							
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_TVT_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(BLOCK_TVT_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_ALL_SKILLS_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->SetType(BLOCK_ALL_SKILLS_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_REWARD_ZONE")
						{
							CPvPRewardTerritory *pTerritory = new CPvPRewardTerritory();
							pTerritory->SetType(PVP_REWARD_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetStealFromVictim(CParser::GetValueInt(sLine, "StealFromVictim"));
							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));
							pTerritory->SetKillReuse(CParser::GetValueInt(sLine, "KillReuse"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "WAR_REWARD_ZONE")
						{
							CWarRewardTerritory *pTerritory = new CWarRewardTerritory();
							pTerritory->SetType(WAR_REWARD_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetStealFromVictim(CParser::GetValueInt(sLine, "StealFromVictim"));
							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));
							pTerritory->SetKillReuse(CParser::GetValueInt(sLine, "KillReuse"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PK_REWARD_ZONE")
						{
							CPkRewardTerritory *pTerritory = new CPkRewardTerritory();
							pTerritory->SetType(PK_REWARD_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetStealFromVictim(CParser::GetValueInt(sLine, "StealFromVictim"));
							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));
							pTerritory->SetKillReuse(CParser::GetValueInt(sLine, "KillReuse"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOPKZONE")
						{
							CNoPKZoneTerritory *pTerritory = new CNoPKZoneTerritory();
							pTerritory->SetType(NOPKZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetPenaltyTime(CParser::GetValueInt(sLine, "penaltyTime"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "EVENT_PENALTY_CLAN_ZONE")
						{
							CNoPKZoneTerritory *pTerritory = new CNoPKZoneTerritory();
							pTerritory->SetType(EVENT_PENALTY_CLAN_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetPenaltyTime(CParser::GetValueInt(sLine, "penaltyTime"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DESPAWN_SUMMON_ZONE")
						{
							CDespawnSummonTerritory *pTerritory = new CDespawnSummonTerritory();
							pTerritory->SetType(DESPAWN_SUMMON_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string sSkillList = Parser::ParseOptionString(sLine, "SummonList");
							sSkillList = CParser::Replace(sSkillList, ';', ' ');
							stringstream sstr;
							sstr << sSkillList;
							INT32 classId = 0;
							while(sstr >> classId)
							{
								pTerritory->Block(classId);
								classId = 0;
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DISPEL_SKILL_ZONE")
						{
							CDispelSkillTerritory *pTerritory = new CDispelSkillTerritory();
							pTerritory->SetType(DISPEL_SKILL_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							string sSkillList = Parser::ParseOptionString(sLine, "SkillList");
							sSkillList = CParser::Replace(sSkillList, ';', ' ');
							stringstream sstr;
							sstr << sSkillList;
							string skillName;
							while(sstr >> skillName)
							{
								wstring wName = StringToWString(skillName);
								INT32 skillId = 0;
								INT32 level = 0;
								g_SkillDB.GetSkillIdLevelByName(wName.c_str(), &skillId, &level);
								if(skillId > 0 && level > 0)
								{
									pTerritory->Block(skillId, level);
								}else
								{
									g_Log.Add(CLog::Error, "[%s] Invalid skill name[%s]", __FUNCTION__, skillName.c_str());
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "MINING_ZONE")
						{
							CMiningTerritory *pTerritory = new CMiningTerritory();
							pTerritory->SetType(MINING_ZONE);
							for(INT32 n=0;n<vPoints.size();n++)
							{
								pTerritory->AddPoint(vPoints[n]);
							}
							pTerritory->AddZRange(zRange[0], zRange[1]);
							pTerritory->SetMiningId(Parser::ParseOptionInt(sLine, "MiningDataId"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else
						{
							g_Log.Add(CLog::Error, "[%s] Unknown Type[%s] territory_id[%d]", __FUNCTION__, sType.c_str(), ID);
						}
					}
					else
					{
						double x = CParser::GetValueDouble(sLine, "MinX");
						double X = CParser::GetValueDouble(sLine, "MaxX");
						double y = CParser::GetValueDouble(sLine, "MinY");
						double Y = CParser::GetValueDouble(sLine, "MaxY");
						double z = CParser::GetValueDouble(sLine, "MinZ");
						double Z = CParser::GetValueDouble(sLine, "MaxZ");
						string sType = CParser::GetValueString(sLine, "Type");
						if(sType == "GET_OFF_WYVERN")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, FORBIDDEN_FLY_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}
						else if(sType == "OPTIMIZATION_ZONE" || sType == "OPTIMIZAZION")
						{
							COptimizationTerritory *pTerritory = new COptimizationTerritory();

							pTerritory->Set(x, X, y, Y, z, Z, OPTIMIZATION_ZONE);

							int weaponRange = GetOptionIntExactDef(
								sLine,
								"WeaponRange",
								GX_CFG_WEAPON_EFFECT_RANGE
							);

							int hideProjectileSoulShot = GetOptionIntExactDef(
								sLine,
								"HideProjectileSoulShot",
								GX_CFG_PROJECTILE_SOULSHOT_HIDE_ENABLED
							);

							int hideSoulShotVisual = GetOptionIntExactDef(
								sLine,
								"HideSoulShotVisual",
								GX_CFG_SOULSHOT_VISUAL_HIDE_ENABLED
							);

							int renderActorLimit = GetOptionIntExactDef(
								sLine,
								"RenderActorLimit",
								GX_CFG_REMOTE_GL2_RENDER_ACTOR_LIMIT
							);

							pTerritory->SetWeaponEffectRange(weaponRange);
							pTerritory->SetProjectileSoulShotHideEnabled(hideProjectileSoulShot);
							pTerritory->SetSoulShotVisualHideEnabled(hideSoulShotVisual);
							pTerritory->SetRemoteGL2RenderActorLimit(renderActorLimit);

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
/*
							g_Log.Add(
								CLog::Blue,
								"[%s] OPTIMIZATION_ZONE ID[%d] WeaponRange[%d] HideProjectileSoulShot[%d] HideSoulShotVisual[%d] RenderActorLimit[%d]",
								__FUNCTION__,
								ID,
								weaponRange,
								hideProjectileSoulShot,
								hideSoulShotVisual,
								renderActorLimit
							);*/
						}else if(sType == "BLOCK_SUMMONING_PC")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, FORBIDDEN_RECALL_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "EVENT_TEAM_PVP_ZONE")
						{
							CEventTeamTerritory *pTerritory = new CEventTeamTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, EVENT_TEAM_PVP_ZONE);

							INT32 arenaId = CParser::GetValueInt(sLine, "ArenaId");
							pTerritory->SetArenaId(arenaId);

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "CLAN_TOURNAMENT_ZONE")
						{
							CClanTournamentTerritory *pTerritory = new CClanTournamentTerritory();
							pTerritory->Set(x,X, y,Y, z,Z, CLAN_TOURNAMENT_ZONE);
							pTerritory->SetZoneId(CParser::GetValueInt(sLine, "ZoneId"));
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								INT32 kickX = 0, kickY = 0, kickZ = 0;
								if(locStream >> kickX >> kickY >> kickZ)
									pTerritory->SetKickOutPos(kickX, kickY, kickZ);
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOBLESS_ZONE")
						{
							CNoblessTerritory *pTerritory = new CNoblessTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, NOBLESS_ZONE);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_RIDE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, FORBIDDEN_RIDE_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "GLUDIO_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, GLUDIO_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DION_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, DION_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "GIRAN_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, GIRAN_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "OREN_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, OREN_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "ADEN_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, ADEN_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "INNADRIL_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, INNADRIL_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "GODDARD_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, GODDARD_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "RUNE_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, RUNE_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SCHUTTGARD_CASTLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, SCHUTTGARD_CASTLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_OFFLINE_SHOP")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, FORBIDDEN_OFFLINE_SHOP_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_TRADE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, FORBIDDEN_TRADE_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_VOTE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, FORBIDDEN_VOTE_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "TRADE_GEODATA_CHECK")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, TRADE_GEODATA_CHECK_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SSQ_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, SSQ_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PRESERVE_ABNORMAL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, PRESERVE_ABNORMAL_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, PVP_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SKILL_BACKUP_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, SKILL_BACKUP_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_NOBLESS")
						{
							CNoNobleZoneTerritory *pTerritory = new CNoNobleZoneTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, NO_NOBLESS);

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "HORARIO_ZONE")
						{
							CHorarioZoneTerritory *pTerritory = new CHorarioZoneTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, HORARIO_ZONE);

							std::string sHour = GetOptionStringExact(sLine, "Hour");

							if(sHour.size() > 0)
							{
								// Nuevo formato:
								// Hour={{16:00-17:59};{22:00-23:59}}
								pTerritory->LoadHourRanges(sHour);
							}
							else
							{
								// Formato viejo compatible:
								// HourInit=22 MinuteInit=0 HourEnd=23 MinuteEnd=59
								pTerritory->SetHourInit(CParser::GetValueInt(sLine, "HourInit"));
								pTerritory->SetHourEnd(CParser::GetValueInt(sLine, "HourEnd"));

								pTerritory->SetMinuteInit(CParser::GetValueInt(sLine, "MinuteInit"));
								pTerritory->SetMinuteEnd(CParser::GetValueInt(sLine, "MinuteEnd"));
							}

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;

								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if (sType == "CUSTOM_SPAWN_ZONE")
						{
							CTerritoryCustomSpawnsZone *pTerritory = new CTerritoryCustomSpawnsZone();
							pTerritory->Set(x, X, y, Y, z, Z, TerritoryCustomSpawnsZone);


							string loc = Parser::ParseOptionString(sLine, "OutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetOutPos(pos);
								}
							}

							// 2) Parsear Spawns={...};{...};...
							size_t pos = sLine.find("Spawns=");
							if (pos != string::npos)
							{
								// Avanzar hasta el primer '{'
								size_t start = sLine.find('{', pos);
								while (start != string::npos)
								{
									size_t end = sLine.find('}', start);
									if (end == string::npos)
										break;

									// Extraer "148728/47432/-3400"
									string coords = sLine.substr(start + 1, end - start - 1);
									// Reemplazar '/' por espacio para usar stringstream
									for (size_t k = 0; k < coords.size(); ++k) {
										if (coords[k] == '/')
											coords[k] = ' ';
									}

									stringstream ss(coords);
									int ix, iy, iz;
									if (ss >> ix >> iy >> iz)
									{
										pTerritory->AddCustomSpawns(IVector(ix, iy, iz));
									}
									// Buscar el siguiente '{'
									start = sLine.find('{', end + 1);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						
						}else if(sType == "ZONE_ANTI_REJUNTE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, ZONE_ANTI_REJUNTE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "FACTION_ZONE")
						{
							CFactionZoneTerritory *pTerritory = new CFactionZoneTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, FACTION_ZONE);

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							string loc2 = Parser::ParseOptionString(sLine, "RedTeamPos");
							if(loc2.size() > 0)
							{
								loc2 = Parser::Replace(loc2, '/', ' ');
								stringstream locStream2(loc2);
								IVector pos2;
								if(locStream2 >> pos2.x >> pos2.y >> pos2.z)
								{
									pTerritory->SetRedTeamPos(pos2.x, pos2.y, pos2.z);
								}
							}
							string loc2_2 = Parser::ParseOptionString(sLine, "RedTeamPos2");
							if(loc2_2.size() > 0)
							{
								loc2_2 = Parser::Replace(loc2_2, '/', ' ');
								stringstream locStream2_2(loc2_2);
								IVector pos2_2;
								if(locStream2_2 >> pos2_2.x >> pos2_2.y >> pos2_2.z)
								{
									pTerritory->SetRedTeamPos2(pos2_2.x, pos2_2.y, pos2_2.z);
								}
							}
							string loc2_3 = Parser::ParseOptionString(sLine, "RedTeamPos3");
							if(loc2_3.size() > 0)
							{
								loc2_3 = Parser::Replace(loc2, '/', ' ');
								stringstream locStream2_3(loc2_3);
								IVector pos2_3;
								if(locStream2_3 >> pos2_3.x >> pos2_3.y >> pos2_3.z)
								{
									pTerritory->SetRedTeamPos3(pos2_3.x, pos2_3.y, pos2_3.z);
								}
							}
							string loc2_4 = Parser::ParseOptionString(sLine, "RedTeamPos4");
							if(loc2_4.size() > 0)
							{
								loc2_4 = Parser::Replace(loc2_4, '/', ' ');
								stringstream locStream2_4(loc2_4);
								IVector pos2_4;
								if(locStream2_4 >> pos2_4.x >> pos2_4.y >> pos2_4.z)
								{
									pTerritory->SetRedTeamPos4(pos2_4.x, pos2_4.y, pos2_4.z);
								}
							}
							string loc3 = Parser::ParseOptionString(sLine, "GreenTeamPos");
							if(loc3.size() > 0)
							{
								loc3 = Parser::Replace(loc3, '/', ' ');
								stringstream locStream3(loc3);
								IVector pos3;
								if(locStream3 >> pos3.x >> pos3.y >> pos3.z)
								{
									pTerritory->SetGreenTeamPos(pos3.x, pos3.y, pos3.z);
								}
							}
							string loc3_2 = Parser::ParseOptionString(sLine, "GreenTeamPos2");
							if(loc3_2.size() > 0)
							{
								loc3_2 = Parser::Replace(loc3_2, '/', ' ');
								stringstream locStream3_2(loc3_2);
								IVector pos3_2;
								if(locStream3_2 >> pos3_2.x >> pos3_2.y >> pos3_2.z)
								{
									pTerritory->SetGreenTeamPos2(pos3_2.x, pos3_2.y, pos3_2.z);
								}
							}
							string loc3_3 = Parser::ParseOptionString(sLine, "GreenTeamPos3");
							if(loc3_3.size() > 0)
							{
								loc3_3 = Parser::Replace(loc3_3, '/', ' ');
								stringstream locStream3_3(loc3_3);
								IVector pos3_3;
								if(locStream3_3 >> pos3_3.x >> pos3_3.y >> pos3_3.z)
								{
									pTerritory->SetGreenTeamPos3(pos3_3.x, pos3_3.y, pos3_3.z);
								}
							}
							string loc3_4 = Parser::ParseOptionString(sLine, "GreenTeamPos4");
							if(loc3_4.size() > 0)
							{
								loc3_4 = Parser::Replace(loc3_4, '/', ' ');
								stringstream locStream3_4(loc3_4);
								IVector pos3_4;
								if(locStream3_4 >> pos3_4.x >> pos3_4.y >> pos3_4.z)
								{
									pTerritory->SetGreenTeamPos4(pos3_4.x, pos3_4.y, pos3_4.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DAILY_PVP")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, DAILY_PVP);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BUFF_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, BUFF_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "SHOW_HP_TITLE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, SHOW_HP_TITLE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_DROP_ITEM_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, NO_DROP_ITEM_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOCHARSHOWZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, NOCHARSHOWZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}
						else if(sType == "NO_TRADE_ITEM_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, NO_TRADE_ITEM_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_BUY_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, NO_BUY_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_SELL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, NO_SELL_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_CRAFT_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, NO_CRAFT_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_ALL_SKILLS_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, BLOCK_ALL_SKILLS_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "JAIL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, JAIL_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DISPEL_ALL_ZONE")
						{
							CDispelAllTerritory *pTerritory = new CDispelAllTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, DISPEL_ALL_ZONE);
							BOOL onEnter = CParser::GetValueInt(sLine, "OnEnterOnly");
							pTerritory->SetOnEnterOnly(onEnter);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_PARTY_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, NO_PARTY_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "ANTI_RECALL_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, ANTI_RECALL_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_SCHEME_BUFFER_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, BLOCK_SCHEME_BUFFER_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory)); 
						}else if(sType == "PVP_RANK_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, PVP_RANK_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory)); 
						}else if(sType == "ANTI_REJUNTE_AUDIT_ZONE")
						{
							//begin	ID=7777	MinX=172000	MaxX=177000	MinY=60000	MaxY=64000	MinZ=-5000	MaxZ=-4000	Type=ANTI_REJUNTE_AUDIT_ZONE	Hour={{22:00-23:00}}	Name=GiranCastle	end
							INT32 auditId = GetOptionIntExactDef(sLine, "ID", ID);
							std::string sName = GetOptionStringExact(sLine, "Name");
							std::string sHour = GetOptionStringExact(sLine, "Hour");

							if(sName.size() == 0)
								sName = "AntiRejunteAudit";

							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, ANTI_REJUNTE_AUDIT_ZONE);

							newData.insert(pair<int, CTerritoryEx*>(auditId, pTerritory));

							g_AntiRejunteAudit.RegisterZone(auditId, sName, sHour);
						}else if(sType == "NO_DOWN_EXP_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, NO_DOWN_EXP_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory)); 
						}else if(sType == "NO_VISUAL_EFFECT_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, NO_VISUAL_EFFECT_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory)); 
						}else if(sType == "NICKNAME_CHANGE_ZONE")
						{
							CNickNameChangeTerritory *pTerritory = new CNickNameChangeTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, NICKNAME_CHANGE_ZONE);
							string sName = CParser::GetValueString(sLine, "NickName");
							DWORD Color = CParser::GetValueInt(sLine, "Color");
							INT32 Team = CParser::GetValueInt(sLine, "Team");
							DWORD HidePledge = CParser::GetValueInt(sLine, "HidePledge");
							wchar_t wName[512]; memset(wName, 0, sizeof(wName));
							_AnsiToUnicode(sName.c_str(), wName);
							pTerritory->SetNickName(wName);
							pTerritory->SetColor(Color);
							pTerritory->SetTeam(Team);
							pTerritory->SetHidePledge(HidePledge);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_ITEMS_ZONE")
						{
							CBlockItemsTerritory *pTerritory = new CBlockItemsTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, BLOCK_ITEMS_ZONE);

							string sGradeList = CParser::GetValueString(sLine, "GradeList");
							sGradeList = CParser::Replace(sGradeList, ';', ' ');
							stringstream sstr2;
							sstr2 << sGradeList;
							string Grade = "";
							int GradeID = 0;
							while(sstr2 >> Grade)
							{
								wstring wGrade = StringToWString(Grade);
								if(!wcscmp(wGrade.c_str(), L"NONE"))
									GradeID = 0;
								else if(!wcscmp(wGrade.c_str(), L"D"))
									GradeID = 1;
								else if(!wcscmp(wGrade.c_str(), L"C"))
									GradeID = 2;
								else if(!wcscmp(wGrade.c_str(), L"B"))
									GradeID = 3;
								else if(!wcscmp(wGrade.c_str(), L"A"))
									GradeID = 4;
								else if(!wcscmp(wGrade.c_str(), L"S"))
									GradeID = 5;
								else 
									GradeID = 0;


								pTerritory->AddGrade(GradeID);
								GradeID = 0;
							}

							string sItemList = CParser::GetValueString(sLine, "ItemExludeList");
							sItemList = CParser::Replace(sItemList, ';', ' ');
							stringstream sstr3;
							sstr3 << sItemList;
							int ItemID = 0;
							while(sstr3 >> ItemID)
							{
								pTerritory->AddItemExlude(ItemID);
								ItemID = 0;
							}

							string sItemList2 = CParser::GetValueString(sLine, "BlockItemList");
							sItemList2 = CParser::Replace(sItemList2, ';', ' ');
							stringstream sstr4;
							sstr4 << sItemList2;
							int ItemID2 = 0;
							while(sstr4 >> ItemID2)
							{
								pTerritory->AddItemBlock(ItemID2);
								ItemID = 0;
							}


							int enchant = Parser::ParseOptionInt(sLine, "MaxEnchant", 65535);
							pTerritory->SetMaxEnchant(enchant);


							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "TORNEO_PVP_ZONE")
						{
							CTorneoPvPTerritory *pTerritory = new CTorneoPvPTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, TORNEO_PVP_ZONE);

							int lev = Parser::ParseOptionInt(sLine, "MinLevel", 0);
							pTerritory->SetMinLevel(lev);

							int level = Parser::ParseOptionInt(sLine, "MaxLevel", 100);
							pTerritory->SetMaxLevel(level);

							string sClase = CParser::GetValueString(sLine, "Clase");
							wstring wClase = StringToWString(sClase);
							if(!wcscmp(wClase.c_str(), L"ALL"))
								 pTerritory->SetClase(999);
							else if(!wcscmp(wClase.c_str(), L"WARRIOR"))
								pTerritory->SetClase(1);
							else if(!wcscmp(wClase.c_str(), L"MAGO"))
								pTerritory->SetClase(2);
							else 
								pTerritory->SetClase(999);

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_ZONE_STEAL")
						{
							CPvPZoneStealTerritory *pTerritory = new CPvPZoneStealTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, PVP_ZONE_STEAL);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetporPorcentaje(CParser::GetValueInt(sLine, "Porcentaje"));
							pTerritory->SetSpoiler(CParser::GetValueInt(sLine, "IsSpoiler"));

							

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_SKILLS_ZONE")
						{
							CBlockSkillsTerritory *pTerritory = new CBlockSkillsTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, BLOCK_SKILLS_ZONE);
							string sSkillList = CParser::GetValueString(sLine, "SkillList");
							sSkillList = CParser::Replace(sSkillList, ';', ' ');
							stringstream sstr;
							sstr << sSkillList;
							int SkillID = 0;
							while(sstr >> SkillID)
							{
								pTerritory->AddSkill(SkillID);
								SkillID = 0;
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "RACE_CHANGE_ZONE")
						{
							CRaceChangeTerritory *pTerritory = new CRaceChangeTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, RACE_CHANGE_ZONE);
							INT32 Race = CParser::GetValueInt(sLine, "Race");
							INT32 Sex = CParser::GetValueInt(sLine, "Sex");
							pTerritory->SetData(Race >= 0 ? Race : UINT_MAX, Sex >= 0 ? Sex : UINT_MAX);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "LEVEL_RESTRICTION_ZONE")
						{
							CLevelRestrictionTerritory *pTerritory = new CLevelRestrictionTerritory();
							pTerritory->SetType(LEVEL_RESTRICTION_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, LEVEL_RESTRICTION_ZONE);
							int level = Parser::ParseOptionInt(sLine, "MinLevel", 0);
							pTerritory->SetMinLevel(level);
							level = Parser::ParseOptionInt(sLine, "MaxLevel", 80);
							pTerritory->SetMaxLevel(level);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "HWID_LIMIT_ZONE")
						{
							CHwidLimitTerritory *pTerritory = new CHwidLimitTerritory();
							pTerritory->SetType(HWID_LIMIT_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, HWID_LIMIT_ZONE);
							int level = Parser::ParseOptionInt(sLine, "MinLevel", 0);
							pTerritory->SetMinLevel(level);
							level = Parser::ParseOptionInt(sLine, "MaxLevel", 80);
							pTerritory->SetMaxLevel(level);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}

							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));

							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "INSTANCE_ZONE")
						{

							CInstanceTerritory *pTerritory = new CInstanceTerritory();
							pTerritory->SetType(INSTANCE_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, INSTANCE_ZONE);
							
							pTerritory->SetInstanceId(Parser::ParseOptionInt(sLine, "InstanceId"));
							pTerritory->SetAllowedTime(Parser::ParseOptionInt(sLine, "AllowedTime"));
							pTerritory->SetReuseTime(Parser::ParseOptionInt(sLine, "ReuseTime"));
							pTerritory->SetByHWID(Parser::ParseOptionInt(sLine, "LockHwid"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								loc = Parser::Replace(loc, '\\', ' ');
								loc = Parser::Replace(loc, ',', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "RESPAWN_ZONE")
						{
							CRespawnTerritory *pTerritory = new CRespawnTerritory();
							pTerritory->SetType(RESPAWN_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, RESPAWN_ZONE);
							
							//begin_ex	Type=RESPAWN_ZONE	HpRatio=100	CpRatio=100	MpRatio=100	ProtectBuffs=1	RespawnPos={{46519;185624;-3550;-3540};{45893;186328;-3570;-3560};{45323;186305;-3580;-3570}}	Points={{46519;185624;-3550;-3540};{45893;186328;-3570;-3560};{45323;186305;-3580;-3570};{44754;184903;-3520;-3510};{44783;183980;-3530;-3510};{45427;181958;-3490;-3470};{46216;181782;-3490;-3480};{47796;182653;-3510;-3500};{48153;184005;-3550;-3540};{47604;184686;-3550;-3540};{47623;185092;-3510;-3500};{47198;185330;-3500;-3490};{46973;184349;-3560;-3550}} end_ex
							int hpRatio = Parser::ParseOptionInt(sLine, "HpRatio");
							int cpRatio = Parser::ParseOptionInt(sLine, "CpRatio");
							int mpRatio = Parser::ParseOptionInt(sLine, "MpRatio");
							bool protectBuffs = Parser::ParseOptionInt(sLine, "ProtectBuffs", 0) ? true : false;
							pTerritory->SetHpRatio(hpRatio);
							pTerritory->SetMpRatio(mpRatio);
							pTerritory->SetCpRatio(cpRatio);
							pTerritory->SetProtectBuffs(protectBuffs);

							string respawn = Parser::ParseOptionString(sLine, "RespawnPos");
							respawn = Parser::Replace(respawn, ';', ' ');
							respawn = Parser::Replace(respawn, '{', ' ');
							respawn = Parser::Replace(respawn, '}', ' ');
							stringstream respawnStream(respawn);
							IVector pos;
							while(respawnStream >> pos.x >> pos.y >> pos.z)
							{
								pTerritory->AddRespawn(pos.x, pos.y, pos.z);
								pos.x = pos.y = pos.z = 0;
							}
							
							newData[ID] = pTerritory;
						}else if(sType == "ITEMDROP_ZONE")
						{
							CItemDropTerritory *pTerritory = new CItemDropTerritory();
							pTerritory->SetType(ITEMDROP_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, ITEMDROP_ZONE);
							
//begin_ex	Type=RESPAWN_ZONE	HpRatio=100	CpRatio=100	MpRatio=100	ProtectBuffs=1	Points={{46519;185624;-3550;-3540};{45893;186328;-3570;-3560};{45323;186305;-3580;-3570};{44754;184903;-3520;-3510};{44783;183980;-3530;-3510};{45427;181958;-3490;-3470};{46216;181782;-3490;-3480};{47796;182653;-3510;-3500};{48153;184005;-3550;-3540};{47604;184686;-3550;-3540};{47623;185092;-3510;-3500};{47198;185330;-3500;-3490};{46973;184349;-3560;-3550}} end_ex
							int itemId = Parser::ParseOptionInt(sLine, "itemId");
							int itemMin = Parser::ParseOptionInt(sLine, "itemMin");
							int itemMax = Parser::ParseOptionInt(sLine, "itemMax");
							double itemChance = CParser::GetValueDouble(sLine, "itemChance");

							string itemList = CParser::GetValueString(sLine, "ArmorList");
							itemList = CParser::Replace(itemList, ';', ' ');

							stringstream sstr;
							sstr << itemList;
							int armorSet = 0;
							double armorchance = 1.0;
							int count = 0;
							while(sstr >> armorSet >> armorchance)
							{
								pTerritory->ItemArmorSet[count] = armorSet;
								pTerritory->ArmorRate[count] = armorchance;

								armorSet = 0;
								armorchance = 1.0;
								count++;
							}

							pTerritory->SetItemId(itemId);
							pTerritory->SetItemMin(itemMin);
							pTerritory->SetItemMax(itemMax);
							pTerritory->SetItemChance(itemChance);

							newData[ID] = pTerritory;
						}else if(sType == "REQUIRED_ITEM_ZONE")
						{
							CRequiredItemTerritory *pTerritory = new CRequiredItemTerritory();
							pTerritory->SetType(REQUIRED_ITEM_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, REQUIRED_ITEM_ZONE);
							
							string itemList = CParser::GetValueString(sLine, "ItemList");
							itemList = CParser::Replace(itemList, ';', ' ');
							itemList = CParser::Replace(itemList, '{', ' ');
							itemList = CParser::Replace(itemList, '}', ' ');
							stringstream sstr;
							sstr << itemList;
							int itemId = 0;
							while(sstr >> itemId)
							{
								pTerritory->AddItem(itemId);
								itemId = 0;
							}
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NO_RESTART_ZONE")
						{
							CNoRestartTerritory *pTerritory = new CNoRestartTerritory();
							pTerritory->SetType(NO_RESTART_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, NO_RESTART_ZONE);
							
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								IVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutLocation(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PARTY_ZONE")
						{
							CPartyTerritory *pTerritory = new CPartyTerritory();
							pTerritory->SetType(PARTY_ZONE);
							pTerritory->Set(x,X, y, Y, z, Z, PARTY_ZONE);
							int members = Parser::ParseOptionInt(sLine, "MinMembers", 2);
							pTerritory->SetMinMembers(members);
							members = Parser::ParseOptionInt(sLine, "MaxMembers", 9);
							pTerritory->SetMaxMembers(members);
							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}					
						else if(sType == "BLOCK_APPEARENCE_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, BLOCK_APPEARENCE_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}
						else if(sType == "NO_OL_BUFFS_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x,X, y, Y, z, Z, NO_OL_BUFFS_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_CHAT_ZONE")
						{
							CBlockChatTerritory *pTerritory = new CBlockChatTerritory();
							pTerritory->Set(x,X, y, Y, z, Z, BLOCK_CHAT_ZONE);
							pTerritory->SetData(CParser::GetValueInt(sLine, "All"), CBlockChatTerritory::ALL);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Shout"), CBlockChatTerritory::SHOUT);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Tell"), CBlockChatTerritory::TELL);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Party"), CBlockChatTerritory::PARTY);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Clan"), CBlockChatTerritory::CLAN);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Trade"), CBlockChatTerritory::TRADE);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Alliance"), CBlockChatTerritory::ALLIANCE);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Hero"), CBlockChatTerritory::HERO);
							pTerritory->SetData(CParser::GetValueInt(sLine, "Msn"), CBlockChatTerritory::MSN);
							
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "BLOCK_TVT_ZONE")
						{
							CTerritoryEx *pTerritory = new CTerritoryEx();
							pTerritory->Set(x, X, y, Y, z, Z, BLOCK_TVT_ZONE);
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PVP_REWARD_ZONE")
						{
							CPvPRewardTerritory *pTerritory = new CPvPRewardTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, PVP_REWARD_ZONE);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetStealFromVictim(CParser::GetValueInt(sLine, "StealFromVictim"));
							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));
							pTerritory->SetKillReuse(CParser::GetValueInt(sLine, "KillReuse"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "WAR_REWARD_ZONE")
						{
							CWarRewardTerritory *pTerritory = new CWarRewardTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, WAR_REWARD_ZONE);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetStealFromVictim(CParser::GetValueInt(sLine, "StealFromVictim"));
							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));
							pTerritory->SetKillReuse(CParser::GetValueInt(sLine, "KillReuse"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "PK_REWARD_ZONE")
						{
							CPkRewardTerritory *pTerritory = new CPkRewardTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, PK_REWARD_ZONE);
							pTerritory->SetRewardId(CParser::GetValueInt(sLine, "RewardId"));
							pTerritory->SetRewardCount(CParser::GetValueInt(sLine, "RewardCount"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));
							pTerritory->SetStealFromVictim(CParser::GetValueInt(sLine, "StealFromVictim"));
							pTerritory->SetCheckingHWID(CParser::GetValueInt(sLine, "CheckHWID"));
							pTerritory->SetKillReuse(CParser::GetValueInt(sLine, "KillReuse"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "NOPKZONE")
						{
							CNoPKZoneTerritory *pTerritory = new CNoPKZoneTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, NOPKZONE);
							pTerritory->SetPenaltyTime(CParser::GetValueInt(sLine, "penaltyTime"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "EVENT_PENALTY_CLAN_ZONE")
						{
							CNoPKZoneTerritory *pTerritory = new CNoPKZoneTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, EVENT_PENALTY_CLAN_ZONE);
							pTerritory->SetPenaltyTime(CParser::GetValueInt(sLine, "penaltyTime"));
							pTerritory->SetRequiredLevel(CParser::GetValueInt(sLine, "RequiredLevel"));

							string loc = Parser::ParseOptionString(sLine, "KickOutPos");
							if(loc.size() > 0)
							{
								loc = Parser::Replace(loc, '/', ' ');
								stringstream locStream(loc);
								FVector pos;
								if(locStream >> pos.x >> pos.y >> pos.z)
								{
									pTerritory->SetKickOutPos(pos.x, pos.y, pos.z);
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DESPAWN_SUMMON_ZONE")
						{
							CDespawnSummonTerritory *pTerritory = new CDespawnSummonTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, DESPAWN_SUMMON_ZONE);
							string sSkillList = Parser::ParseOptionString(sLine, "SummonList");
							sSkillList = CParser::Replace(sSkillList, ';', ' ');
							stringstream sstr;
							sstr << sSkillList;
							INT32 classId = 0;
							while(sstr >> classId)
							{
								pTerritory->Block(classId);
								classId = 0;
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "DISPEL_SKILL_ZONE")
						{
							CDispelSkillTerritory *pTerritory = new CDispelSkillTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, DISPEL_SKILL_ZONE);
							string sSkillList = Parser::ParseOptionString(sLine, "SkillList");
							sSkillList = CParser::Replace(sSkillList, ';', ' ');
							stringstream sstr;
							sstr << sSkillList;
							string skillName;
							while(sstr >> skillName)
							{
								wstring wName = StringToWString(skillName);
								INT32 skillId = 0;
								INT32 level = 0;
								g_SkillDB.GetSkillIdLevelByName(wName.c_str(), &skillId, &level);
								if(skillId > 0 && level > 0)
								{
									pTerritory->Block(skillId, level);
								}else
								{
									g_Log.Add(CLog::Error, "[%s] Invalid skill name[%s]", __FUNCTION__, skillName.c_str());
								}
							}
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else if(sType == "MINING_ZONE")
						{
							CMiningTerritory *pTerritory = new CMiningTerritory();
							pTerritory->Set(x, X, y, Y, z, Z, MINING_ZONE);
							pTerritory->SetMiningId(Parser::ParseOptionInt(sLine, "MiningDataId"));
							newData.insert(pair<int, CTerritoryEx*>(ID, pTerritory));
						}else
						{
							g_Log.Add(CLog::Error, "[%s] Unknown Type[%s] territory_id[%d]", __FUNCTION__, sType.c_str(), ID);
						}
					}
				}
			}
			const int staticCount = static_cast<int>(newData.size());
			int dynamicCount = 0;

			// Publish the new static snapshot in one short critical section.
			// newData then owns the old map nodes; the pointed objects are not
			// deleted, preserving the legacy safety of raw pointers returned by
			// GetTerritory() while allowing the old map container to be released.
			LockTerritory();
			mData.swap(newData);
			dynamicCount = static_cast<int>(mDynamicData.size());
			UnlockTerritory();

			g_Log.Add(CLog::Blue,
				"[%s] Loaded[%d] static Territories, preserved[%d] dynamic Territories",
				__FUNCTION__, staticCount, dynamicCount);
			file.close();
		}else
			g_Log.Add(CLog::Error, "[%s] Cannot find file[%s]", __FUNCTION__, sFile.c_str());
	}catch(...)
	{
		EXCEPTION_LOG;
	}
}

/*
void CTerritoryChecker::GetTerritories(CCreature *pCreature, TerritoryData &td)
{
	if(pCreature->ValidCreature())
	{
		LockTerritory();

		// Preserve the original ordering: TXT/static IDs were lower and were
		// evaluated first; runtime IDs were high and therefore overwrote the same
		// TerritoryType when both zones overlapped.
		for(map<int, CTerritoryEx*>::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
		{
			CTerritoryEx *pTerritory = Iter->second;
			if(pTerritory && pTerritory->IsInside(pCreature->pSD->Pos.x, pCreature->pSD->Pos.y, pCreature->pSD->Pos.z))
			{
				if(pTerritory->GetType() != TERRITORY_NONE)
				{
					td.territoryId[pTerritory->GetType()] = Iter->first;
				}
			}
		}

		for(map<int, CTerritoryEx*>::iterator Iter = mDynamicData.begin(); Iter != mDynamicData.end(); Iter++)
		{
			CTerritoryEx *pTerritory = Iter->second;
			if(pTerritory && pTerritory->IsInside(pCreature->pSD->Pos.x, pCreature->pSD->Pos.y, pCreature->pSD->Pos.z))
			{
				if(pTerritory->GetType() != TERRITORY_NONE)
				{
					td.territoryId[pTerritory->GetType()] = Iter->first;
				}
			}
		}

		UnlockTerritory();
	}
}
*/


void CTerritoryChecker::GetTerritories(CCreature *pCreature, TerritoryData &td)
{
	if(pCreature->ValidCreature())
	{
		LockTerritory();

		// Primero procesamos las zonas fijas cargadas desde TerritoryData.txt.
		for(map<int, CTerritoryEx*>::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
		{
			CTerritoryEx *pTerritory = Iter->second;

			if(pTerritory &&
				pTerritory->IsInside(
					pCreature->pSD->Pos.x,
					pCreature->pSD->Pos.y,
					pCreature->pSD->Pos.z))
			{
				TerritoryType type = pTerritory->GetType();

				if(type != TERRITORY_NONE)
				{
					td.territoryId[type] = Iter->first;
				}
			}
		}

		// Si encontramos una NICKNAME_CHANGE_ZONE fija,
		// ninguna zona dinámica puede reemplazarla.
		const bool staticNickNameZone =	(td.territoryId[NICKNAME_CHANGE_ZONE] != 0);

		// Ahora procesamos las zonas dinámicas.
		for(map<int, CTerritoryEx*>::iterator Iter = mDynamicData.begin();
			Iter != mDynamicData.end();
			Iter++)
		{
			CTerritoryEx *pTerritory = Iter->second;

			if(pTerritory &&
				pTerritory->IsInside(
					pCreature->pSD->Pos.x,
					pCreature->pSD->Pos.y,
					pCreature->pSD->Pos.z))
			{
				TerritoryType type = pTerritory->GetType();

				if(type != TERRITORY_NONE)
				{
					// Una NICKNAME_CHANGE_ZONE fija del archivo
					// siempre tiene prioridad sobre las dinámicas de bosses.
					if(type == NICKNAME_CHANGE_ZONE && staticNickNameZone)
					{
						continue;
					}

					td.territoryId[type] = Iter->first;
				}
			}
		}

		UnlockTerritory();
	}
}


int CTerritoryChecker::IsInTerritory(FVector& Pos, TerritoryType type)
{
	LockTerritory();

	// Static zones keep the same precedence they had in the original combined
	// std::map because their sequential IDs are lower than runtime raid IDs.
	for(map<int, CTerritoryEx*>::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
	{
		CTerritoryEx *pTerritory = Iter->second;
		if(pTerritory && pTerritory->GetType() == type && pTerritory->IsInside(Pos.x, Pos.y, Pos.z))
		{
			const int result = Iter->first;
			UnlockTerritory();
			return result;
		}
	}

	for(map<int, CTerritoryEx*>::iterator Iter = mDynamicData.begin(); Iter != mDynamicData.end(); Iter++)
	{
		CTerritoryEx *pTerritory = Iter->second;
		if(pTerritory && pTerritory->GetType() == type && pTerritory->IsInside(Pos.x, Pos.y, Pos.z))
		{
			const int result = Iter->first;
			UnlockTerritory();
			return result;
		}
	}

	UnlockTerritory();
	return 0;
}

int CTerritoryChecker::IsInTerritory(CCreature *pCreature, TerritoryType type)
{
	if(pCreature->ValidCreature())
	{
		LockTerritory();

		for(map<int, CTerritoryEx*>::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
		{
			CTerritoryEx *pTerritory = Iter->second;
			if(pTerritory && pTerritory->GetType() == type &&
				pTerritory->IsInside(pCreature->pSD->Pos.x, pCreature->pSD->Pos.y, pCreature->pSD->Pos.z))
			{
				const int result = Iter->first;
				UnlockTerritory();
				return result;
			}
		}

		for(map<int, CTerritoryEx*>::iterator Iter = mDynamicData.begin(); Iter != mDynamicData.end(); Iter++)
		{
			CTerritoryEx *pTerritory = Iter->second;
			if(pTerritory && pTerritory->GetType() == type &&
				pTerritory->IsInside(pCreature->pSD->Pos.x, pCreature->pSD->Pos.y, pCreature->pSD->Pos.z))
			{
				const int result = Iter->first;
				UnlockTerritory();
				return result;
			}
		}

		UnlockTerritory();
	}

	return 0;
}

void CTerritoryChecker::ValidateRideTerritory(CCreature *pCreature)
{
	guard;

	if(User *pUser = pCreature->SafeCastUser())
	{
		int nYongmaType = pUser->pSD->nYongmaType;
		if( nYongmaType == 2) //Check for Fly Zone
		{
			if(pUser->pSD->pExData->territoryData.territoryId[FORBIDDEN_FLY_ZONE] != 0)
			{
				if(pUser->pSD->nGetOffTimer == 0)
				{
					pUser->pSocket->SendSystemMessage(SystemMessage::THIS_AREA_CANNOT_BE_ENTERED_WHILE_MOUNTED_ATOP_OF_A_WYVERN___YOU_WILL_BE_DISMOUNTED_FROM_YOUR_WYVERN_IF_YOU_DO_NOT_LEAVE_);
					pUser->pSD->pExData->TimerHandler.AddTimer(CCreatureTimerHandler::USER_DISMOUNT_WYVERN, 5);
					pUser->pSD->nGetOffTimer = 1;
				}
			}
		}else if( nYongmaType == 1 ) //Check for Ride Zone
		{
			if(pUser->pSD->pExData->territoryData.territoryId[FORBIDDEN_RIDE_ZONE] != 0)
			{
				pUser->pSocket->SendSystemMessage(L"You're not allowed to ride a strider here!");
				pUser->GetOff(true);
			}
		}
	}
	unguard;
}

CTerritoryEx *CTerritoryChecker::GetTerritory(int ID)
{
	LockTerritory();
	CTerritoryEx *pResult = FindTerritoryNoLock(ID);
	UnlockTerritory();

	return pResult;
}

bool CTerritoryChecker::CopyNickNameChangeZone(UINT territoryId, GXNickNameZoneCache& output)
{
	output.Clear();

	if(territoryId == 0)
		return false;

	bool result = false;

	LockTerritory();

	CTerritoryEx *pTerritoryEx = FindTerritoryNoLock(static_cast<int>(territoryId));
	if(pTerritoryEx)
	{
		CNickNameChangeTerritory *pTerritory = pTerritoryEx->SafeCastNickNameChange();
		if(pTerritory)
		{
			output.territoryId = territoryId;
			output.color = pTerritory->GetColor();
			output.team = pTerritory->GetTeam();
			output.hidePledge = pTerritory->IsHidePledge() ? TRUE : FALSE;

			const WCHAR *pNickName = pTerritory->GetNickName();
			if(pNickName)
			{
				wcsncpy(output.nickName, pNickName, GX_NICKNAME_ZONE_NAME_MAX - 1);
				output.nickName[GX_NICKNAME_ZONE_NAME_MAX - 1] = 0;
			}

			result = true;
		}
	}

	UnlockTerritory();

	return result;
}


COptimizationTerritory* CTerritoryChecker::GetOptimizationTerritory(User *pUser, int *pTerritoryId)
{
	if(pTerritoryId)
	{
		*pTerritoryId = 0;
	}

	if(!pUser || !pUser->ValidUser())
	{
		return 0;
	}

	COptimizationTerritory *pResult = 0;

	LockTerritory();

	try
	{
		for(map<int, CTerritoryEx*>::iterator Iter = mData.begin(); Iter != mData.end(); Iter++)
		{
			CTerritoryEx *pTerritoryEx = Iter->second;

			if(pTerritoryEx && pTerritoryEx->GetType() == OPTIMIZATION_ZONE)
			{
				if(pTerritoryEx->IsInside(
					pUser->pSD->Pos.x,
					pUser->pSD->Pos.y,
					pUser->pSD->Pos.z
				))
				{
					pResult = pTerritoryEx->SafeCastOptimization();

					if(pResult && pTerritoryId)
					{
						*pTerritoryId = Iter->first;
					}

					break;
				}
			}
		}

		if(!pResult)
		{
			for(map<int, CTerritoryEx*>::iterator Iter = mDynamicData.begin(); Iter != mDynamicData.end(); Iter++)
			{
				CTerritoryEx *pTerritoryEx = Iter->second;

				if(pTerritoryEx && pTerritoryEx->GetType() == OPTIMIZATION_ZONE)
				{
					if(pTerritoryEx->IsInside(
						pUser->pSD->Pos.x,
						pUser->pSD->Pos.y,
						pUser->pSD->Pos.z
					))
					{
						pResult = pTerritoryEx->SafeCastOptimization();

						if(pResult && pTerritoryId)
						{
							*pTerritoryId = Iter->first;
						}

						break;
					}
				}
			}
		}
	}
	catch(...)
	{
		EXCEPTION_LOG;
	}

	UnlockTerritory();

	return pResult;
}

void CTerritoryChecker::SendOptimizationTerritory(User *pUser, COptimizationTerritory *pTerritory)
{
	guard;

	if(!pUser || !pUser->ValidUser() || !pUser->pSocket || !pTerritory)
	{
		unguard;
		return;
	}

	g_CliExt.EnviarWeaponEffectRange(
		pUser->pSocket,
		pTerritory->GetWeaponEffectRange()
	);

	g_CliExt.EnviarProjectileSoulShotHideEnabled(
		pUser->pSocket,
		pTerritory->GetProjectileSoulShotHideEnabled()
	);

	g_CliExt.EnviarSoulShotVisualHideEnabled(
		pUser->pSocket,
		pTerritory->GetSoulShotVisualHideEnabled()
	);

	g_CliExt.EnviarRemoteGL2RenderActorLimit(
		pUser->pSocket,
		pTerritory->GetRemoteGL2RenderActorLimit()
	);

	unguard;
}

void CTerritoryChecker::SendDefaultOptimizationTerritory(User *pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser() || !pUser->pSocket)
	{
		unguard;
		return;
	}

	g_CliExt.EnviarWeaponEffectRange(
		pUser->pSocket,
		GX_CFG_WEAPON_EFFECT_RANGE
	);

	g_CliExt.EnviarProjectileSoulShotHideEnabled(
		pUser->pSocket,
		GX_CFG_PROJECTILE_SOULSHOT_HIDE_ENABLED
	);

	g_CliExt.EnviarSoulShotVisualHideEnabled(
		pUser->pSocket,
		GX_CFG_SOULSHOT_VISUAL_HIDE_ENABLED
	);

	g_CliExt.EnviarRemoteGL2RenderActorLimit(
		pUser->pSocket,
		GX_CFG_REMOTE_GL2_RENDER_ACTOR_LIMIT
	);

	unguard;
}

void CTerritoryChecker::ValidateOptimizationTerritory(User *pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return;
	}

	int currentTerritoryId = 0;
	COptimizationTerritory *pTerritory = GetOptimizationTerritory(pUser, &currentTerritoryId);

	int oldTerritoryId = 0;

	LockTerritory();

	try
	{
		map<UINT, int>::iterator it = m_OptimizationZoneUserMap.find(pUser->nDBID);

		if(it != m_OptimizationZoneUserMap.end())
		{
			oldTerritoryId = it->second;
		}

		if(currentTerritoryId > 0)
		{
			m_OptimizationZoneUserMap[pUser->nDBID] = currentTerritoryId;
		}
		else
		{
			if(it != m_OptimizationZoneUserMap.end())
			{
				m_OptimizationZoneUserMap.erase(it);
			}
		}
	}
	catch(...)
	{
		EXCEPTION_LOG;
	}

	UnlockTerritory();

	if(currentTerritoryId != oldTerritoryId)
	{
		if(currentTerritoryId > 0 && pTerritory)
		{
			SendOptimizationTerritory(pUser, pTerritory);
		}
		else
		{
			SendDefaultOptimizationTerritory(pUser);
		}
	}

	unguard;
}
