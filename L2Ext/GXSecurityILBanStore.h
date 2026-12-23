#pragma once
// SQL persistence through Cached. Included by the server and its DB reply handlers.
#include "GXSecurityILProtocol.h"
#include "DB.h"
#include <map>
#include <deque>
#include <string>
#include <time.h>

namespace GXSecurityILBan
{
    using namespace GXSecurityIL;

    struct Guard
    {
        CRITICAL_SECTION *cs;
        explicit Guard(CRITICAL_SECTION &value) : cs(&value) { EnterCriticalSection(cs); }
        ~Guard() { LeaveCriticalSection(cs); }
    private:
        Guard(const Guard &);
        Guard &operator=(const Guard &);
    };

    inline U32 Now() { return U32(time(0)); }

    inline bool Nonzero(const Byte *p)
    {
        Byte n = 0;
        for (int i = 0; i < 32; ++i)
            n |= p[i];
        return n != 0;
    }

    inline std::wstring Hex(const Byte *p, unsigned size = 32)
    {
        static const wchar_t digits[] = L"0123456789abcdef";
        std::wstring value(size * 2, L'0');
        for (unsigned i = 0; i < size; ++i)
        {
            value[i * 2] = digits[p[i] >> 4];
            value[i * 2 + 1] = digits[p[i] & 15];
        }
        return value;
    }

    inline bool IsHex(const wchar_t *p, unsigned size = 64)
    {
        if (!p || wcslen(p) != size)
            return false;
        for (unsigned i = 0; i < size; ++i)
        {
            if (!((p[i] >= L'0' && p[i] <= L'9') || (p[i] >= L'a' && p[i] <= L'f')))
                return false;
        }
        return true;
    }

    inline bool NonzeroKey(const std::wstring &key)
    {
        return key != std::wstring(64, L'0');
    }

    struct Identity
    {
        Byte keys[3][32];
        Identity() { memset(keys, 0, sizeof(keys)); }
        bool Build(const Device &device)
        {
            U32 confidence = 0;
            if (!PrimaryKey(device, keys[0]))
                return false;
            RecoveryKeys(device, keys[1], keys[2], confidence);
            return Nonzero(keys[0]);
        }
    };

    struct Metadata
    {
        U32 accountId, characterId;
        wchar_t accountName[33], characterName[33], reason[65];
        Metadata() : accountId(0), characterId(0)
        {
            memset(accountName, 0, sizeof(accountName));
            memset(characterName, 0, sizeof(characterName));
            memset(reason, 0, sizeof(reason));
        }
    };

    struct Row
    {
        std::wstring keys[3];
        U32 strike, until;
        Row() : strike(0), until(0) {}
        bool Valid(bool allowDeleted = false) const
        {
            for (int i = 0; i < 3; ++i)
                if (!IsHex(keys[i].c_str()))
                    return false;
            return NonzeroKey(keys[0]) && ((strike >= 1 && strike <= 6 && until) ||
                                         (allowDeleted && !strike && !until));
        }
    };

    struct Entry
    {
        U32 strike, until;
        Entry() : strike(0), until(0) {}
    };

    struct Result
    {
        U32 strike, duration, remaining;
        bool persisted, reused, queued;
        Result() : strike(0), duration(0), remaining(0), persisted(false), reused(false), queued(false) {}
    };

    class Store;
    inline Store *&Current()
    {
        static Store *value = 0;
        return value;
    }

    inline volatile LONG &TransportReady()
    {
        static volatile LONG value = 0;
        return value;
    }

    // One acknowledged command at a time across BOTH native Cached sockets.
    // Apply retries retain their token; every snapshot attempt gets a fresh token.
    class Store
    {
        struct Command
        {
            bool load, sent;
            U32 now, durations[6], lastSend, attempts;
            std::wstring token;
            Row provisional;
            Metadata metadata;
            Command() : load(false), sent(false), now(0), lastSend(0), attempts(0)
            {
                memset(durations, 0, sizeof(durations));
            }
        };
        typedef std::map<std::wstring, Row> Rows;
        typedef std::map<std::wstring, Entry> Index;
        CRITICAL_SECTION cs;
        Rows rows, staged;
        Index entries;
        std::deque<Command> commands;
        HANDLE wake;
        bool started, ready, receiving, snapshotValid;
        U32 expectedRows, receivedRows;

        Store(const Store &);
        Store &operator=(const Store &);

        static DWORD WINAPI Worker(void *context)
        {
            Store *store = static_cast<Store *>(context);
            for (;;)
            {
                WaitForSingleObject(store->wake, 1000);
                store->Pump();
            }
        }

        static bool NewToken(std::wstring &token)
        {
            Byte nonce[16];
            if (!Random(nonce, sizeof(nonce)))
                return false;
            token = Hex(nonce, sizeof(nonce));
            return true;
        }

