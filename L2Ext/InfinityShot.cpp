#include "stdafx.h"
#include "InfinityShot.h"
#include "CreatureAction.h"
#include "DB.h"

CInfinityShot g_InfinityShot;

extern INT32 ActorsCount300;

void CInfinityShot::LoadINI()
{
	const TCHAR* section = _T("InfinityShot");
	m_Enabled = GetPrivateProfileInt(section, _T("Enabled"), 0, g_ConfigFile);
	m_AllowSpiritShotInOlympiad = GetPrivateProfileInt(section, _T("AllowSpiritShotInOlympiad"), 1, g_ConfigFile);
	m_AllowBlessedSpiritShotInOlympiad = GetPrivateProfileInt(section, _T("AllowBlessedSpiritShotInOlympiad"), 0, g_ConfigFile);
	m_AllowSoulShotInOlympiad = GetPrivateProfileInt(section, _T("AllowSoulShotInOlympiad"), 1, g_ConfigFile);
}

void CInfinityShot::Init()
{
	m_Enabled = FALSE;
	LoadINI();
}



bool CInfinityShot::AutoOn(User *pUser, int itemId)
{
	guard;

	if(CItem *pItem = pUser->inventory.GetFirstItemByClassID(itemId))
	{
		UINT etcType = pItem->pII->etcType;
		if(etcType == EtcItemInfinitySoulshot || etcType == EtcItemInfinitySpiritshot || etcType == EtcItemInfinityBlessedSpiritshot)
		{
			if(pItem->pII->etcType == EtcItemInfinitySoulshot || pItem->pSID->nItemID == 1467)
			{
				//check for olympiad
				if(m_AllowSoulShotInOlympiad || !pUser->olympiadUser.IsInside())
				{
					if(pUser->pED->autoInfinitySoulshot[pItem->pII->nCrystalType])
					{
						AutoOff(pUser, pUser->pED->autoInfinitySoulshot[pItem->pII->nCrystalType]);
					}
					pUser->pED->autoInfinitySoulshot[pItem->pII->nCrystalType] = itemId;
				}else
				{
					//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(1508);
					pUser->SendSystemMessage(&msg);
					unguard;
					return true;
				}
			}else if(pItem->pII->etcType == EtcItemInfinitySpiritshot)
			{
				if(m_AllowSpiritShotInOlympiad || !pUser->olympiadUser.IsInside())
				{
					if(pUser->pED->autoInfinitySpiritshot[pItem->pII->nCrystalType])
					{
						AutoOff(pUser, pUser->pED->autoInfinitySpiritshot[pItem->pII->nCrystalType]);
					}
					pUser->pED->autoInfinitySpiritshot[pItem->pII->nCrystalType] = itemId;
				}else
				{
					//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(1508);
					pUser->SendSystemMessage(&msg);
					unguard;
					return true;
				}
			}else if(pItem->pII->etcType == EtcItemInfinityBlessedSpiritshot)
			{
				if(m_AllowBlessedSpiritShotInOlympiad || !pUser->olympiadUser.IsInside())
				{
					if(pUser->pED->autoInfinitySpiritshot[pItem->pII->nCrystalType])
					{
						AutoOff(pUser, pUser->pED->autoInfinitySpiritshot[pItem->pII->nCrystalType]);
					}
					pUser->pED->autoInfinitySpiritshot[pItem->pII->nCrystalType] = itemId;
				}else
				{
					//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(1508);
					pUser->SendSystemMessage(&msg);
					unguard;
					return true;
				}
			}
			//1433	1	a,The automatic use of $s1 has been activated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1433);
			msg.AddItem(itemId);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, itemId, 1);
			TurnOn(pUser, pItem);

			unguard;
			return true;
		}
	}

	unguard;
	return false;
}

void CInfinityShot::AutoOff(User *pUser)
{
	guard;
	for(UINT n=0;n<6;n++)
	{
		if(pUser->pED->autoInfinitySoulshot[n] != 0)
		{
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(pUser->pED->autoInfinitySoulshot[n]);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, pUser->pED->autoInfinitySoulshot[n], 0);
			pUser->pED->autoInfinitySoulshot[n] = 0;
		}
		if(pUser->pED->autoInfinitySpiritshot[n] != 0)
		{
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(pUser->pED->autoInfinitySpiritshot[n]);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, pUser->pED->autoInfinitySpiritshot[n], 0);
			pUser->pED->autoInfinitySpiritshot[n] = 0;
		}
	}
	unguard;
}

