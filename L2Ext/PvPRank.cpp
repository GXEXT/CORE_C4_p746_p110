#include "stdafx.h"
#include "PvPRank.h"
#include "ChatMobile.h"
#include <algorithm>
#include <vector>
#include <map>
#include <wchar.h>
#include <stdlib.h>
#include <time.h>

CPvPRankEvent g_PvPRankEvent;

// Comparador global para ordenar el podio: puntos desc, nombre asc (case-insensitive)
static bool PvPRank_PodiumLess(
    const std::pair<std::wstring, INT32>& a,
    const std::pair<std::wstring, INT32>& b)
{
    if (a.second != b.second)
        return a.second > b.second; // más puntos primero
    return _wcsicmp(a.first.c_str(), b.first.c_str()) < 0; // empate por nombre asc
}

void CPvPRankEvent::Init()
{
    g_Log.Add(CLog::Blue, "[Load PvPRankEvent]");
    Lock();

    m_eventInfo.clear();

    m_lpEvent = new Evento();
    m_lpEvent->enabled = FALSE;
    m_lpEvent->estado  = StateDetenido;

    m_scores.clear();
    m_prizes.clear();

    m_enabled = FALSE;
    m_killPtsMin = 1;
    m_killPtsMax = 3;
    m_topN = 50;
    m_rewardOnlineOnly = FALSE;

	m_kickAt = 0;
	m_KickOutLoc.x = 83007;   // tus valores
	m_KickOutLoc.y = 148057;
	m_KickOutLoc.z = -3464;
	m_kx1 = 108300; m_kx2 = 114450; m_kz1 = -17098; m_kz2 = -13441;

    // Semilla de rand (por si no la tienes centralizada)
    srand((unsigned)time(0));

    LoadINI();

    if (m_enabled)
    {
        g_Log.Add(CLog::Blue, "[%S] Feature is enabled, loaded [%d] events", L"PvPRankEvent", m_eventInfo.size());
    }
    else
    {
        g_Log.Add(CLog::Blue, "[%S] Feature is Disabled", L"PvPRankEvent");
    }
    Unlock();
}