        static void Merge(Index &index, const Row &row)
        {
            for (int i = 0; i < 3; ++i)
            {
                if (!NonzeroKey(row.keys[i]))
                    continue;
                Entry &entry = index[row.keys[i]];
                if (row.strike > entry.strike)
                    entry.strike = row.strike;
                if (row.until > entry.until)
                    entry.until = row.until;
            }
        }

        void Rebuild()
        {
            entries.clear();
            for (Rows::const_iterator it = rows.begin(); it != rows.end(); ++it)
                Merge(entries, it->second);
            // Pending penalties remain enforceable while SQL is unavailable.
            for (std::deque<Command>::const_iterator it = commands.begin(); it != commands.end(); ++it)
                if (!it->load)
                    Merge(entries, it->provisional);
        }

        void Lookup(const Identity &id, U32 now, U32 &strike, U32 &remaining) const
        {
            strike = remaining = 0;
            for (int i = 0; i < 3; ++i)
            {
                if (!Nonzero(id.keys[i]))
                    continue;
                Index::const_iterator it = entries.find(Hex(id.keys[i]));
                if (it == entries.end())
                    continue;
                if (it->second.strike > strike)
                    strike = it->second.strike;
                if (it->second.until > now && it->second.until - now > remaining)
                    remaining = it->second.until - now;
            }
        }

        bool Matches(const wchar_t *token, bool load) const
        {
            return !commands.empty() && commands.front().sent && commands.front().load == load &&
                   commands.front().token == token;
        }

    public:
        Store() : wake(0), started(false), ready(false), receiving(false), snapshotValid(false),
                  expectedRows(0), receivedRows(0)
        {
            InitializeCriticalSection(&cs);
        }

        // Deliberately process-lifetime: pending writes outlive socket destruction.
        bool Start()
        {
            Guard lock(cs);
            if (started)
                return true;
            wake = CreateEvent(0, FALSE, FALSE, 0);
            if (!wake)
                return false;
            Command load;
            load.load = true;
            commands.push_back(load);
            Current() = this;
            HANDLE thread = CreateThread(0, 0, Worker, this, 0, 0);
            if (!thread)
            {
                commands.clear();
                CloseHandle(wake);
                wake = 0;
                Current() = 0;
                return false;
            }
            CloseHandle(thread);
            started = true;
            SetEvent(wake);
            g_Log.Add(CLog::Blue, "[GXSecurityIL] SQL_BAN_LOAD_QUEUED source[STARTUP]");
            return true;
        }

        bool Ready()
        {
            Guard lock(cs);
            return ready;
        }

        bool EnqueueReload()
        {
            Guard lock(cs);
            if (!started)
                return false;
            // Coalesce clicks only when the queue already ends with a load barrier.
            if (commands.empty() || !commands.back().load)
            {
                Command load;
                load.load = true;
                commands.push_back(load);
            }
            g_Log.Add(CLog::Blue, "[GXSecurityIL] SQL_BAN_LOAD_QUEUED source[MENU] pendingCommands[%u]",
                      unsigned(commands.size()));
            SetEvent(wake);
            return true;
        }

        bool Active(const Identity &id, U32 now, U32 &remaining)
        {
            Guard lock(cs);
            U32 strike = 0;
            Lookup(id, now, strike, remaining);
            return remaining != 0;
        }

        Result Apply(const Identity &id, U32 now, const U32 durations[6], const Metadata &metadata)
        {
            Guard lock(cs);
            Result result;
            if (!started || !Nonzero(id.keys[0]))
                return result;
            Command command;
            command.now = now;
            command.metadata = metadata;
            memcpy(command.durations, durations, sizeof(command.durations));
            // Token generation retries in Pump if cryptographic RNG is unavailable now.
            NewToken(command.token);
            U32 previous = 0;
            Lookup(id, now, previous, result.remaining);
            result.reused = result.remaining != 0;
            result.strike = result.reused ? previous : (previous < 6 ? previous + 1 : 6);
            result.duration = result.reused ? result.remaining : durations[result.strike - 1];
            result.remaining = result.duration;
            for (int i = 0; i < 3; ++i)
                command.provisional.keys[i] = Hex(id.keys[i]);
            command.provisional.strike = result.strike;
            command.provisional.until = result.duration > 0xffffffffu - now ? 0xffffffffu : now + result.duration;
            commands.push_back(command);
            Merge(entries, command.provisional);
            result.queued = true;
            if (wake)
                SetEvent(wake);
            return result;
        }