bool CInfinityShot::AutoOff(User *pUser, int itemId)
{
	guard;
	for(UINT n=0;n<6;n++)
	{
		if(pUser->pED->autoInfinitySoulshot[n] == itemId)
		{
			pUser->pED->autoInfinitySoulshot[n] = 0;
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(itemId);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, itemId, 0);

			unguard;
			return true;
		}else if(pUser->pED->autoInfinitySpiritshot[n] == itemId)
		{
			pUser->pED->autoInfinitySpiritshot[n] = 0;
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(itemId);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, itemId, 0);

			unguard;
			return true;
		}
	}
	unguard;
	return false;
}

bool CInfinityShot::Activate(User *pUser, CItem *pItem)
{
	guard;
	if(pItem->pII->etcType == EtcItemInfinitySoulshot)
	{
		if(m_AllowSoulShotInOlympiad || !pUser->olympiadUser.IsInside())
		{
			if(pUser->pSD->dSoulshotPower == 0.0)
			{
				if(CSharedItemData *pWD = pUser->GetEquipedWeapon())
				{
					//grade check
					if(CItemInfo *pWI = pWD->GetItemInfo())
					{
						if(pItem->pII->nCrystalType == pWI->nCrystalType)
						{
							if(CSkillInfo *pInfo = g_SkillDB.GetSkillInfo(pItem->pII->itemSkillId, pItem->pII->itemSkillLevel))
							{
								pUser->soulShotInUse = true;
								pUser->soulshotUseTick = GetTickCount();
								pInfo->ActivateSkill(pUser, pUser);
								CHAR buff[512];
								FVector pos = pUser->pSD->Pos;
								int len = Assemble(buff, 512, "cddddddddddd", 0x48, pUser->nObjectID, pUser->nObjectID, pItem->pII->itemSkillId, pItem->pII->itemSkillLevel, 0, 0, (int)pos.x, (int)pos.y, (int)pos.z, 0, 0);

								int distBroadcast = 4096;
								if(pUser->actorCount > ActorsCount300)
									distBroadcast = 500;

								if(pUser->actorCount < 120)
									L2Server::BroadcastToNeighborDist(pUser->nObjectID, &pos, distBroadcast, len, buff);

								//46	1	a,You use $s1.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
//								CSystemMessage msg(46);
//								msg.AddItem(pItem->pSID->nItemID);
//								pUser->SendSystemMessage(&msg);



							int consume = 1;
							if(pUser->inventory.HaveItemByClassID(pItem->pSID->nItemID, pWI->soulshotCount))
								consume = pWI->soulshotCount;

								g_DB.RequestUseItem(pItem,pUser,consume);
								unguard;
								return true;
							}
						}else
						{
							//337	1	a,The soulshot you are attempting to use does not match the grade of your equipped weapon.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
							CSystemMessage msg(337);
							pUser->SendSystemMessage(&msg);
						}
					}else
					{
						g_Log.Add(CLog::Error, "[%s] cannot find item info for index[%d]!", __FUNCTION__, pWD->nItemIndex);
					}
				}else
				{
					//337	1	a,The soulshot you are attempting to use does not match the grade of your equipped weapon.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(337);
					pUser->SendSystemMessage(&msg);
				}
			}
		}else
		{
			//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1508);
			pUser->SendSystemMessage(&msg);
			unguard;
			return false;
		}
	}else if(pItem->pII->etcType == EtcItemInfinitySpiritshot)
	{
		if(m_AllowSpiritShotInOlympiad || !pUser->olympiadUser.IsInside())
		{
			if(pUser->pSD->dSpiritShotPower == 0.0)
			{
				if(CSharedItemData *pWD = pUser->GetEquipedWeapon())
				{
					//grade check
					if(CItemInfo *pWI = pWD->GetItemInfo())
					{
						if(pItem->pII->nCrystalType == pWI->nCrystalType)
						{
							if(CSkillInfo *pInfo = g_SkillDB.GetSkillInfo(pItem->pII->itemSkillId, pItem->pII->itemSkillLevel))
							{
								pUser->spiritShotInUse = true;
								pInfo->ActivateSkill(pUser, pUser);
								CHAR buff[512];
								FVector pos = pUser->pSD->Pos;
								int len = Assemble(buff, 512, "cddddddddddd", 0x48, pUser->nObjectID, pUser->nObjectID, pItem->pII->itemSkillId, pItem->pII->itemSkillLevel, 0, 0, (int)pos.x, (int)pos.y, (int)pos.z, 0, 0);

								int distBroadcast = 4096;
								if(pUser->actorCount > ActorsCount300)
									distBroadcast = 500;

								if(pUser->actorCount < 120)
									L2Server::BroadcastToNeighborDist(pUser->nObjectID, &pos, distBroadcast, len, buff);

								//46	1	a,You use $s1.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
//								CSystemMessage msg(46);
//								msg.AddItem(pItem->pSID->nItemID);
//								pUser->SendSystemMessage(&msg);


							int consume = 1;
							if(pUser->inventory.HaveItemByClassID(pItem->pSID->nItemID, pWI->spiritshotCount))
								consume = pWI->spiritshotCount;

								g_DB.RequestUseItem(pItem,pUser,consume);
								unguard;
								return true;
							}
						}else
						{
							//337	1	a,The soulshot you are attempting to use does not match the grade of your equipped weapon.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
							CSystemMessage msg(337);
							pUser->SendSystemMessage(&msg);
						}
					}else
					{
						g_Log.Add(CLog::Error, "[%s] cannot find item info for index[%d]!", __FUNCTION__, pWD->nItemIndex);
					}
				}else
				{
					//337	1	a,The soulshot you are attempting to use does not match the grade of your equipped weapon.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(337);
					pUser->SendSystemMessage(&msg);
				}
			}
		}else
		{
			//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1508);
			pUser->SendSystemMessage(&msg);
			unguard;
			return false;
		}
	}else if(pItem->pII->etcType == EtcItemInfinityBlessedSpiritshot)
	{
		if(m_AllowBlessedSpiritShotInOlympiad || !pUser->olympiadUser.IsInside())
		{
			if(pUser->pSD->dSpiritShotPower == 0.0)
			{
				if(CSharedItemData *pWD = pUser->GetEquipedWeapon())
				{
					//grade check
					if(CItemInfo *pWI = pWD->GetItemInfo())
					{
						if(pItem->pII->nCrystalType == pWI->nCrystalType)
						{
							if(CSkillInfo *pInfo = g_SkillDB.GetSkillInfo(pItem->pII->itemSkillId, pItem->pII->itemSkillLevel))
							{
								pUser->spiritShotInUse = true;
								pInfo->ActivateSkill(pUser, pUser);
								CHAR buff[512];
								FVector pos = pUser->pSD->Pos;
								int len = Assemble(buff, 512, "cddddddddddd", 0x48, pUser->nObjectID, pUser->nObjectID, pItem->pII->itemSkillId, pItem->pII->itemSkillLevel, 0, 0, (int)pos.x, (int)pos.y, (int)pos.z, 0, 0);

								int distBroadcast = 4096;
								if(pUser->actorCount > ActorsCount300)
									distBroadcast = 500;

								if(pUser->actorCount < 120)
									L2Server::BroadcastToNeighborDist(pUser->nObjectID, &pos, distBroadcast, len, buff);

								//46	1	a,You use $s1.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
//								CSystemMessage msg(46);
//								msg.AddItem(pItem->pSID->nItemID);
//								pUser->SendSystemMessage(&msg);

								int consume = 1;
								if(pUser->inventory.HaveItemByClassID(pItem->pSID->nItemID, pWI->spiritshotCount))
									consume = pWI->spiritshotCount;

								g_DB.RequestUseItem(pItem,pUser,consume);
								unguard;
								return true;
							}
						}else
						{
							//337	1	a,The soulshot you are attempting to use does not match the grade of your equipped weapon.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
							CSystemMessage msg(337);
							pUser->SendSystemMessage(&msg);
						}
					}else
					{
						g_Log.Add(CLog::Error, "[%s] cannot find item info for index[%d]!", __FUNCTION__, pWD->nItemIndex);
					}
				}else
				{
					//337	1	a,The soulshot you are attempting to use does not match the grade of your equipped weapon.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(337);
					pUser->SendSystemMessage(&msg);
				}
			}
		}else
		{
			//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1508);
			pUser->SendSystemMessage(&msg);
			unguard;
			return false;
		}
	}
	unguard;
	return false;
}

