#pragma once
#include "Protocol110Tables.h"

namespace Wire110
{
    enum { Unknown=0, Classic=110, Interlude=746, Ignore=0xff };
    // The length includes the two byte TCP frame header and the one byte opcode.
    inline int Identify(unsigned char op, const unsigned char* body, int n)
    {
        if (!body || n < 7 || n > 16384) return Unknown;
        int version=0;
        memcpy(&version, body, 4);
        if (op==0 && version==Interlude) return Interlude;
        if (op==0x0e && version==Classic && n>=11+(int)sizeof(Hello110)
            && memcmp(body+8, Hello110, sizeof(Hello110))==0) return Classic;
        return Unknown;
    }
    inline bool StringWithTail(const unsigned char* p, int len, int limit, int tail)
    {
        for(int i=0;i+2<=len && i<limit;i+=2)
            if (!p[i] && !p[i+1]) return len-i-2>=tail;
        return false;
    }
    inline int Incoming(int version, unsigned char op, const unsigned char* p, int length)
    {
        if(version==Interlude) return op;
        if(version!=Classic || !p || op>=sizeof(Client) || length<0 || length>16381) return Ignore;
        int id=Client[op];
        switch(id)
        {
        case 0: return Ignore; // no renegotiation
        case 8: if(!StringWithTail(p,length,32,20)) return Ignore; break;
        case 0x0b: if(!StringWithTail(p,length,34,48)) return Ignore; break;
        case 0x0c: case 0x0d: case 0x11: case 0x62: if(length<4) return Ignore; break;
        case 0x01: if(length<24) return Ignore; break;
        case 0x04: case 0x0a: if(length<17) return Ignore; break;
        case 0x48: if(length<20) return Ignore; break;
        case 0xd0: if(length<2) return Ignore; break;
        }
        return id;
    }
    inline unsigned char Outgoing(int version, unsigned char id)
    {
        return version==Classic && id<sizeof(Server) ? Server[id] : id;
    }
}