        void Pump()
        {
            if (!InterlockedCompareExchange(&TransportReady(), 0, 0))
                return;
            Command command;
            {
                Guard lock(cs);
                if (commands.empty())
                    return;
                Command &front = commands.front();
                const U32 tick = GetTickCount();
                // Cached buffers the SQL result before BEGIN; its query timeout is 30s.
                // Allow that query to finish before replacing the snapshot token.
                const U32 timeout = front.load && !receiving ? 60000 : 15000;
                if (front.sent && U32(tick - front.lastSend) < timeout)
                    return;
                if (front.load || front.token.empty())
                {
                    if (!NewToken(front.token))
                        return;
                }
                if (front.load)
                {
                    staged.clear();
                    receiving = snapshotValid = false;
                }
                front.sent = true;
                front.lastSend = tick;
                ++front.attempts;
                command = front;
                if (front.attempts > 1 && (front.attempts == 2 || front.attempts % 4 == 0))
                    g_Log.Add(CLog::Blue,
                              "[GXSecurityIL] SQL_BAN_RETRY operation[%s] attempt[%u] pendingCommands[%u] cacheReady[%u]",
                              front.load ? "LOAD" : "APPLY", front.attempts, unsigned(commands.size()), ready ? 1 : 0);
            }
            bool dispatched = false;
            if (command.load)
            {
                dispatched = g_DB.SendGXSecurityIL("chdS", 0xF9, CI_REQUEST_GXSECURITY_IL_BANS_LOAD, 1, command.token.c_str());
            }
            else
            {
                dispatched = g_DB.SendGXSecurityIL("chdSddddddddSdSSSSS", 0xF9, CI_REQUEST_GXSECURITY_IL_BAN_APPLY,
                                     1, command.token.c_str(), command.now,
                                     command.durations[0], command.durations[1], command.durations[2],
                                     command.durations[3], command.durations[4], command.durations[5],
                                     command.metadata.accountId, command.metadata.accountName,
                                     command.metadata.characterId, command.metadata.characterName,
                                     command.metadata.reason, command.provisional.keys[0].c_str(),
                                     command.provisional.keys[1].c_str(), command.provisional.keys[2].c_str());
            }
            if (!dispatched)
            {
                // During startup the native Cached sockets may not exist yet.
                // Retry on the next worker tick rather than waiting for a SQL timeout.
                Guard lock(cs);
                if (Matches(command.token.c_str(), command.load))
                    commands.front().sent = false;
            }
        }

        void Applied(const wchar_t *token, U32 status, U32 reused, const Row &row)
        {
            Guard lock(cs);
            if (!Matches(token, false))
                return;
            if (status || reused > 1 || !row.Valid(true) ||
                row.keys[0] != commands.front().provisional.keys[0])
            {
                g_Log.Add(CLog::Blue, "[GXSecurityIL] SQL_BAN_APPLY_FAILED account[%u] retry[PENDING]",
                          commands.front().metadata.accountId);
                return;
            }
            const Metadata metadata = commands.front().metadata;
            // Zero/zero means a committed request was subsequently deleted by the admin.
            if (row.strike)
                rows[row.keys[0]] = row;
            else
                rows.erase(row.keys[0]);
            commands.pop_front();
            Rebuild();
            g_Log.Add(CLog::Blue,
                      "[GXSecurityIL] TEMP_BAN_SQL_CONFIRMED account[%u] accountName[%S] character[%S] strike[%u] untilEpoch[%u] persisted[1] reused[%u] deleted[%u]",
                      metadata.accountId, metadata.accountName, metadata.characterName,
                      row.strike, row.until, reused, row.strike ? 0 : 1);
            SetEvent(wake);
        }

        void Begin(const wchar_t *token, U32 status, U32 count)
        {
            Guard lock(cs);
            if (!Matches(token, true))
                return;
            commands.front().lastSend = GetTickCount();
            staged.clear();
            receiving = true;
            snapshotValid = !status && count <= 100000;
            expectedRows = count;
            receivedRows = 0;
        }

        void AddRow(const wchar_t *token, U32 index, const Row &row)
        {
            Guard lock(cs);
            if (!Matches(token, true) || !receiving)
                return;
            if (!snapshotValid || index != receivedRows || receivedRows >= expectedRows || !row.Valid() ||
                staged.find(row.keys[0]) != staged.end())
            {
                snapshotValid = false;
                return;
            }
            commands.front().lastSend = GetTickCount();
            staged[row.keys[0]] = row;
            ++receivedRows;
        }

        void End(const wchar_t *token, U32 status, U32 count)
        {
            Guard lock(cs);
            if (!Matches(token, true))
                return;
            if (status || !receiving || !snapshotValid || count != expectedRows || count != receivedRows)
            {
                receiving = false;
                staged.clear();
                g_Log.Add(CLog::Blue, "[GXSecurityIL] SQL_BAN_LOAD_FAILED oldCacheRetained[1] retry[PENDING]");
                return;
            }
            rows.swap(staged);
            staged.clear();
            commands.pop_front();
            receiving = false;
            ready = true;
            Rebuild();
            g_Log.Add(CLog::Blue, "[GXSecurityIL] SQL_BAN_LOAD_COMPLETE rows[%u] pendingCommands[%u]",
                      count, unsigned(commands.size()));
            SetEvent(wake);
        }
    };
}
