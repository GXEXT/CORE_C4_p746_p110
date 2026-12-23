#pragma once

#include "DBSocket.h"
#include "TerritoryData.h"
#include <map>

const int MAX_EQUIPMENT_SLOTS = 18;

enum PvPState
{
	StatePrepare = 0,
	StateRegistration = 1,
	StatePrepararInicioTorneo = 2,
	StateCountDown = 3,
	StateFight = 4,
	StateFinish = 5,
	StateDelete = 6,
	StateGenerarFixture = 7,
	StateRegistrationAutomatico = 8,
	StateNone = 99,
};

enum PvPEventCategorias
{
	CategoryAmateur = 0,
	CategorySegunda = 1,
	CategoryPrimera = 2,
	CategoryMaster = 3,
	CategoryAll = 30,
};

enum PvPMatchType
{
	PvPMatchNone = 0,
	PvPMatchNormal = 1,
	PvPMatchSemiFinal = 2,
	PvPMatchThirdPlace = 3,
	PvPMatchFinal = 4,
};

struct PVPUser
{
	INT32 charId;
	wstring Hwid;
	INT32 pos;
	INT32 ronda;
	BOOL descalificado;
	INT32 puesto;
	BOOL semifinalLoser;

	PVPUser()
	{
		charId = 0;
		pos = 0;
		ronda = 1;
		descalificado = FALSE;
		puesto = 0;
		semifinalLoser = FALSE;
	}
};

struct PvPTournamentRankInfo
{
	std::wstring charName;
	INT32 points;

	PvPTournamentRankInfo()
	{
		points = 0;
	}
};

struct PvPTournamentRankRow
{
	INT32 charId;
	std::wstring charName;
	INT32 points;

	PvPTournamentRankRow()
	{
		charId = 0;
		points = 0;
	}
};

struct PvPTournamentScheduleTime
{
	INT32 hour;
	INT32 minute;

	PvPTournamentScheduleTime()
	{
		hour = 0;
		minute = 0;
	}
};

class PvPEvents : public CThreadSafe
{
	CSLock m_Lock;

	std::vector<std::pair<std::wstring, PVPUser> > m_usersRegister;
	std::vector<std::pair<std::wstring, PVPUser> > m_usersRounds;
	std::vector<std::pair<std::wstring, PVPUser> > m_usersGrillaClientes;

	std::map<INT32, PvPTournamentRankInfo> m_tournamentPoints;
	std::wstring m_tournamentPointsFile;
	std::wstring m_tournamentRankingHtml;
	std::wstring m_tournamentRankingPlaceholder;
	INT32 m_tournamentRankingTopCount;
	INT32 m_tournamentRankEnabled;
	INT32 m_tournamentRankPointsPerWin; // compatibilidad vieja: ya no se usa para ranking final
	INT32 m_tournamentRankPointsFirst;
	INT32 m_tournamentRankPointsSecond;
	INT32 m_tournamentRankPointsThird;
	INT32 m_tournamentRankPointsFourth;
	INT32 m_tournamentRankPointsParticipation;

	BOOL m_scheduleEnabled;
	BOOL m_scheduleDayFlag[7];
	std::vector<PvPTournamentScheduleTime> m_scheduleTimes;
	INT32 m_lastScheduleYear;
	INT32 m_lastScheduleYDay;
	INT32 m_lastScheduleMinute;

	std::vector<std::wstring> m_thirdPlacePlayers;

	bool enableRegister;
	bool HwidDetect;
	int maxPlayers;
	int minPlayers;
	int MinLevel;
	int registeredPlayers;
	int TorneoCategoria;
	int Ronda;
	bool sumarpuntos_torneo;
	bool MostrarAnnounces;

	bool registroAutomatico;

	int inscripcionItemId;
	int inscripcionItemCount;

	// Compatibilidad con la configuracion vieja: premioItemId/premioItemCount = premio de 1er puesto.
	int premioItemId;
	int premioItemCount;

	// Premios nuevos por puesto y participacion.
	int premio1ItemId;
	int premio1ItemCount;
	int premio2ItemId;
	int premio2ItemCount;
	int premio3ItemId;
	int premio3ItemCount;
	int premio4ItemId;
	int premio4ItemCount;
	int premioParticipacionItemId;
	int premioParticipacionItemCount;

	wstring inscripcionItemName;
	wstring premioItemName;

	wstring inscripcionItemIcon;
	wstring premioItemIcon;

	wstring fightStartRemindMsg;
	wstring fightStartRemindMsg2;

	wstring RegistrationStartMessage1;
	wstring RegistrationStartMessage2;
	wstring RegistrationRemindMessage;
	wstring RegistrationEndMessage;
	wstring EndMessage;
	wstring RegistratrionNontEnoughParticipants;
	wstring PreparationStartMessage;
	wstring PreparationRemindMessage;

	wstring NingunoDeLosPeronajesOnlineMsg;
	wstring PeronajesCharNo1OnlineMsg;
	wstring PeronajesCharNo2OnlineMsg;
	wstring PaseLibreMsg;
	wstring ProximaPeleaMsg;
	wstring HaGanadoLaPeleaMsg;
	wstring HaSalidoCampeonMsg;
	wstring PDescalificadoPor1HwidMsg;
	wstring PDescalificadoPor2HwidMsg;
	wstring HaGanadoLaPeleaPorDanioMsg;

	UINT m_SuperBuffTimestamp;

	int m_SuperBuffId;
	int m_SuperBuffLevel;

	PvPState m_state;
	time_t m_stateTime;
	bool m_lpEvent;

	bool TorneoComenzado;

