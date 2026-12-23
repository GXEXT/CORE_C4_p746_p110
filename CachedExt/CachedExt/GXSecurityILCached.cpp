#include "CachedExt.h"
#include "GXSecurityILCached.h"
#include <limits.h>

#pragma comment(lib, "odbc32.lib")

namespace GXSecurityILCached
{
    namespace
    {
        const UINT WireVersion = 1;
        const size_t MaxSnapshotRows = 100000;

        // SQL Server database names are sysname (max. 128 characters).
        // No database is hardcoded: [GXSecurityIL] WorldDatabase is required.
        WCHAR g_worldDatabase[129] = {0};
        WCHAR g_applyCommand[256] = {0};
        WCHAR g_loadCommand[256] = {0};
        bool g_sqlConfigured = false;

        bool ValidDatabaseName(const WCHAR* name)
        {
            if (!name || !name[0])
                return false;

            const size_t length = wcslen(name);
            if (length == 0 || length > 128)
                return false;

            // Keep the identifier deliberately strict. Current server DB names use
            // only ASCII letters, digits and underscores (for example lin2world).
            for (size_t i = 0; i < length; ++i)
            {
                const WCHAR c = name[i];
                if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                    (c >= L'0' && c <= L'9') || c == L'_'))
                    return false;
            }
            return true;
        }

        bool BuildSqlCommands(const WCHAR* database)
        {
            const int applyResult = swprintf_s(g_applyCommand, _countof(g_applyCommand),
                L"{CALL %s.dbo.lin_GXSecurityIL_ApplyBan(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)}", database);
            const int loadResult = swprintf_s(g_loadCommand, _countof(g_loadCommand),
                L"{CALL %s.dbo.lin_GXSecurityIL_LoadBans}", database);
            return applyResult > 0 && loadResult > 0;
        }

        struct BanRow
        {
            WCHAR primary[65];
            WCHAR recoveryA[65];
            WCHAR recoveryB[65];
            SQLINTEGER strike;
            __int64 expires;
            SQLINTEGER accountId;
            WCHAR accountName[33];
            SQLINTEGER characterId;
            WCHAR characterName[33];
            WCHAR reason[65];
            SQLLEN lengths[10];

            BanRow()
            {
                memset(this, 0, sizeof(*this));
            }
        };

        struct ApplyRequest
        {
            UINT version;
            WCHAR token[33];
            __int64 now;
            SQLINTEGER durations[6];
            SQLINTEGER accountId;
            WCHAR accountName[33];
            SQLINTEGER characterId;
            WCHAR characterName[33];
            WCHAR reason[65];
            WCHAR primary[65];
            WCHAR recoveryA[65];
            WCHAR recoveryB[65];

            ApplyRequest()
            {
                memset(this, 0, sizeof(*this));
            }
        };

        bool Hex(const WCHAR* text, size_t count)
        {
            if (wcslen(text) != count)
                return false;
            for (size_t i = 0; i < count; ++i)
            {
                const WCHAR c = text[i];
                if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f')))
                    return false;
            }
            return true;
        }

        bool ZeroKey(const WCHAR* key)
        {
            for (size_t i = 0; i < 64; ++i)
                if (key[i] != L'0')
                    return false;
            return true;
        }

        // Cached's query dispatcher provides the body pointer, not its length.
        // Keep every string bounded; the existing dispatcher catches access faults.
        bool ReadString(const unsigned char*& packet, WCHAR* value, size_t capacity)
        {
            for (size_t i = 0; i < capacity; ++i)
            {
                WCHAR c = 0;
                memcpy(&c, packet, sizeof(c));
                packet += sizeof(c);
                value[i] = c;
                if (!c)
                    return true;
            }
            value[capacity - 1] = 0;
            return false;
        }

        UINT ReadD(const unsigned char*& packet)
        {
            UINT value = 0;
            memcpy(&value, packet, sizeof(value));
            packet += sizeof(value);
            return value;
        }

        bool ReadApply(const unsigned char* packet, ApplyRequest& request)
        {
            request.version = ReadD(packet);
            if (!ReadString(packet, request.token, 33) ||
                request.version != WireVersion || !Hex(request.token, 32))
                return false;
            request.now = ReadD(packet);
            for (UINT i = 0; i < 6; ++i)
            {
                const UINT duration = ReadD(packet);
                if (!duration || duration > 31536000)
                    return false;
                request.durations[i] = static_cast<SQLINTEGER>(duration);
            }
            const UINT accountId = ReadD(packet);
            if (!accountId || accountId > INT_MAX)
                return false;
            request.accountId = static_cast<SQLINTEGER>(accountId);
            if (!ReadString(packet, request.accountName, 33) || !request.accountName[0])
                return false;
            const UINT characterId = ReadD(packet);
            if (characterId > INT_MAX)
                return false;
            request.characterId = static_cast<SQLINTEGER>(characterId);
            if (!ReadString(packet, request.characterName, 33) ||
                !ReadString(packet, request.reason, 65) ||
                !ReadString(packet, request.primary, 65) ||
                !ReadString(packet, request.recoveryA, 65) ||
                !ReadString(packet, request.recoveryB, 65))
                return false;
            return request.now > 0 && Hex(request.primary, 64) && !ZeroKey(request.primary) &&
                Hex(request.recoveryA, 64) && Hex(request.recoveryB, 64) && request.reason[0] != 0;
        }

        void LogSqlError(SQLHSTMT handle, const WCHAR* operation)
        {
            SQLWCHAR state[6] = {0};
            SQLWCHAR message[512] = {0};
            SQLINTEGER nativeCode = 0;
            SQLSMALLINT length = 0;
            const SQLRETURN result = SQLGetDiagRecW(SQL_HANDLE_STMT, handle, 1, state,
                &nativeCode, message, 512, &length);
            if (SQL_SUCCEEDED(result))
                g_Log.AddU(CLog::Error,
                    L"[GXSecurityIL SQL] operation[%s] state[%s] code[%d] detail[%s]",
                    operation, state, nativeCode, message);
            else
                g_Log.AddU(CLog::Error, L"[GXSecurityIL SQL] operation[%s] failed", operation);
        }

        // Use the native Cached connection pool, with ODBC bound parameters.
        // No SQL text contains account/character names or keys.
        class Statement
        {
            DBConn connection;
            SQLHSTMT handle;
            SQLLEN indicators[16];
            SQLUSMALLINT nextParameter;
            SQLULEN previousTimeout;
            bool timeoutChanged;

        public:
            Statement() : handle(connection.GetStatementHandle()), nextParameter(1),
                previousTimeout(0), timeoutChanged(false)
            {
                memset(indicators, 0, sizeof(indicators));
                SQLFreeStmt(handle, SQL_CLOSE);
                SQLFreeStmt(handle, SQL_UNBIND);
                SQLFreeStmt(handle, SQL_RESET_PARAMS);
                SQLINTEGER attributeLength = 0;
                if (SQL_SUCCEEDED(SQLGetStmtAttr(handle, SQL_ATTR_QUERY_TIMEOUT,
                    &previousTimeout, sizeof(previousTimeout), &attributeLength)))
                {
                    timeoutChanged = SQL_SUCCEEDED(SQLSetStmtAttr(handle, SQL_ATTR_QUERY_TIMEOUT,
                        reinterpret_cast<SQLPOINTER>(30), SQL_IS_UINTEGER));
                }
            }

            ~Statement()
            {
                SQLFreeStmt(handle, SQL_CLOSE);
                SQLFreeStmt(handle, SQL_UNBIND);
                SQLFreeStmt(handle, SQL_RESET_PARAMS);
                if (timeoutChanged)
                    SQLSetStmtAttr(handle, SQL_ATTR_QUERY_TIMEOUT,
                        reinterpret_cast<SQLPOINTER>(previousTimeout), SQL_IS_UINTEGER);
            }

            SQLHSTMT Handle() const { return handle; }

            bool Text(WCHAR* value, SQLULEN maxChars)
            {
                if (nextParameter > 16)
                    return false;
                SQLLEN& length = indicators[nextParameter - 1];
                length = static_cast<SQLLEN>(wcslen(value) * sizeof(WCHAR));
                const SQLRETURN result = SQLBindParameter(handle, nextParameter++, SQL_PARAM_INPUT,
                    SQL_C_WCHAR, SQL_WVARCHAR, maxChars, 0, value,
                    static_cast<SQLLEN>((maxChars + 1) * sizeof(WCHAR)), &length);
                return SQL_SUCCEEDED(result);
            }

            bool Integer(SQLINTEGER& value)
            {
                if (nextParameter > 16)
                    return false;
                SQLLEN& length = indicators[nextParameter - 1];
                length = 0;
                return SQL_SUCCEEDED(SQLBindParameter(handle, nextParameter++, SQL_PARAM_INPUT,
                    SQL_C_SLONG, SQL_INTEGER, 10, 0, &value, sizeof(value), &length));
            }

            bool BigInteger(__int64& value)
            {
                if (nextParameter > 16)
                    return false;
                SQLLEN& length = indicators[nextParameter - 1];
                length = 0;
                return SQL_SUCCEEDED(SQLBindParameter(handle, nextParameter++, SQL_PARAM_INPUT,
                    SQL_C_SBIGINT, SQL_BIGINT, 19, 0, &value, sizeof(value), &length));
            }

            bool Execute(const WCHAR* command, SQLSMALLINT expectedColumns)
            {
                if (!SQL_SUCCEEDED(SQLExecDirectW(handle,
                    reinterpret_cast<SQLWCHAR*>(const_cast<WCHAR*>(command)), SQL_NTS)))
                {
                    LogSqlError(handle, L"EXECUTE");
                    return false;
                }
                SQLSMALLINT columns = 0;
                if (!SQL_SUCCEEDED(SQLNumResultCols(handle, &columns)) || columns != expectedColumns)
                {
                    g_Log.AddU(CLog::Error,
                        L"[GXSecurityIL SQL] Invalid result columns expected[%d] actual[%d]",
                        expectedColumns, columns);
                    return false;
                }
                return true;
            }

            bool Finished()
            {
                const SQLRETURN result = SQLMoreResults(handle);
                if (result != SQL_NO_DATA)
                {
                    LogSqlError(handle, L"RESULT_COMPLETION");
                    return false;
                }
                return true;
            }
        };

        bool BindRow(SQLHSTMT handle, SQLUSMALLINT firstColumn, BanRow& row)
        {
            bool ok = true;
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_WCHAR,
                row.primary, sizeof(row.primary), &row.lengths[0]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_WCHAR,
                row.recoveryA, sizeof(row.recoveryA), &row.lengths[1]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_WCHAR,
                row.recoveryB, sizeof(row.recoveryB), &row.lengths[2]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_SLONG,
                &row.strike, sizeof(row.strike), &row.lengths[3]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_SBIGINT,
                &row.expires, sizeof(row.expires), &row.lengths[4]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_SLONG,
                &row.accountId, sizeof(row.accountId), &row.lengths[5]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_WCHAR,
                row.accountName, sizeof(row.accountName), &row.lengths[6]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_SLONG,
                &row.characterId, sizeof(row.characterId), &row.lengths[7]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn++, SQL_C_WCHAR,
                row.characterName, sizeof(row.characterName), &row.lengths[8]));
            ok = ok && SQL_SUCCEEDED(SQLBindCol(handle, firstColumn, SQL_C_WCHAR,
                row.reason, sizeof(row.reason), &row.lengths[9]));
            return ok;
        }

        bool ValidRow(const BanRow& row, bool allowDeleted)
        {
            for (UINT i = 0; i < 10; ++i)
                if (row.lengths[i] == SQL_NULL_DATA)
                    return false;
            return Hex(row.primary, 64) && !ZeroKey(row.primary) &&
                Hex(row.recoveryA, 64) && Hex(row.recoveryB, 64) &&
                row.strike >= (allowDeleted ? 0 : 1) && row.strike <= 6 &&
                row.expires >= 0 && row.expires <= 0xffffffffi64 &&
                ((row.strike > 0 && row.expires > 0) ||
                    (allowDeleted && row.strike == 0 && row.expires == 0));
        }

        void Prefix(CPacket& output, UINT opcode, const WCHAR* token)
        {
            output.WriteC(0x22);
            output.WriteD(opcode);
            output.WriteD(WireVersion);
            output.WriteS(token);
        }

        void WriteRow(CPacket& output, const BanRow& row)
        {
            output.WriteS(row.primary);
            output.WriteS(row.recoveryA);
            output.WriteS(row.recoveryB);
            output.WriteD(row.strike);
            output.WriteD(static_cast<UINT>(row.expires));
        }

        void ReplyApply(CQuerySocket* socket, const WCHAR* token, bool success, bool reused, const BanRow& row)
        {
            CPacket output;
            Prefix(output, CO_REPLY_GXSECURITY_IL_BAN_APPLY, token);
            output.WriteD(success ? 0 : 1);
            output.WriteD(reused ? 1 : 0);
            WriteRow(output, row);
            socket->Send(static_cast<UINT>(output.GetSize()), output.GetBuff());
        }

        void ReplySnapshotBoundary(CQuerySocket* socket, UINT opcode, const WCHAR* token,
            bool success, UINT count)
        {
            CPacket output;
            Prefix(output, opcode, token);
            output.WriteD(success ? 0 : 1);
            output.WriteD(count);
            socket->Send(static_cast<UINT>(output.GetSize()), output.GetBuff());
        }

        bool ExecuteApply(ApplyRequest& request, BanRow& row, bool& reused)
        {
            Statement statement;
            bool ok = statement.Text(request.token, 32) && statement.Text(request.primary, 64) &&
                statement.Text(request.recoveryA, 64) && statement.Text(request.recoveryB, 64) &&
                statement.BigInteger(request.now);
            for (UINT i = 0; i < 6 && ok; ++i)
                ok = statement.Integer(request.durations[i]);
            ok = ok && statement.Integer(request.accountId) && statement.Text(request.accountName, 32) &&
                statement.Integer(request.characterId) && statement.Text(request.characterName, 32) &&
                statement.Text(request.reason, 64);
            if (!ok)
            {
                LogSqlError(statement.Handle(), L"BIND_APPLY_PARAMETERS");
                return false;
            }
            if (!g_sqlConfigured || !statement.Execute(g_applyCommand, 12))
                return false;
            SQLINTEGER success = 0, wasReused = 0;
            SQLLEN successLength = 0, reusedLength = 0;
            if (!SQL_SUCCEEDED(SQLBindCol(statement.Handle(), 1, SQL_C_SLONG,
                    &success, sizeof(success), &successLength)) ||
                !SQL_SUCCEEDED(SQLBindCol(statement.Handle(), 2, SQL_C_SLONG,
                    &wasReused, sizeof(wasReused), &reusedLength)) ||
                !BindRow(statement.Handle(), 3, row))
            {
                LogSqlError(statement.Handle(), L"BIND_APPLY_RESULT");
                return false;
            }
            if (SQLFetch(statement.Handle()) != SQL_SUCCESS || successLength == SQL_NULL_DATA ||
                reusedLength == SQL_NULL_DATA || success != 1 || !ValidRow(row, true))
            {
                LogSqlError(statement.Handle(), L"FETCH_APPLY_RESULT");
                return false;
            }
            reused = wasReused != 0;
            if (SQLFetch(statement.Handle()) != SQL_NO_DATA || !statement.Finished())
            {
                LogSqlError(statement.Handle(), L"APPLY_EXTRA_RESULTS");
                return false;
            }
            return true;
        }

        bool ExecuteSnapshot(std::vector<BanRow>& rows)
        {
            Statement statement;
            if (!g_sqlConfigured || !statement.Execute(g_loadCommand, 10))
                return false;
            BanRow row;
            if (!BindRow(statement.Handle(), 1, row))
            {
                LogSqlError(statement.Handle(), L"BIND_SNAPSHOT_RESULT");
                return false;
            }
            for (;;)
            {
                const SQLRETURN result = SQLFetch(statement.Handle());
                if (result == SQL_NO_DATA)
                    break;
                // Includes truncated strings (SUCCESS_WITH_INFO): never publish a partial snapshot.
                if (result != SQL_SUCCESS || !ValidRow(row, false) || rows.size() >= MaxSnapshotRows)
                {
                    LogSqlError(statement.Handle(), L"FETCH_SNAPSHOT_RESULT");
                    return false;
                }
                rows.push_back(row);
            }
            return statement.Finished();
        }
    }

    void Initialize(const wchar_t* iniFile)
    {
        WCHAR database[129] = {0};
        GetPrivateProfileStringW(L"GXSecurityIL", L"WorldDatabase",
            L"", database, _countof(database), iniFile);

        if (!ValidDatabaseName(database))
        {
            g_sqlConfigured = false;
            g_Log.AddU(CLog::Error,
                L"[GXSecurityIL SQL] Missing/invalid WorldDatabase[%s]. Set [GXSecurityIL] WorldDatabase in l2cache.ini. Allowed: A-Z, a-z, 0-9 and underscore; max 128 chars.",
                database);
            return;
        }

        wcscpy_s(g_worldDatabase, _countof(g_worldDatabase), database);
        g_sqlConfigured = BuildSqlCommands(g_worldDatabase);
        if (!g_sqlConfigured)
        {
            g_Log.AddU(CLog::Error,
                L"[GXSecurityIL SQL] Failed to build SQL commands for WorldDatabase[%s]",
                g_worldDatabase);
            return;
        }

 //       g_Log.AddU(CLog::Blue,
 //           L"[GXSecurityIL SQL] WorldDatabase[%s]", g_worldDatabase);
    }

    bool __cdecl ApplyBan(CQuerySocket* socket, const unsigned char* packet)
    {
        ApplyRequest request;
        BanRow row;
        bool reused = false;
        bool success = false;
        try
        {
            success = ReadApply(packet, request) && ExecuteApply(request, row, reused);
        }
        catch (...)
        {
            g_Log.AddU(CLog::Error, L"[GXSecurityIL SQL] APPLY exception; GameServer must retry same token");
        }
        if (!success)
            g_Log.AddU(CLog::Error, L"[GXSecurityIL SQL] APPLY failed token[%s]", request.token);
        ReplyApply(socket, request.token, success, reused, row);
        return false;
    }

    bool __cdecl LoadBans(CQuerySocket* socket, const unsigned char* packet)
    {
        WCHAR token[33] = {0};
        std::vector<BanRow> rows;
        bool success = false;
        try
        {
            const UINT version = ReadD(packet);
            success = ReadString(packet, token, 33) && version == WireVersion && Hex(token, 32) &&
                ExecuteSnapshot(rows);
        }
        catch (...)
        {
            g_Log.AddU(CLog::Error, L"[GXSecurityIL SQL] SNAPSHOT exception; existing GameServer bans retained");
        }
        if (!success)
        {
            g_Log.AddU(CLog::Error, L"[GXSecurityIL SQL] SNAPSHOT failed token[%s]", token);
            rows.clear();
        }
        const UINT count = static_cast<UINT>(rows.size());
        ReplySnapshotBoundary(socket, CO_REPLY_GXSECURITY_IL_BANS_BEGIN, token, success, count);
        if (success)
        {
            for (UINT i = 0; i < count; ++i)
            {
                CPacket output;
                Prefix(output, CO_REPLY_GXSECURITY_IL_BANS_ROW, token);
                output.WriteD(i);
                WriteRow(output, rows[i]);
                socket->Send(static_cast<UINT>(output.GetSize()), output.GetBuff());
            }
        }
        ReplySnapshotBoundary(socket, CO_REPLY_GXSECURITY_IL_BANS_END, token, success, count);
        return false;
    }
}
