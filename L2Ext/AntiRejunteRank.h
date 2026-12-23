#pragma once

class User;

struct AntiRejunteClanRankInfo
{
	std::wstring clanName;
	INT32 points;

	AntiRejunteClanRankInfo() : points(0)
	{
	}
};

struct AntiRejunteClanRankRow
{
	INT32 pledgeId;
	std::wstring clanName;
	INT32 points;

	AntiRejunteClanRankRow() : pledgeId(0), points(0)
	{
	}
};

class CAntiRejunteRank
{
private:
	CRITICAL_SECTION m_lock;
	std::map<INT32, AntiRejunteClanRankInfo> m_rank;
	std::wstring m_file;

private:
	void Lock();
	void Unlock();

public:
	CAntiRejunteRank();
	~CAntiRejunteRank();

	void Init(const std::wstring& file);
	void Load();
	void Save();

	void AddPoints(INT32 pledgeId, const std::wstring& clanName, INT32 delta, INT32& outTotal);
	void ShowRanking(User* pUser);
};

extern CAntiRejunteRank g_AntiRejunteRank;