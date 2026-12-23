#pragma once
#include "ClassicEconomy.h"
namespace Wire110
{
    // GMUserInfoFix is a direct hook in Packets.cpp. This is the inspected
    // actor, not the inspector. Copy only values supplied by its native record.
    inline bool GMCharacter(Reader& r,Writer& w,const Context& ctx)
    {
        w.c(0x95);w.copy(r.take(20));w.str(r.str());
        w.copy(r.take(12));int level=r.d();w.d(level);__int64 xp=r.q();
        if(!r.valid)return false;
        w.q(xp);w.f(ctx.fraction?ctx.fraction(level,xp):0);
        w.copy(r.take(24));w.zeros(8);w.copy(r.take(16));
        w.q((unsigned int)r.d());w.copy(r.take(12));
        // Object ids and templates expand from 17 to 33 paperdoll slots.
        for(int p=0;p<2;++p){w.copy(r.take(68));w.zeros(64);}
        int aug[17];r.ints(aug,17);w.zeros(64);
        w.d(aug[7]&65535);w.d((unsigned int)aug[7]>>16);w.zeros(8);
        w.d(aug[14]&65535);w.d((unsigned int)aug[14]>>16);
        w.c(0);w.c(1);w.d(0);w.h(0);
        w.copy(r.take(40));w.zeros(12);
        w.d(r.d());w.d(0u-(unsigned)r.d());w.copy(r.take(32+32+16));
        w.str(r.str());w.copy(r.take(12+3+8+4+16));
        r.take(6);int noble=r.c(),hero=r.c();r.take(13);
        int color=r.d(),move=r.c(),rank=r.d();r.d();
        int title=r.d();r.take(8);
        // Source-110 serializes the second field as a single byte.
        w.c(move);w.c(321&255);w.d(rank);w.c(noble);w.c(hero);w.d(color);w.d(title);
        w.zeros(32); // elemental and extra attributes absent from C4
        return Done(r,w);
    }
    inline bool GMList(Reader& r,Writer& w,bool named)
    {
        w.c(0x97);
        if(named)
        {
            View name=r.str();
            if(!r.valid || name.n<2 || name.n>128)return false;
            Reader chars(name.data,name.n);
            while(chars.left)if(chars.h()<0x20)return false;
            w.str(name);
        }
        int n=r.d();if(!Exact(r,n,13) && !Exact(r,n,12))return false;
        bool il=Exact(r,n,13);w.d(n);
        for(int j=0;j<n;++j)
        {
            w.copy(r.take(12));w.d(-1);w.c(il?r.c():0);w.c(0);
        }
        return Done(r,w);
    }
    inline bool Inspection(int id,Reader& r,Writer& w,const Context& ctx)
    {
        if(id==0x8f)return GMCharacter(r,w,ctx);
        if(id==0x91)
        {
            Reader test=r;int n=test.d();
            return GMList(r,w,!Exact(test,n,13) && !Exact(test,n,12));
        }
        return false;
    }
}