bool CInfinityShot::TurnOn(User *pUser, CItem *pItem)
{
	return CreatureAction::UseItem(pUser, pItem, FALSE);
}


/**/
bool CInfinityShot::AutoOn_Normal(User *pUser, int itemId)
{
	guard;

	if(CItem *pItem = pUser->inventory.GetFirstItemByClassID(itemId))
	{
		UINT itemId = pItem->pSID->nItemID;
		//UINT etcType = pItem->pII->etcType;
		if( (itemId > 1462 && itemId < 1468) || itemId == 5789 || itemId == 1835 || (itemId > 2508 && itemId < 2515) || itemId == 5790 || (itemId > 3946 && itemId < 3953) )
		{
			if( (itemId > 1462 && itemId < 1468) || itemId == 5789 || itemId == 1835 )
			{
				//check for olympiad
				if(m_AllowSoulShotInOlympiad || !pUser->olympiadUser.IsInside())
				{
					if(pUser->pED->autoInfinitySoulshot_2[pItem->pII->nCrystalType])
					{
						AutoOff_Normal(pUser, pUser->pED->autoInfinitySoulshot_2[pItem->pII->nCrystalType]);
					}
					pUser->pED->autoInfinitySoulshot_2[pItem->pII->nCrystalType] = itemId;
				}else
				{
					//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(1508);
					pUser->SendSystemMessage(&msg);
					unguard;
					return true;
				}
			}else if( (itemId > 2508 && itemId < 2515) || itemId == 5790 )
			{
				if(m_AllowSpiritShotInOlympiad || !pUser->olympiadUser.IsInside())
				{
					if(pUser->pED->autoInfinitySpiritshot_2[pItem->pII->nCrystalType])
					{
						AutoOff_Normal(pUser, pUser->pED->autoInfinitySpiritshot_2[pItem->pII->nCrystalType]);
					}
					pUser->pED->autoInfinitySpiritshot_2[pItem->pII->nCrystalType] = itemId;
				}else
				{
					//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(1508);
					pUser->SendSystemMessage(&msg);
					unguard;
					return true;
				}
			}else if(itemId > 3946 && itemId < 3953)
			{
				if(m_AllowBlessedSpiritShotInOlympiad || !pUser->olympiadUser.IsInside())
				{
					if(pUser->pED->autoInfinitySpiritshot_2[pItem->pII->nCrystalType])
					{
						AutoOff_Normal(pUser, pUser->pED->autoInfinitySpiritshot_2[pItem->pII->nCrystalType]);
					}
					pUser->pED->autoInfinitySpiritshot_2[pItem->pII->nCrystalType] = itemId;
				}else
				{
					//1508	1	a,You cannot use that item in a Grand Olympiad Games match.\0	0	79	9B	B0	FF	a,ItemSound3.sys_shortage\0	a,	0	0	0	0	0	a,	a,none\0
					CSystemMessage msg(1508);
					pUser->SendSystemMessage(&msg);
					unguard;
					return true;
				}
			}
			//1433	1	a,The automatic use of $s1 has been activated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1433);
			msg.AddItem(itemId);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, itemId, 1);
			TurnOn(pUser, pItem);

			unguard;
			return true;
		}
	}

	unguard;
	return false;
}

