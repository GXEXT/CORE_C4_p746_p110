#pragma once

class CQuerySocket;

// GameServer <-> Cached only; this does not change the client wire protocol.
namespace GXSecurityILCached
{
    // Reads [GXSecurityIL] WorldDatabase from l2cache.ini and builds the SQL procedure calls.
    void Initialize(const wchar_t* iniFile);

    bool __cdecl ApplyBan(CQuerySocket* socket, const unsigned char* packet);
    bool __cdecl LoadBans(CQuerySocket* socket, const unsigned char* packet);
}
