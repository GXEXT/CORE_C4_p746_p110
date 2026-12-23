#include "StdAfx.h"
#include "AntiRejunteRank.h"
#include "HtmlCache.h"

CAntiRejunteRank g_AntiRejunteRank;

static void AntiRejunteRank_TrimRight(std::wstring& s)
{
	while(!s.empty())
	{
		wchar_t c = s[s.size() - 1];

		if(c == L'\r' || c == L'\n' || c == L' ' || c == L'\t')
			s.erase(s.size() - 1);
		else
			break;
	}
}

static bool AntiRejunteRankSort(const AntiRejunteClanRankRow& a, const AntiRejunteClanRankRow& b)
{
	if(a.points != b.points)
		return (a.points > b.points);

	return (a.clanName < b.clanName);
}

CAntiRejunteRank::CAntiRejunteRank()
{
	InitializeCriticalSection(&m_lock);
}

CAntiRejunteRank::~CAntiRejunteRank()
{
	DeleteCriticalSection(&m_lock);
}

void CAntiRejunteRank::Lock()
{
	EnterCriticalSection(&m_lock);
}

void CAntiRejunteRank::Unlock()
{
	LeaveCriticalSection(&m_lock);
}

void CAntiRejunteRank::Init(const std::wstring& file)
{
	m_file = file;
	Load();
}

void CAntiRejunteRank::Load()
{
	Lock();

	m_rank.clear();

	if(m_file.empty())
	{
		Unlock();
		return;
	}

	FILE* f = NULL;
	_wfopen_s(&f, m_file.c_str(), L"rt, ccs=UNICODE");

	if(!f)
	{
		Unlock();
		return;
	}

	wchar_t lineBuf[8192];

	while(fgetws(lineBuf, (int)(sizeof(lineBuf) / sizeof(lineBuf[0])), f))
	{
		std::wstring line = lineBuf;
		AntiRejunteRank_TrimRight(line);

		if(line.empty())
			continue;

		if(line[0] == L'#')
			continue;

		// Formato:
		// pledgeId \t points \t clanName

		size_t p1 = line.find(L'\t');
		if(p1 == std::wstring::npos)
			continue;

		size_t p2 = line.find(L'\t', p1 + 1);
		if(p2 == std::wstring::npos)
			continue;

		std::wstring sId = line.substr(0, p1);
		std::wstring sPts = line.substr(p1 + 1, p2 - (p1 + 1));
		std::wstring sName = line.substr(p2 + 1);

		AntiRejunteRank_TrimRight(sName);

		INT32 pledgeId = (INT32)_wtoi(sId.c_str());
		INT32 points = (INT32)_wtoi(sPts.c_str());

		if(pledgeId <= 0)
			continue;

		if(points < 0)
			points = 0;

		AntiRejunteClanRankInfo info;
		info.clanName = sName;
		info.points = points;

		m_rank[pledgeId] = info;
	}

	fclose(f);

	g_Log.Add(CLog::Blue, "[AntiRejunteRank] Loaded [%d] clans from [%S].", (int)m_rank.size(), m_file.c_str());

	Unlock();
}

void CAntiRejunteRank::Save()
{
	if(m_file.empty())
		return;

	std::vector<AntiRejunteClanRankRow> snapshot;

	Lock();

	snapshot.reserve(m_rank.size());

	for(std::map<INT32, AntiRejunteClanRankInfo>::iterator it = m_rank.begin(); it != m_rank.end(); ++it)
	{
		AntiRejunteClanRankRow r;
		r.pledgeId = it->first;
		r.points = it->second.points;
		r.clanName = it->second.clanName;
		snapshot.push_back(r);
	}

	Unlock();

	std::wstring tmpFile = m_file + L".tmp";

	FILE* f = NULL;
	_wfopen_s(&f, tmpFile.c_str(), L"wt, ccs=UNICODE");

	if(!f)
		return;

	fputws(L"# pledgeId\tpoints\tclanName\r\n", f);

	for(size_t i = 0; i < snapshot.size(); i++)
	{
		fwprintf(
			f,
			L"%d\t%d\t%s\r\n",
			snapshot[i].pledgeId,
			snapshot[i].points,
			snapshot[i].clanName.c_str()
		);
	}

	fclose(f);

	MoveFileExW(
		tmpFile.c_str(),
		m_file.c_str(),
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
	);
}

void CAntiRejunteRank::AddPoints(INT32 pledgeId, const std::wstring& clanName, INT32 delta, INT32& outTotal)
{
	outTotal = 0;

	if(pledgeId <= 0 || delta == 0)
		return;

	Lock();

	AntiRejunteClanRankInfo& info = m_rank[pledgeId];

	if(!clanName.empty())
		info.clanName = clanName;

	info.points += delta;

	if(info.points < 0)
		info.points = 0;

	outTotal = info.points;

	Unlock();

	Save();
}

void CAntiRejunteRank::ShowRanking(User* pUser)
{
	guard;

	if(!pUser || !pUser->ValidUser())
	{
		unguard;
		return;
	}

	const WCHAR* wHtml = g_HtmlCache.Get(L"anti_rejunte_clan_rank.htm");

	if(!wHtml)
	{
		g_Log.Add(CLog::Error, "[%s] Cannot find anti_rejunte_clan_rank.htm!", __FUNCTION__);
		unguard;
		return;
	}

	std::wstring html(wHtml);

	std::vector<AntiRejunteClanRankRow> rows;

	Lock();

	rows.reserve(m_rank.size());

	for(std::map<INT32, AntiRejunteClanRankInfo>::iterator it = m_rank.begin(); it != m_rank.end(); ++it)
	{
		const AntiRejunteClanRankInfo& info = it->second;

		if(info.points <= 0)
			continue;

		AntiRejunteClanRankRow r;
		r.pledgeId = it->first;
		r.points = info.points;
		r.clanName = info.clanName;

		if(r.clanName.empty())
			r.clanName = L"-";

		rows.push_back(r);
	}

	Unlock();

	std::sort(rows.begin(), rows.end(), AntiRejunteRankSort);

	const int kMaxRows = 20;

	std::wstringstream ss;

	int shown = 0;

	for(size_t i = 0; i < rows.size() && shown < kMaxRows; i++, shown++)
	{
		ss << L"<tr>"
		   << L"<td width=150 align=left>"
		   << (shown + 1)
		   << L". "
		   << rows[i].clanName
		   << L"</td>"
		   << L"<td align=center>"
		   << rows[i].points
		   << L"</td>"
		   << L"</tr>\r\n";
	}

	std::wstring rowsHtml = ss.str();

	if(rowsHtml.empty())
	{
		rowsHtml = L"<tr><td width=150>-</td><td align=center>0</td></tr>\r\n";
	}

	html = Utils::ReplaceString(html, L"<?clan_rows?>", rowsHtml.c_str(), true);

	pUser->ShowHTML(L"anti_rejunte_clan_rank_show.htm", html.c_str(), 0);

	unguard;
}