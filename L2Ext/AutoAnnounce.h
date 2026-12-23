#pragma once
#include <map>


struct ClanPointsInfo
{
    std::wstring clanName;
    INT32 points;
    ClanPointsInfo() : points(0) {}
};

struct ClanPointsRow
{
    INT32 pledgeId;
    INT32 points;
    std::wstring clanName;
};


//-------

struct OlympiadRankInfo
{
    std::wstring charName;
    INT32 count;

    OlympiadRankInfo() : count(0) {}
};

struct OlympiadRankSaveRow
{
    INT32 charId;
    std::wstring charName;
    INT32 count;
};

struct OlympiadRankRow
{
    std::wstring charName;
    INT32 count;
};

//-------


struct AutoAnnounceData
{
	wstring announce;
	BOOL onEnterWorld;
	time_t interval;	//in seconds
	time_t nextAnnounceTime;
	BOOL critAnnounce;
};

struct StaticAnnounceData
{
	wstring announce;
	BOOL critAnnounce;
	UINT hour;
	UINT min;
	BOOL jobdone;
	time_t nextjobreset;
	bool dayFlag[7];
};

class CAutoAnnounce
{
	CSLock m_lock;
	BOOL m_enabled;
	BOOL m_reload;
	BOOL m_SendMsg;
	UINT m_SendMsgEpicId;
	UINT m_SendMsgId;
	vector<AutoAnnounceData> m_data;
	vector<StaticAnnounceData> m_data2;
	wstring m_BossAnnounce;
	wstring m_BossAnnounce2;
	vector<INT32> m_BossList;
	vector<INT32> m_BossEpicList;

	wstring AnnounceOnBossSpawnAnticipo;
	UINT AnnounceOnBossAnticipoTime;

	BOOL m_SendMsgKill;
	UINT m_SendMsgKillEpicId;
	UINT m_SendMsgKillId;
	wstring m_AnnounceOnBossKillClan;
	wstring m_AnnounceOnBossKill;
	wstring m_AnnounceOnBossEpicKill;
	wstring m_AnnounceOnBossEpicKillClan;

	wstring m_AnnounceOnBossKillNobless;
	wstring m_AnnounceOnBossKillDarion;

	BOOL mDarNoblesPorMatarBarakiel;
	BOOL mDarEntradaPorMatarDarion;

	BOOL AnnounceOnBossKillVipEnable;
	UINT AnnounceOnBossKillVipNpcId;
	UINT AnnounceOnBossKillVipTimespamp;
	wstring AnnounceOnBossKillVip;





	BOOL AnnounceOnBossKillStarsEnable;
	UINT AnnounceOnBossKillStarsNpcId;
	UINT AnnounceOnBossKillStarsItemId;
	UINT AnnounceOnBossKillStarsItemCount;
	wstring AnnounceOnBossKillStars;








	// === Top PvP enter world announce (anti-spam) ===
	BOOL m_AnnounceTopPvPEnterWorld;
	UINT m_AnnounceTopPvPEnterWorldTopN;
	UINT m_AnnounceTopPvPEnterWorldCooldownSec;
	UINT m_AnnounceTopPvPEnterWorldMsgId;
	wstring m_AnnounceTopPvPEnterWorldMsg;
	map<wstring, time_t> m_AnnounceTopPvPEnterWorldNext;
	void AnnounceTopPvPOnEnterWorld(User* pUser);

	void LoadINI();
public:

	CAutoAnnounce();
	~CAutoAnnounce();
	inline void SetReload() { m_reload = TRUE; };
    void ReloadNow();
	void Init();
	void TimerExpired();
	void OnEnterWorld(User *pUser);
	void OnBossEnterWorld(UINT npcClassId);
	void OnBossKillWorld(UINT npcClassId, CCreature *pKiller, UINT nLevel);

	void LoadClanPoints();
	void SaveClanPoints();
	void AddClanPoints(INT32 pledgeId, const std::wstring& clanName, INT32 delta, INT32& outTotal);
	void ShowClanRanking(User* pUser);


    void LoadOlympiadWinners();
    void LoadOlympiadLosers();

    void SaveOlympiadWinners();
    void SaveOlympiadLosers();

    void AddOlympiadWin(INT32 charId, const std::wstring& charName, INT32 delta, INT32& outTotal);
    void AddOlympiadLoss(INT32 charId, const std::wstring& charName, INT32 delta, INT32& outTotal);

    void ShowOlympiadWinnersRanking(User* pUser);
    void ShowOlympiadLosersRanking(User* pUser);

private:
    void LoadOlympiadRankMap(std::map<INT32, OlympiadRankInfo>& data, const std::wstring& file, const char* logName);
    void SaveOlympiadRankMap(const std::map<INT32, OlympiadRankInfo>& data, const std::wstring& file);
    void AddOlympiadRankValue(std::map<INT32, OlympiadRankInfo>& data, const std::wstring& file, INT32 charId, const std::wstring& charName, INT32 delta, INT32& outTotal);
    void ShowOlympiadRanking(User* pUser, const WCHAR* htmlFile, const WCHAR* showName, const WCHAR* placeholder, const std::map<INT32, OlympiadRankInfo>& data, const WCHAR* valueTitle);

private:
    std::map<INT32, OlympiadRankInfo> m_olympiadWinners;
    std::map<INT32, OlympiadRankInfo> m_olympiadLosers;

    std::wstring m_olympiadWinnersFile;
    std::wstring m_olympiadLosersFile;

};

extern CAutoAnnounce g_AutoAnnounce;