void CPvPRankEvent::LoadINI()
{
    TCHAR g_DinamicRatesFile[260];
    GetCurrentDirectory(MAX_PATH, g_DinamicRatesFile);
    lstrcat(g_DinamicRatesFile, m_ConfigsIlExt);
    lstrcat(g_DinamicRatesFile, TEXT("\\PvPRankEvent.ini"));

    const TCHAR* section = _T("PvPRankEvent");
    m_enabled       = GetPrivateProfileInt(section, _T("Enabled"), 0, g_DinamicRatesFile);
    INT32 count     = GetPrivateProfileInt(section, _T("PvPRankEventCount"), 0, g_DinamicRatesFile);

    // Config general de puntos y premios
    m_killPtsMin        = GetPrivateProfileInt(section, _T("KillPointsMin"), 1, g_DinamicRatesFile);
    m_killPtsMax        = GetPrivateProfileInt(section, _T("KillPointsMax"), 3, g_DinamicRatesFile);
    m_topN              = GetPrivateProfileInt(section, _T("TopN"), 50, g_DinamicRatesFile);
    m_rewardOnlineOnly  = GetPrivateProfileInt(section, _T("RewardOnlineOnly"), 0, g_DinamicRatesFile);

    // Cargar premios por puesto: Prize_1=57,1000000
    INT32 prizesCount = GetPrivateProfileInt(section, _T("PrizesCount"), 0, g_DinamicRatesFile);
    m_prizes.clear();
    if (prizesCount > 0)
    {
        for (int i = 1; i <= prizesCount; ++i)
        {
            TCHAR key[64] = {0};
            _stprintf(key, _T("Prize_%d"), i);

            TCHAR temp[256] = {0};
            if (GetPrivateProfileString(section, key, _T(""), temp, 256, g_DinamicRatesFile))
            {
                UINT itemId = 0; __int64 cnt = 0;
                const TCHAR* comma = wcschr(temp, L',');
                if (comma)
                {
                    std::wstring sItem(temp, (size_t)(comma - temp));
                    std::wstring sCnt(comma + 1);
                    itemId = (UINT)_wtoi(sItem.c_str());
                    cnt    = _wtoi64(sCnt.c_str());
                    if (itemId > 0 && cnt > 0)
                    {
                        Prize p; p.itemId = itemId; p.count = cnt;
                        m_prizes.push_back(p);
                    }
                }
            }
        }
    }

    if (count > 0)
    {
        for (int n = 1; n <= count; ++n)
        {
            tstringstream sectionEx;
            sectionEx << "PvPEvent_" << n;

            Evento* pInfo = new Evento();
            pInfo->enabled = GetPrivateProfileInt(sectionEx.str().c_str(), _T("Enabled"), FALSE, g_DinamicRatesFile);

            UINT dayFlag = GetPrivateProfileInt(sectionEx.str().c_str(), _T("DayFlag"), 0, g_DinamicRatesFile);
            for (UINT m = 1; m < 8; m++)
            {
                pInfo->dayFlag[m-1] = ((dayFlag % 10) == 1);
                dayFlag /= 10;
            }

            pInfo->startHour   = GetPrivateProfileInt(sectionEx.str().c_str(), _T("StartHour"), 14, g_DinamicRatesFile);
            pInfo->startMinute = GetPrivateProfileInt(sectionEx.str().c_str(), _T("StartMinute"), 30, g_DinamicRatesFile);
            pInfo->endHour     = GetPrivateProfileInt(sectionEx.str().c_str(), _T("EndHour"), 14, g_DinamicRatesFile);
            pInfo->endMinute   = GetPrivateProfileInt(sectionEx.str().c_str(), _T("EndMinute"), 30, g_DinamicRatesFile);

            pInfo->m_AnnounceInitMsgId = GetPrivateProfileInt(sectionEx.str().c_str(), _T("AnnounceInitMsgId"), 2901, g_DinamicRatesFile);
            pInfo->m_AnnounceEndMsgId  = GetPrivateProfileInt(sectionEx.str().c_str(), _T("AnnounceEndMsgId"),  2901, g_DinamicRatesFile);

            TCHAR temp[16384] = {0};
            if (GetPrivateProfileString(sectionEx.str().c_str(), _T("AnnounceInitMsg"), 0, temp, 16384, g_DinamicRatesFile))
                pInfo->m_AnnounceInitMsg = temp;

            if (GetPrivateProfileString(sectionEx.str().c_str(), _T("AnnounceEndMsg"), 0, temp, 16384, g_DinamicRatesFile))
                pInfo->m_AnnounceEndMsg = temp;

            if (GetPrivateProfileString(sectionEx.str().c_str(), _T("EventName"), 0, temp, 16384, g_DinamicRatesFile))
                pInfo->m_EventName = temp;

            if (GetPrivateProfileString(sectionEx.str().c_str(), _T("Teleports"), 0, temp, 16384, g_DinamicRatesFile))
            {
                std::wstring respawn = temp;
                respawn = Parser::Replace(respawn, L';', L' ');
                respawn = Parser::Replace(respawn, L'{', L' ');
                respawn = Parser::Replace(respawn, L'}', L' ');

                std::wstringstream respawnStream(respawn);
                IVector pos; int i = 0;
                while (respawnStream >> pos.x >> pos.y >> pos.z)
                {
                    if (i >= 0 && i < 8)
                    {
                        pInfo->posTeleport[i].x = pos.x;
                        pInfo->posTeleport[i].y = pos.y;
                        pInfo->posTeleport[i].z = pos.z;
                    }
                    pos.x = pos.y = pos.z = 0;
                    ++i;
                }
            }

            pInfo->estado = StateDetenido;
            m_eventInfo.push_back(pInfo);
        }
    }
}

