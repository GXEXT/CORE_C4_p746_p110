#pragma once
// Derived from Source-110/L2Ext/OpCodes.h. 0xff means unavailable on C4.
namespace Wire110 {
static const unsigned char Client[] = {
    0x09, // 00 Logout
    0x0A, // 01 Attack
    0xFF, // 02 Say		(not used)
    0x4D, // 03 RequestStartPledgeWar
    0x4E, // 04 RequestReplyStartPledgeWar
    0x4F, // 05 RequestStopPledgeWar
    0x50, // 06 RequestReplyStopPledgeWar
    0x51, // 07 RequestSurrenderPledgeWar
    0x52, // 08 RequestReplySurrenderPledgeWar
    0x53, // 09 RequestSetPledgeCrest
    0x54, // 0A TestPledgeCrest			(gues)
    0x55, // 0B RequestGiveNickName
    0x0B, // 0C CharacterCreate
    0x0C, // 0D CharacterDelete
    0x00, // 0E SendProtocolVersion
    0x01, // 0F MoveBackwardToLocation
    0x02, // 10 Say
    0x03, // 11 EnterWorld
    0x0D, // 12 CharacterSelect
    0x0E, // 13 NewCharacter
    0x0F, // 14 ItemList
    0xFF, // 15 DummyPacket
    0x11, // 16 RequestUnEquipItem
    0x12, // 17 RequestDropItem 0x17 RequestDropItemFromPet (?)
    0x13, // 18 GetItem (not used any more?)
    0x14, // 19 UseItem
    0x15, // 1A TradeRequest
    0x16, // 1B AddTradeItem 2b
    0x17, // 1C TradeDone
    0xFF, // 1D DummyPacket
    0xFF, // 1E DummyPacket
    0x04, // 1F Action
    0xFF, // 20 DummyPacket
    0xFF, // 21 DummyPacket
    0x20, // 22 RequestLinkHtml
    0x21, // 23 RequestBypassToServer
    0x22, // 24 RequestBBSwrite
    0x23, // 25 RequestCreatePledge
    0x24, // 26 RequestJoinPledge
    0x25, // 27 RequestAnswerJoinPledge
    0x26, // 28 RequestWithDrawalPledge
    0x27, // 29 RequestOustPledgeMember
    0xFF, // 2A DummyPacket
    0x08, // 2B RequestAuthLogin
    0x8C, // 2C RequestGetItemFromPet
    0x8D, // 2D DropItemFromPet				(gues)(gone?)
    0x8E, // 2E RequestAllyInfo
    0x72, // 2F RequestCrystallizeItem
    0x73, // 30 RequestPrivateStoreManageSell
    0x74, // 31 SetPrivateStoreListSell
    0x75, // 32 RequestPrivateStoreManageCancel (gone?)
    0x1A, // 33 RequestTeleport
    0x1B, // 34 SocialAction
    0x1C, // 35 ChangeMoveType   not used any more RequestActionUse instead
    0x1D, // 36 ChangeStopType   not used any more RequestActionUse instead
    0x1E, // 37 RequestSellItem
    0x2E, // 38 RequestMagicSkillList (Yes its 3F on Purpose! :))
    0x2F, // 39 RequestMagicSkillUse
    0x30, // 3A Appearing
    0x31, // 3B SendWareHouseDepositList
    0x32, // 3C SendWareHouseWithDrawList
    0x33, // 3D RequestShortCutReg
    0x34, // 3E RequestShortCutUse
    0x35, // 3F RequestShortCutDel
    0x1F, // 40 RequestBuyItem
    0x28, // 41 RequestDismissPledge
    0x29, // 42 RequestJoinParty
    0x2A, // 43 RequestAnswerJoinParty
    0x2B, // 44 RequestWithDrawalParty
    0x2C, // 45 RequestOustPartyMember
    0x2D, // 46 RequestDismissParty
    0x36, // 47 CannotMoveAnymore			(gone)
    0x37, // 48 RequestTargetCancel
    0x38, // 49 Say2
    0xFF, // 4A DummyPacket
    0x3A, // 4B SetPartyMemberListOpen
    0x3B, // 4C SetPartyMemberListClose
    0x3C, // 4D RequestPledgeMemberList
    0x3D, // 4E ShowPledgeMemberListClose	(gone)
    0x3E, // 4F RequestMagicList			(gone)
    0x3F, // 50 RequestSkillList
    0x40, // 51 ShowPledgeInfo (gues?)
    0x41, // 52 MoveWithDelta
    0x42, // 53 GetOnVehicle
    0x43, // 54 GetOffVehicle
    0x44, // 55 AnswerTradeRequest
    0x45, // 56 RequestActionUse
    0x46, // 57 RequestRestart
    0x47, // 58 RequestSiegeInfo
    0x48, // 59 ValidatePosition
    0x49, // 5A RequestSEKCustom
    0x4A, // 5B StartRotating
    0x4B, // 5C FinishRotating
    0xFF, // 5D DummyPacket
    0x57, // 5E RequestShowboard
    0x58, // 5F RequestEnchantItem
    0x59, // 60 RequestDestroyItem
    0xFF, // 61 DummyPacket
    0x63, // 62 RequestQuestList
    0x64, // 63 RequestDestroyQuest
    0x65, // 64 DestroyQuestOld
    0x66, // 65 RequestPledgeInfo
    0x67, // 66 RequestPledgeExtendedInfo
    0x68, // 67 RequestPledgeCrest
    0xFF, // 68 DummyPacket
    0xFF, // 69 DummyPacket ->RequestSurrenderPersonally (NEW)
    0x60, // 6A RequestFriendList
    0xCC, // 6B RequestSendFriendMsg
    0xCD, // 6C RequestShowMiniMap
    0xCE, // 6D MSN dialogs so that you dont see them in the console.
    0xCF, // 6E Reload
    0xBC, // 6F RequestHennaEquip
    0xBD, // 70 HennaUnequipList			(gues)
    0xBE, // 71 HennaUnequipInfo			(gues)
    0xBF, // 72 HennaUnequip
    0x6B, // 73 RequestAquireSkillInfo
    0x5B, // 74 SendBypassBuildCmd
    0x5C, // 75 MoveToLocationInVehicle
    0x5D, // 76 CannotMoveAnymoreInVehicle
    0x5E, // 77 RequestFriendInvite
    0x5F, // 78 RequestFriendAddReply
    0x60, // 79 
    0x61, // 7A RequestFriendDel
    0x62, // 7B CharacterRestore
    0x6C, // 7C RequestAquireSkill
    0x6D, // 7D RequestRestartPoint
    0x6E, // 7E RequestGMCommand
    0x6F, // 7F RequestPartyMatchConfig
    0x70, // 80 RequestPartyMatchList
    0x71, // 81 RequestPartyMatchDetail
    0x69, // 82 RequestSurrenderPersonally	(gone)
    0x79, // 83 SendPrivateStoreBuyBuyList
    0x7A, // 84 ReviveReply
    0x7B, // 85 RequestTutorialLinkHtml
    0x7C, // 86 RequestTutorialPassCmdToServer
    0x7D, // 87 RequestTutorialQuestionMark
    0x7E, // 88 RequestTutorialClientEvent
    0x7F, // 89 RequestPetition
    0x80, // 8A RequestPetitionCancel
    0x81, // 8B RequestGMList
    0x82, // 8C RequestJoinAlly
    0x83, // 8D RequestAnswerJoinAlly
    0x84, // 8E RequestWithdrawAlly
    0x85, // 8F RequestOustAlly
    0x86, // 90 RequestDismissAlly
    0x87, // 91 RequestSetAllyCrest
    0x88, // 92 RequestAllyCrest
    0x89, // 93 RequestChangePetName
    0x8A, // 94 RequestPetUseItem
    0x8B, // 95 RequestGiveItemToPet
    0x76, // 96 RequestPrivateStoreQuitSell
    0x77, // 97 SetPrivateStoreMsg (sell i gues)
    0x8F, // 98 RequestPetGetItem
    0x90, // 99 RequestPrivateStoreList[Manage]  (gues)
    0x91, // 9A SetPrivateStoreListBuy
    0x9B, // 9B ReplyStopAllianceWar ->OLD: RequestPrivateStoreBuyManageCancel was 0x92
    0x93, // 9C RequestPrivateStoreBuyQuit
    0x94, // 9D SetPrivateStoreBuyMsg
    0x95, // 9E RequestPrivateStoreBuyList (gues)
    0x96, // 9F RequestPrivateStoreSell
    0x97, // A0 SendTimeCheckPacket
    0xFF, // A1 StartAllianceWar
    0xFF, // A2 ReplyStartAllianceWar
    0xFF, // A3 StopAllianceWar
    0xFF, // A4 ReplyStopAllianceWar
    0xFF, // A5 SurrenderAllianceWar
    0x9D, // A6 RequestSkillCoolTime
    0x9E, // A7 RequestPackageSendableItemList
    0x9F, // A8 RequestPackageSend
    0xA0, // A9 RequestBlock
    0xA1, // AA RequestCastleSiegeInfo
    0xA2, // AB RequestCastleSiegeAttackerList
    0xA3, // AC RequestSiegeDefenderList
    0xA4, // AD RequestJoinCastleSiege
    0xA5, // AE RequestConfirmCastleSiegeWaitingList
    0xA6, // AF RequestSetCastleSiegeTime
    0xA7, // B0 RequestMultiSellChoose
    0xA8, // B1 NetPing
    0xA9, // B2 RemainTime
    0xAA, // B3 RequestUserCommand
    0xAB, // B4 SnoopQuit
    0xAC, // B5 RequestRecipeBookOpen
    0xAD, // B6 equestRecipeBookDestroy
    0xAE, // B7 RequestRecipeItemMakeInfo
    0xAF, // B8 RequestRecipeItemMakeSelf
    0xB0, // B9 RequestRecipeShopManageList
    0xB1, // BA RequestRecipeShopMessageSet
    0xB2, // BB RequestRecipeShopListSet
    0xB3, // BC RequestRecipeShopManageQuit
    0xB4, // BD RequestRecipeShopCancel
    0xB5, // BE RequestRecipeShopMakeInfo
    0xB6, // BF RequestRecipeShopMakeItem
    0xB7, // C0 RequestRecipeShopManagePrev
    0xB8, // C1 ObserverReturn
    0xB9, // C2 RequestEvaluate
    0xBA, // C3 RequestHennaList
    0xBB, // C4 RequestHennaItemInfo
    0xC4, // C5 BuySeed
    0xC5, // C6 ConfirmDialog
    0xC6, // C7 RequestWearItem
    0xC7, // C8 RequestSSQStatus
    0xC8, // C9 PetitionVote
    0xC9, // CA PledgeWarInfo				(gone)(gues)
    0xCA, // CB GameGuardReply
    0xC0, // CC RequestPledgePower (Clan Privileges)
    0xC1, // CD RequestMakeMacro
    0xC2, // CE RequestDeleteMacro
    0xC3, // CF SellProcure
    0xD0, // D0 UserEx
};
static const unsigned char Server[] = {
    0x2E, // 00 VersionCheck
    0x2F, // 01 MoveToLocation
    0x30, // 02 NPC Say
    0x31, // 03 CharInfo
    0x32, // 04 User Info
    0x33, // 05 Attack
    0x00, // 06 Die
    0x01, // 07 Revive
    0x02, // 08 AttackOutOfRange
    0x03, // 09 AttackInCoolTime
    0x04, // 0A AttackDeadTarget
    0x05, // 0B Spawn Item
    0x16, // 0C Drop Item
    0x17, // 0D Get Item
    0x18, // 0E Status Update
    0x19, // 0F NPC HTML Message
    0x06, // 10 SellList
    0x07, // 11 BuyList
    0x08, // 12 DeleteObject
    0x09, // 13 CharacterSelectionInfo
    0x0A, // 14 LoginFail
    0x0B, // 15 CharacterSelected
    0x0C, // 16 NpcInfo
    0x0D, // 17 NewCharacterSucess
    0x0E, // 18 NewCharacterFail
    0x0F, // 19 CharacterCreatesuccess
    0x10, // 1A CharacterCreateFail
    0x11, // 1B ItemList
    0x12, // 1C SunRise
    0x13, // 1D SunSet 2d
    0x14, // 1E TradeStart
    0x15, // 1F TradeStartOk
    0x1A, // 20 TradeOwnAdd
    0x1B, // 21 TradeOtherAdd
    0x1C, // 22 TradeDone
    0x1D, // 23 CharacterDeletesuccess
    0x1E, // 24 CharacterDeleteFail
    0x1F, // 25 ActionFail
    0x20, // 26 SeverClose
    0x21, // 27 InventoryUpdate
    0x22, // 28 TeleportToLocaton
    0x23, // 29 TargetSelected
    0x24, // 2A TargetUnselecte
    0x25, // 2B AutoAttackStart
    0x26, // 2C AutoAttackStop
    0x27, // 2D SocialAction
    0x28, // 2E ChangeMoveType
    0x29, // 2F ChangeWaitType
    0x2A, // 30 ManagePledgePowr
    0x2B, // 31 CreatePledge
    0x2C, // 32 AskJoinPledge
    0x2D, // 33 JoinPledge
    0x34, // 34 WithdrawalPledge
    0x35, // 35 OustPledgeMembe
    0x36, // 36 SetOustPledgeMeber
    0x37, // 37 DismissPledge
    0x38, // 38 SetDismissPledge
    0x39, // 39 AskJoinParty
    0x3A, // 3A JoinParty
    0x3B, // 3B WithdrawalParty
    0x3C, // 3C OustPartyMember
    0x3D, // 3D SetOustPartyMemer
    0x3E, // 3E DismissParty
    0x3F, // 3F SetDismissParty
    0x40, // 40 MagicAndSkillList
    0x41, // 41 WareHouseDeposiList
    0x42, // 42 WareHouseWithdrwList
    0x43, // 43 WareHouseDone
    0x44, // 44 ShortCutRegister
    0x45, // 45 ShortCutInit
    0x46, // 46 ShortCutDelete
    0x47, // 47 StopMove
    0x48, // 48 MagicSkillUse
    0x49, // 49 MagicSkillCanceed
    0x4A, // 4A Say2
    0x4B, // 4B EquipUpdate
    0x4C, // 4C DoorInfo
    0x4D, // 4D DoorStatusUpdate
    0x4E, // 4E PartySmallWindowAll
    0x4F, // 4F PartySmallWindowAdd
    0x50, // 50 PartySmallWindowDeleteAll
    0x51, // 51 PartySmallWindowDelete
    0x52, // 52 PartySmallWindowUpdate
    0x5A, // 53 PledgeShowMembeListAll
    0x5B, // 54 PledgeShowMembeListUpdate
    0x5C, // 55 PledgeShowMembeListAdd
    0x5D, // 56 PledgeShowMembeListDelete
    0x5E, // 57 MagicList
    0x5F, // 58 SkillList
    0x60, // 59 VehicleInfo
    0x6C, // 5A VehicleDeparture
    0x6D, // 5B VehicleCheckLoction
    0x6E, // 5C GetOnVehicle
    0x6F, // 5D GetOffVehicle
    0x70, // 5E TradeRequest
    0x71, // 5F RestartResponse
    0x72, // 60 MoveToPawn
    0x79, // 61 ValidateLocation
    0x7A, // 62 StartRotating
    0x61, // 63 FinishRotating
    0x62, // 64 SystemMessage
    0x63, // 65 StartPledgeWar
    0x64, // 66 ReplyStartPledgWar
    0x65, // 67 StopPledgeWar
    0x66, // 68 ReplyStopPledgeWar
    0x67, // 69 SurrenderPledgeWar
    0x68, // 6A ReplySurrenderPedgeWar
    0x69, // 6B SetPledgeCrest
    0x6A, // 6C PledgeCrest
    0x6B, // 6D SetupGauge
    0x7B, // 6E ShowBoard
    0x7C, // 6F ChooseInventoryItem
    0x7D, // 70 Dummy
    0x7E, // 71 MoveToLocationIVehicle
    0x7F, // 72 StopMoveInVehice
    0x80, // 73 ValidateLocatioInVehicle
    0x81, // 74 TradeUpdate
    0x53, // 75 TradePressOwnOk
    0x54, // 76 MagicSkillLaunced
    0x55, // 77 FriendAddRequesResult
    0x56, // 78 FriendAdd
    0x57, // 79 FriendRemove
    0x58, // 7A FriendList
    0x59, // 7B FriendStatus
    0x82, // 7C TradePressOtherOk
    0x83, // 7D FriendAddRequest
    0x84, // 7E LogOutOk
    0x85, // 7F AbnormalStatusUdate
    0x86, // 80 QuestList
    0x87, // 81 EnchantResult
    0x88, // 82 PledgeShowMembeListDeleteAll
    0x89, // 83 PledgeInfo
    0x8A, // 84 PledgeExtendedInfo
    0x8B, // 85 SurrenderPersonlly
    0x8C, // 86 Ride
    0x8D, // 87 unk
    0x8E, // 88 PledgeShowInfoUdate
    0x8F, // 89 ClientAction
    0xFE, // 8A AcquireSkillList
    0x91, // 8B AcquireSkillInfo
    0x92, // 8C ServerObjectInfo
    0x93, // 8D GMHide
    0x94, // 8E AcquireSkillDone
    0x95, // 8F GMViewCharacterInfo
    0x96, // 90 GMViewPledgeInfo
    0x97, // 91 GMViewSkillInfo
    0x98, // 92 GMViewMagicInfo
    0x99, // 93 GMViewQuestInfo
    0x9A, // 94 GMViewItemList
    0x9B, // 95 GMViewWarehouseithdrawList
    0x9C, // 96 ListPartyWating
    0x9D, // 97 PartyRoomInfo
    0x9E, // 98 PlaySound
    0x9F, // 99 StaticObject
    0xA0, // 9A PrivateStoreMangeListSell
    0xA1, // 9B PrivateStoreList
    0xA2, // 9C PrivateStoreMsg
    0xA3, // 9D ShowMinimap
    0xA4, // 9E ReviveRequest
    0xA5, // 9F AbnormalVisualEfect
    0xA6, // A0 TutorialShowHtml
    0xA7, // A1 TutorialShowQuetionMark
    0xA8, // A2 TutorialEnableCientEvent
    0xA9, // A3 TutorialCloseHtml
    0xAA, // A4 ShowRadar
    0xB8, // A5 DeleteRadar
    0xB9, // A6 MyTargetSelected
    0xBA, // A7 PartyMemberPosition
    0xBB, // A8 AskJoinAlliance
    0xBC, // A9 JoinAlliance
    0xAB, // AA WithdrawAlliance
    0xAC, // AB OustAllianceMemerPledge
    0xAD, // AC DismissAlliance
    0xAE, // AD SetAllianceCrest
    0xAF, // AE AllianceCrest
    0xB0, // AF ServerCloseSocket
    0xB1, // B0 PetStatusShow
    0xB2, // B1 PetInfo
    0xB3, // B2 PetItemList
    0xB4, // B3 PetInventoryUpdate
    0xB5, // B4 AllianceInfo
    0xB6, // B5 PetStatusUpdate
    0xB7, // B6 PetDelete
    0xBD, // B7 PrivateStoreBuyManageList
    0xBE, // B8 PrivateStoreBuyList
    0xBF, // B9 PrivateStoreBuyMsg
    0xC0, // BA VehicleStart
    0xC1, // BB RequestTimeCheck
    0xC2, // BC StartAllianceWar
    0xC3, // BD ReplyStartAlliaceWar
    0xC4, // BE StopAllianceWar
    0xC5, // BF ReplyStopAllianeWar
    0xC6, // C0 SurrenderAllianeWar
    0xC7, // C1 SkillCoolTime
    0xC8, // C2 PackageToList
    0xD2, // C3 PackageSendableList
    0xD3, // C4 EarthQuake
    0xD4, // C5 FlyToLoaction
    0xD5, // C6 BlockList
    0xD6, // C7 SpecialCamera
    0xD7, // C8 NormalCamera
    0xC9, // C9 CastleSiegeInfo
    0xCA, // CA CastleSiegeAttakerList
    0xCB, // CB CastleSiegeDefederList
    0xCC, // CC NickNameChanged
    0xCD, // CD PledgeStatusChaged
    0xCE, // CE RelationChanged
    0xCF, // CF EventTrigger
    0xD0, // D0 MultiSellList
    0xD1, // D1 SetSummonRemainTime
    0xD8, // D2 SkillRemainSec
    0xD9, // D3 NetPing
    0xDA, // D4 Dice
    0xDB, // D5 Snoop
    0xDC, // D6 RecipeBookItemList
    0xDD, // D7 RecipeItemMakeInfo
    0xDE, // D8 RecipeShopManagList
    0xDF, // D9 RecipeShopSellList
    0xE0, // DA RecipeShopItemInfo
    0xE1, // DB RecipeShopMsg
    0xE2, // DC ShowCalc
    0xE3, // DD MonRaceInfo
    0xEA, // DE ShowTownMap
    0xEB, // DF ObserverStart
    0xEC, // E0 ObserverEnd
    0xED, // E1 ChairSit
    0xEE, // E2 HennaEquipList
    0xE4, // E3 HennaItemInfo
    0xE5, // E4 HennaInfo
    0xE6, // E5 HennaUnequipList
    0xE7, // E6 HennaUnequipInfo
    0xE8, // E7 MacroList
    0xE9, // E8 BuyListSeed
    0xEF, // E9 SellListProcure
    0xF0, // EA GMHennaInfo
    0xF1, // EB RadarControl
    0xF2, // EC ClientSetTime
    0xF3, // ED ConfirmDlg
    0xF4, // EE PartySpelled
    0xF5, // EF ShopPreviewList
    0xF6, // F0 ShopPreviewInfo
    0xF7, // F1 CameraMode
    0xF8, // F2 ShowXMasSeal
    0xF9, // F3 EtcStatusUpdate
    0xFA, // F4 ShortBuffStatusUpdate
    0xFB, // F5 SSQStatus
    0xFC, // F6 PetitionVote
    0xFD, // F7 AgitDecoInfo
    0x73, // F8 SSQInfo
    0x74, // F9 GameGuardQuery
    0x75, // FA L2FriendList
    0x76, // FB L2Friend
    0x77, // FC L2FriendStatus
    0x78, // FD L2FriendSay
    0xFE, // FE UserEx
};
static const unsigned char Hello110[] = {
			0x09, 0x07, 0x54, 0x56, 0x03, 0x09, 0x0B, 0x01, 0x07, 0x02, 0x54, 0x54, 0x56, 0x07, 0x00, 0x02, 0x55, 0x56, 0x00, 0x51, //20
			0x00, 0x53, 0x57, 0x04, 0x07, 0x55, 0x08, 0x54, 0x01, 0x07, 0x01, 0x53, 0x00, 0x56, 0x55, 0x56, 0x01, 0x06, 0x05, 0x04,
			0x51, 0x03, 0x08, 0x51, 0x08, 0x51, 0x56, 0x04, 0x54, 0x06, 0x55, 0x08, 0x02, 0x09, 0x51, 0x56, 0x01, 0x53, 0x06, 0x55,
			0x04, 0x53, 0x00, 0x56, 0x56, 0x53, 0x01, 0x09, 0x02, 0x09, 0x01, 0x51, 0x54, 0x51, 0x09, 0x55, 0x56, 0x09, 0x03, 0x04,
			0x07, 0x05, 0x55, 0x04, 0x06, 0x55, 0x04, 0x06, 0x09, 0x04, 0x51, 0x01, 0x08, 0x08, 0x06, 0x05, 0x52, 0x06, 0x04, 0x01,
			0x07, 0x54, 0x03, 0x06, 0x52, 0x55, 0x06, 0x55, 0x55, 0x51, 0x01, 0x02, 0x04, 0x54, 0x03, 0x55, 0x54, 0x01, 0x57, 0x51,
			0x55, 0x05, 0x52, 0x05, 0x54, 0x07, 0x51, 0x51, 0x55, 0x07, 0x02, 0x53, 0x53, 0x00, 0x52, 0x05, 0x52, 0x07, 0x01, 0x54,
			0x00, 0x03, 0x05, 0x05, 0x08, 0x06, 0x05, 0x05, 0x06, 0x03, 0x00, 0x0D, 0x08, 0x01, 0x07, 0x09, 0x03, 0x51, 0x03, 0x07,
			0x53, 0x09, 0x51, 0x06, 0x07, 0x54, 0x0A, 0x50, 0x56, 0x02, 0x52, 0x04, 0x05, 0x55, 0x51, 0x02, 0x53, 0x00, 0x08, 0x54,
			0x04, 0x52, 0x56, 0x06, 0x02, 0x09, 0x00, 0x08, 0x03, 0x53, 0x56, 0x01, 0x05, 0x00, 0x55, 0x06, 0x08, 0x56, 0x04, 0x0D,
			0x06, 0x07, 0x52, 0x06, 0x07, 0x04, 0x0A, 0x06, 0x01, 0x04, 0x54, 0x04, 0x00, 0x05, 0x02, 0x04, 0x54, 0x00, 0x09, 0x52,
			0x53, 0x05, 0x04, 0x01, 0x04, 0x05, 0x05, 0x01, 0x52, 0x51, 0x52, 0x0D, 0x06, 0x51, 0x08, 0x09, 0x54, 0x53, 0x00, 0x0D, 
			0x01, 0x02, 0x03, 0x54, 0x53, 0x01, 0x05, 0x03, 0x08, 0x56, 0x54, 0x07, 0x02, 0x54, 0x0B, 0x06, 0xA6, 0x23, 0xF4, 0xFE
		};
}