void CInfinityShot::AutoOff_Normal(User *pUser)
{
	guard;
	for(UINT n=0;n<6;n++)
	{
		if(pUser->pED->autoInfinitySoulshot_2[n] != 0)
		{
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(pUser->pED->autoInfinitySoulshot_2[n]);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, pUser->pED->autoInfinitySoulshot_2[n], 0);
			pUser->pED->autoInfinitySoulshot_2[n] = 0;
		}
		if(pUser->pED->autoInfinitySpiritshot[n] != 0)
		{
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(pUser->pED->autoInfinitySpiritshot_2[n]);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, pUser->pED->autoInfinitySpiritshot_2[n], 0);
			pUser->pED->autoInfinitySpiritshot_2[n] = 0;
		}
	}
	unguard;
}

bool CInfinityShot::AutoOff_Normal(User *pUser, int itemId)
{
	guard;
	for(UINT n=0;n<6;n++)
	{
		if(pUser->pED->autoInfinitySoulshot_2[n] == itemId)
		{
			pUser->pED->autoInfinitySoulshot_2[n] = 0;
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(itemId);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, itemId, 0);

			unguard;
			return true;
		}else if(pUser->pED->autoInfinitySpiritshot_2[n] == itemId)
		{
			pUser->pED->autoInfinitySpiritshot_2[n] = 0;
			//1434	1	a,The automatic use of $s1 has been deactivated.\0	0	79	9B	B0	FF	a,	a,	0	0	0	0	0	a,	a,none\0
			CSystemMessage msg(1434);
			msg.AddItem(itemId);
			pUser->SendSystemMessage(&msg);
			pUser->pSocket->Send("chdd", 0xFE, 0x12, itemId, 0);

			unguard;
			return true;
		}
	}
	unguard;
	return false;
}