void CPvPRankEvent::SyncUserPoints(User* pUser)
{
    if(!pUser || !pUser->ValidUser())
        return;

    const wchar_t* name = pUser->pSD->wszName;
    if(!name || !name[0])
        return;

    INT32 pts = 0;

    Lock();
    // si el evento está activo y el jugador tiene puntaje acumulado, úsalo
    if(m_enabled && m_lpEvent && m_lpEvent->estado == StateIniciado)
    {
        std::map<std::wstring, INT32, WLessInsensitive>::iterator it = m_scores.find(std::wstring(name));
        if(it != m_scores.end())
            pts = it->second;
    }
    Unlock();

    pUser->pED->puntosPvP = pts;    // refleja los puntos actuales (o 0 si no tiene)
    pUser->SendCharInfo(false);     // refresca UI cliente
}

void CPvPRankEvent::EnterWorld(User* pUser)
{
    if (pUser->ValidUser())
    {
        if (m_lpEvent->enabled == TRUE && m_lpEvent->estado == StateIniciado)
        {
            CSystemMessage msg1(m_lpEvent->m_AnnounceInitMsgId);
            msg1.AddText(m_lpEvent->m_AnnounceInitMsg.c_str());
            pUser->pSocket->SendSystemMessage(&msg1);


			// siempre sincronizamos puntos visibles al entrar (si el evento está activo y hay registro)
			SyncUserPoints(pUser);
        }
    }
}

// Registrar kill de PvP
void CPvPRankEvent::OnPvPKill(User* pKiller, User* pVictim)
{
    if (!m_enabled) return;
    if (!pKiller || !pVictim) return;
    if (!pKiller->ValidUser() || !pVictim->ValidUser()) return;

    if (m_lpEvent && m_lpEvent->estado == StateIniciado)
    {
        const wchar_t* kname = pKiller->pSD->wszName; // ajusta si tu estructura difiere
        if (kname && kname[0] != 0)
        {
            INT32 delta = m_killPtsMax - m_killPtsMin;
            if (delta < 0) delta = 0;
            INT32 rnd = (delta > 0) ? (rand() % (delta + 1)) : 0;
            INT32 pts = m_killPtsMin + rnd;

            AddPointsForKill(pKiller, kname, pts);

            // feedback opcional
            {
                wchar_t buf[128] = {0};
                _snwprintf(buf, 127, L"[PvPRank] +%d puntos.", pts);
                CSystemMessage sm(2906);
                sm.AddText(buf);
                pKiller->pSocket->SendSystemMessage(&sm);
            }
        }
    }
}

void CPvPRankEvent::AddPointsForKill(User* killer, const wchar_t* killerName, INT32 pts)
{
    Lock();
    std::map<std::wstring, INT32, WLessInsensitive>::iterator it = m_scores.find(killerName);
    if (it == m_scores.end())
	{
        m_scores.insert(std::make_pair(std::wstring(killerName), pts));
		killer->pED->puntosPvP = pts;
	}
    else
	{
        it->second += pts;

		killer->pED->puntosPvP = it->second;
	}
    Unlock();

	killer->SendCharInfo(false);
}

void CPvPRankEvent::MakePodium(std::vector< std::pair<std::wstring, INT32> >& out)
{
    out.clear();
    out.reserve(m_scores.size());
    for (std::map<std::wstring, INT32, WLessInsensitive>::iterator it = m_scores.begin(); it != m_scores.end(); ++it)
        out.push_back(std::make_pair(it->first, it->second));

    std::sort(out.begin(), out.end(), PvPRank_PodiumLess);
}

void CPvPRankEvent::GiveRewardToName(const wchar_t* wszName, UINT itemId, INT64 count)
{
	if(User *pUser = g_UserDB.GetUserByName(wszName))
	{
		pUser->AddItemToInventory(itemId, (INT32)count);
	 g_Log.Add(CLog::Error, "[PvPRank] Premiar %S: itemId=%u x %I64d (Entregado)", wszName, itemId, count);
	}
	else
	{
		g_Log.Add(CLog::Error, "[PvPRank] No estaba Online %S: itemId=%u x %I64d (pendiente de entrega)", wszName, itemId, count);
	}

    // Por defecto: solo log (compila en todos los casos)

}

