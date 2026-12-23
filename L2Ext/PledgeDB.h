#pragma once

class CPledgeDB : private CThreadSafe
{
	PledgeMap mData;
public:
	CPledgeDB();
	~CPledgeDB();
	void AddPledge(CPledge *pPledge);
	void DelPledge(CPledge *pPledge);
	CPledge* GetPledge(int nPledgeID);
	CPledge* GetPledgeByName(wstring wName);
	BOOL GetPledgeInfo(int nPledgeID, std::wstring& clanName, INT32& leaderDBID, INT32& level);
};

extern CPledgeDB g_PledgeDB;