	INT32 RegisterTime;
	INT32 prepareTime;
	INT32 countDownTime;
	INT32 fightTime;
	INT32 SleepEntreCadaPelea;
	INT32 SleepEntreCadaPeleaTemp;

	wstring UltimoGanador;

	INT32 BufferNpcClassId;

	IVector kickOutPos;

	IVector buffer1_Pos;
	IVector buffer2_Pos;

	IVector Player1_Pos;
	IVector Player2_Pos;

	UINT m_managerServerId;
	UINT m_managerServerId2;

	INT32 n_EventID;

	bool UpdateFixture;
	wstring html_fixture;

	User* peleador1;
	User* peleador2;
	wstring peleador1W;
	wstring peleador2W;

	int m_currentMatchType;
	int m_semiFinalRound;
	bool m_fixtureGenerated;
	bool m_matchResolved;
	bool m_finishProcessed;
	bool m_thirdPlaceDone;
	bool m_finalDone;
	bool m_finishTournamentPending;
	bool m_prizesDelivered;
	bool m_participationDelivered;
	bool m_rankPointsDelivered;
	INT32 m_lastFreePassCharId;

	wstring m_place1;
	wstring m_place2;
	wstring m_place3;
	wstring m_place4;

	void ResetRuntimeData(bool clearRegister);
	void ResetCurrentFight();
	void KillBufferNpcs();
	void GenerateFixture();
	void SyncFixture();
	void AnnounceRound();
	void CleanupUserAfterFight(User* pUser);
	void CleanupCurrentFight();
	void PrepareUserForFight(User* pUser, int team, const IVector& pos);
	User* GetUserByCharIdSafe(INT32 charId);
	User* GetUserByNameSafe(const std::wstring& player);
	int FindRoundIndex(const std::wstring& player);
	int CountActiveInRound(int round);
	int CountTotalActive();
	bool GetSingleActiveName(std::wstring& player);
	void CollectActiveIndexesInRound(int round, std::vector<int>& outIndexes);
	void SetPlayerDescalificado(const std::wstring& player, BOOL value);
	void SetPlayerRound(const std::wstring& player, int round);
	void SetPlayerPlace(const std::wstring& player, int place);
	void AddSemiFinalLoser(const std::wstring& player);
	bool StartFightByNames(const std::wstring& player1, const std::wstring& player2, int matchType);
	bool StartFightByIndexes(int idx1, int idx2, int matchType);
	void PassFreeRandom(std::vector<int>& activeIndexes);
	void HandleNextFight();
	void ResolveCurrentFight(const std::wstring& winner, const std::wstring& loser, bool announceWinner);
	void ResolveBothLose();
	void ResolveByDamage();
	void GivePrizeToPlayer(const std::wstring& player, int place);
	void GiveConfiguredPrizes();
	void GiveParticipationPrize();
	void FinishTournament();
	void ReplaceWinnerMessageAndSend(const std::wstring& player);
	void LoadTournamentPoints();
	void SaveTournamentPoints();
	void AddTournamentRankPoints(User* pUser, INT32 delta);
	bool AddTournamentRankPointsByNameNoSave(const std::wstring& player, INT32 delta, const WCHAR* reason);
	void AddTournamentRankPointsByName(const std::wstring& player, INT32 delta, const WCHAR* reason);
	void GiveTournamentRankPoints();
	void LoadScheduleConfig();
	void ParseScheduleStartTimes(const std::wstring& value, INT32 fallbackMinute);
	void CheckScheduleStart(time_t currentTime);
	BOOL IsScheduleDayEnabled(INT32 day);
	bool TorneoStartWhenFull;

public:

	void Init();
	void LoadINI();

	void HabilitarRegistro();
	void HabilitarRegistroAutomatico();
	void CerrarRegistro();
	void SetMaxPlayers(int maxUsers);
	void SetMinPlayers(int maxUsers);
	void TerminarTorneo();

	void TimerExpired();

	void ValidateTerritory(User* pUser);

	void OnDie(User *pUser, CCreature *pEnemy, bool empateAtk);

	bool Register(User *pUser);
	bool UnRegister(User *pUser);

	bool Bypass(User* pUser, wstring wBypass);

	void SumarPunto(User* pUser);
	void ShowTournamentRanking(User* pUser);

	void RequestLoadPvPEvent();
	void RequestSavePvPEvent(int charId, int ronda, bool descalificado, int pos = 0);

	void ShowBoard(User* pUser, const WCHAR *wHtml);

	bool InEvent(User *pUser);
	bool IsActive() const { return m_lpEvent; }

	void EnviarAnnouncePeleaCancelada(wstring m_Message);

	void SendMessageDist(const WCHAR* wAnnounce);

	void RequestLoadPvPEventUserVars(UINT charId);
	void RequestSavePvPEventUserVars(User* pUser);
	static bool ReplyLoadPvPEventUserVars(CDBSocket *pSocket, const unsigned char* packet, UINT packetId);
	static bool ReplyLoadPvPEvent(CDBSocket *pSocket, const unsigned char* packet, UINT packetId);

	static bool UserExCommandPvPEvents(User *pUser, wstring params);

	bool CommandCacheD(wstring wsParams);
	bool EnviarAPelear(User* pUser1, User* pUser2);
	void UserDescalificar(wstring player);
	void UserPasarDeRonda(wstring player);
	bool DetectarHwid(User* pUser, wstring player);
	bool EnCondicionesDePelear();
	void MensajeGanadorPelea(wstring player);
	void CheckStartWhenFull();

	class BuilderCommand
	{
	public:
		static bool EventManager(User *pUser, wstring wParams);
	};
};

extern PvPEvents g_PvPEvents;