void CPvPRankEvent::AwardPrizesAndReset()
{
    std::vector< std::pair<std::wstring, INT32> > podium;
    {
        Lock();
        MakePodium(podium);
        Unlock();
    }

    INT32 maxWinners = (INT32)m_prizes.size();
    if (m_topN > 0 && m_topN < maxWinners)
        maxWinners = m_topN;

    if (maxWinners <= 0 || podium.empty())
    {
        g_Log.Add(CLog::Blue, "[PvPRank] No hay premiados (sin puntajes o sin premios configurados).");
    }
    else
    {
        for (INT32 i = 0; i < maxWinners && i < (INT32)podium.size(); ++i)
        {
            const std::wstring& name = podium[i].first;
            const Prize& pr = m_prizes[i];
            GiveRewardToName(name.c_str(), pr.itemId, pr.count);
        }

		// --- Header ---
		{
			CSystemMessage hdr(2906);
			hdr.AddText(L"[PvPRank] Resultados:");
			L2Server::BroadcastToAllUser(hdr.GetSize(), hdr.GetBuff());

			// Enviar el mismo header al proxy
			g_ChatMobile.EnviarMensajeJuegoAlProxy(L"", L"[PvPRank] Resultados:", 2906);
		}

		// --- Un broadcast por cada entrega (con puntos) ---
		for (INT32 i = 0; i < maxWinners && i < (INT32)podium.size(); ++i)
		{
			const std::wstring& winnerName = podium[i].first;
			const Prize& pr = m_prizes[i];
			const INT32 points = podium[i].second;  // <<--- Puntos del ganador

			// Nombre del ítem
			std::wstring itemName = g_ItemDBEx.GetItemName(pr.itemId);

			wchar_t line[256] = {0};
			// Formato: "1) (PUNTOSpts) Juancita gano 1000 Donation Coin"
			_snwprintf(line, 255, L"%d. (%dpts) %s gano %I64d %s", i+1, points, winnerName.c_str(), pr.count, itemName.c_str());

			// Broadcast in-game
			CSystemMessage row(2902);
			row.AddText(line);
			L2Server::BroadcastToAllUser(row.GetSize(), row.GetBuff());

			// También al proxy
			g_ChatMobile.EnviarMensajeJuegoAlProxy(L"", line, 2902);
		}
    }

    // Limpiar ranking
    Lock();
    m_scores.clear();
    Unlock();
}

