#pragma once

class User;

struct AuditPendingCombat
{
	int clanA;
	int clanB;
	int allianceA;
	int allianceB;
	double damageAB;
	double damageBA;
	INT32 killsAB;
	INT32 killsBA;

	AuditPendingCombat()
	{
		clanA = 0;
		clanB = 0;
		allianceA = 0;
		allianceB = 0;
		damageAB = 0;
		damageBA = 0;
		killsAB = 0;
		killsBA = 0;
	}
};

typedef std::map<__int64, AuditPendingCombat> AuditPendingCombatMap;
typedef std::map<int, AuditPendingCombatMap> AuditPendingCombatByZone;

class CAntiRejunteAudit
{
private:

	struct HourRange
	{
		int startMinute;
		int endMinute;
		HourRange() : startMinute(0), endMinute(0) {}
		HourRange(int s, int e) : startMinute(s), endMinute(e) {}
	};

	struct ZoneConfig
	{
		int zoneId;
		std::string name;
		std::string hourSpec;
		std::vector<HourRange> ranges;

		ZoneConfig() : zoneId(0) {}
	};

	struct AuditUserInfo
	{
		UINT userId;
		int clanId;
		int allianceId;
		std::wstring clanName;
		User* pUser;

		double x;
		double y;
		double z;

		time_t firstSeen;
		time_t lastSeen;
		BOOL active;

		AuditUserInfo()
			: userId(0), clanId(0), allianceId(0), pUser(0), x(0), y(0), z(0),
			  firstSeen(0), lastSeen(0), active(FALSE)
		{
		}
	};

	struct ClanStats
	{
		int clanId;
		int allianceId;
		std::wstring clanName;

		double damageDone;
		double damageTaken;

		int kills;
		int deaths;

		int currentUsers;
		int maxUsers;

		DWORD presenceSeconds;

		ClanStats()
			: clanId(0), allianceId(0), damageDone(0), damageTaken(0),
			  kills(0), deaths(0), currentUsers(0), maxUsers(0),
			  presenceSeconds(0)
		{
		}
	};

	struct PairStats
	{
		int clanA;
		int clanB;

		double damageAB;
		double damageBA;

		int killsAB;
		int killsBA;

		DWORD proximitySeconds;

		PairStats()
			: clanA(0), clanB(0), damageAB(0), damageBA(0),
			  killsAB(0), killsBA(0), proximitySeconds(0)
		{
		}
	};

	struct AuditSession
	{
		int zoneId;
		std::string name;

		BOOL active;
		time_t startTime;
		time_t endTime;
		time_t lastProximitySample;
		time_t lastTimerCheck;
		time_t lastLiveHtmlBuild;

		std::map<UINT, AuditUserInfo> users;
		std::map<UINT, User*> participantUsers;

		std::map<int, ClanStats> clans;
		std::map<__int64, PairStats> pairs;

		std::wstring lastHtml;
		std::wstring lastTextFile;

		AuditSession()
			: zoneId(0), active(FALSE), startTime(0), endTime(0),
			  lastProximitySample(0), lastTimerCheck(0), lastLiveHtmlBuild(0)
		{
		}
	};

	CRITICAL_SECTION m_lock;
	CRITICAL_SECTION m_combatLock;

	std::map<int, ZoneConfig> m_zones;
	std::map<int, AuditSession> m_sessions;
	AuditPendingCombatByZone m_pendingCombat;

	int m_lastFinishedZoneId;

	int m_proximityRange;
	int m_proximitySampleSeconds;
	int m_minProximitySeconds;
	double m_lowDamagePercent;
	double m_topClanPercent;
	int m_userUpdateSeconds;
	int m_liveReportSeconds;

private:
	void Lock();
	void Unlock();

	void QueueCombat(int zoneId, int attackerClan, int victimClan, int attackerAlliance, int victimAlliance, double damage, BOOL kill);
	void FlushPendingCombat(AuditPendingCombatByZone& out, int zoneId);
	void ApplyPendingCombatLocked(const AuditPendingCombatByZone& pending, time_t now, int onlyZoneId);

	__int64 MakePairKey(int clanA, int clanB);

	bool ParseHourSpec(const std::string& spec, std::vector<HourRange>& ranges);
	bool IsZoneTimeActiveLocked(int zoneId, time_t now);

	void StartSessionLocked(int zoneId, time_t now);
	void ResetSessionLocked(int zoneId, time_t now);
	void FinishSessionLocked(int zoneId, BOOL applyRanking, BOOL sendToParticipants);

	void SampleProximityLocked(AuditSession& s, time_t now);
	void BuildHtmlLocked(AuditSession& s);
	std::wstring BuildTextReportLocked(AuditSession& s, time_t reportTime);
	void SaveTextReportLocked(AuditSession& s, const std::wstring& text, time_t reportTime);
	void ApplyRankingPointsLocked(AuditSession& s);
	void SendHtml(User* pUser, const std::wstring& html);

	int GetClanId(User* pUser);
	int GetAllianceId(User* pUser);
	bool AreSameAlliance(User* pUserA, User* pUserB);
	bool AreSameAllianceByClanLocked(AuditSession& s, int clanA, int clanB);
	std::wstring GetClanName(User* pUser);

public:
	CAntiRejunteAudit();
	~CAntiRejunteAudit();

	void RegisterZone(int zoneId, const std::string& name, const std::string& hourSpec);

	void TimerTick();

	void OnEnter(User* pUser, int zoneId);
	void OnLeave(User* pUser, int zoneId);
	void OnUserTick(User* pUser, int zoneId);

	void OnDamage(User* pAttacker, User* pVictim, double damage);
	void OnKill(User* pKiller, User* pVictim);

	void FinishZone(int zoneId, BOOL sendToParticipants);
	void ResetZone(int zoneId);
	void ShowCurrentReport(User* pUser, int zoneId);
	void ShowLastReport(User* pUser, int zoneId);
	void ShowLastFinishedReport(User* pUser);
};

extern CAntiRejunteAudit g_AntiRejunteAudit;