void CPvPRankEvent::TimerExpired()
{
    guard;
    if (m_enabled)
    {
		bool doKick = false;
		IVector kickLoc;
		int a=0,b=0,c=0,d=0;

        Lock();
        if (m_lpEvent->estado == StateMensajeInit)
        {
            CSystemMessage msg(m_lpEvent->m_AnnounceInitMsgId);
            msg.AddText(m_lpEvent->m_AnnounceInitMsg.c_str());
            L2Server::BroadcastToAllUser(msg.GetSize(), msg.GetBuff());

            g_ChatMobile.EnviarMensajeJuegoAlProxy(L"", m_lpEvent->m_AnnounceInitMsg.c_str(), m_lpEvent->m_AnnounceInitMsgId);

            // Reset ranking al empezar
            m_scores.clear();

            m_lpEvent->estado = StateIniciado;
        }
        else if (m_lpEvent->estado == StateIniciado)
        {
            tm ti; time_t rawtime;
            time(&rawtime);
            localtime_s(&ti, &rawtime);
            if (m_lpEvent->endHour == ti.tm_hour && m_lpEvent->endMinute == ti.tm_min)
            {
                m_lpEvent->estado = StateMensajeFin;
            }
        }
		else if (m_lpEvent->estado == StateMensajeFin)
		{
			// 1) Premiar antes de cerrar
			AwardPrizesAndReset();

			// 2) Mensaje de cierre
			CSystemMessage msg(m_lpEvent->m_AnnounceEndMsgId);
			msg.AddText(m_lpEvent->m_AnnounceEndMsg.c_str());
			L2Server::BroadcastToAllUser(msg.GetSize(), msg.GetBuff());

			g_ChatMobile.EnviarMensajeJuegoAlProxy(L"", m_lpEvent->m_AnnounceEndMsg.c_str(), m_lpEvent->m_AnnounceEndMsgId);

			// 3) Programar el kick para dentro de 15s
			m_kickAt = time(0) + 15;
			m_lpEvent->estado = StateKickDelay;     // <<< pasamos al estado de espera
		}
		else if(m_lpEvent->estado == StateKickDelay)
		{
			time_t now = time(0);
			if(now >= m_kickAt)
			{
				// copiar params
				doKick = true;
				kickLoc = m_KickOutLoc;
				a = m_kx1; b = m_kx2;
				c = m_kz1; d = m_kz2; // OJO: ver nota Y/Z

				// resetear estado ANTES de soltar lock (evita doble ejecución)
				m_kickAt = 0;
				m_lpEvent->estado  = StateDetenido;
				m_lpEvent->enabled = FALSE;

				// NO hagas: m_lpEvent = new Evento();
			}
		}
/*
		else if (m_lpEvent->estado == StateKickDelay)
		{
			time_t now = time(0);
			if (now >= m_kickAt)
			{
				// Ejecutar el kick una vez pasado el delay
				g_UserDB.KickOutFromRange(m_KickOutLoc, m_kx1, m_kx2, m_kz1, m_kz2);

				// Log opcional
				g_Log.Add(CLog::Blue, "[PvPRank] KickOut ejecutado tras 15s del cierre.");

				// Reset de evento
				m_lpEvent->estado = StateDetenido;
				m_lpEvent = new Evento();
				m_lpEvent->enabled = FALSE;
				m_kickAt = 0;
			}
		}
*/
        else
        {
            tm ti; time_t rawtime;
            time(&rawtime);
            localtime_s(&ti, &rawtime);

            for (std::list<Evento*>::iterator Iter = m_eventInfo.begin(); Iter != m_eventInfo.end(); ++Iter)
            {
                Evento* pInfo = (*Iter);
                if (pInfo && pInfo->enabled)
                {
                    if (pInfo->dayFlag[ti.tm_wday])
                    {
                        bool activarEnvento = false;

                        time_t hora_local = time(0);
                        tm* fecha_hora = localtime(&hora_local);
                        INT32 dia  = fecha_hora->tm_mday;
                        INT32 mes  = fecha_hora->tm_mon;   // 0..11
                        INT32 anio = fecha_hora->tm_year;  // desde 1900

                        struct tm time_in2;
                        memset(&time_in2, 0, sizeof(time_in2));
                        time_in2.tm_min  = pInfo->startMinute;
                        time_in2.tm_hour = pInfo->startHour;
                        time_in2.tm_mday = dia;
                        time_in2.tm_mon  = mes;
                        time_in2.tm_year = anio;
                        time_t tiempo_start = mktime(&time_in2);

                        struct tm time_in3;
                        memset(&time_in3, 0, sizeof(time_in3));
                        time_in3.tm_min  = pInfo->endMinute;
                        time_in3.tm_hour = pInfo->endHour;
                        time_in3.tm_mday = dia;
                        time_in3.tm_mon  = mes;
                        time_in3.tm_year = anio;
                        time_t tiempo_end = mktime(&time_in3);

                        if (hora_local > tiempo_start && hora_local < tiempo_end)
                            activarEnvento = true;

                        if (activarEnvento)
                        {
                            m_lpEvent = pInfo;
                            m_lpEvent->estado = StateMensajeInit;
                            break;
                        }
                    }
                }
            }
        }
        Unlock();

		// FUERA del lock
		if(doKick)
		{
			//g_UserDB.KickOutFromRange(kickLoc, a, b, c, d);
			g_Log.Add(CLog::Blue, "[PvPRank] KickOut ejecutado tras cierre.");
		}

    }
    unguard;
}

BOOL CPvPRankEvent::IsActive()
{
    BOOL active = FALSE;
    Lock();
    active = (m_enabled && m_lpEvent && m_lpEvent->estado == StateIniciado);
    Unlock();
    return active;
}