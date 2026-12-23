#pragma once
#include "ClassicEconomy.h"
namespace Wire110
{
    // CPledge emits an IL row with an object id, including zero for an
    // offline member. 110 also expects an online flag after each update.
    inline bool ClanRow(Reader& r,Writer& w,bool add,bool update)
    {
        w.str(r.str());w.copy(r.take(16));int object=r.d();
        w.d(object);w.d(r.d());
        if(update)w.d(r.d());
        if(!add)w.c(object!=0);
        return r.valid && w.valid;
    }
    inline bool ClanRoster(int id,Reader& r,Writer& w,const Context&)
    {
        if(id==0x88)
        {
            // CPledge update: Classic repeats the state before the hall,
            // reserves two extra header fields and appends one final DWORD.
            int clan=r.d(),crest=r.d(),level=r.d(),castle=r.d(),hall=r.d();
            int rank=r.d(),reputation=r.d(),state=r.d(),guilty=r.d();
            w.c(0x8e);w.d(clan);w.d(0);w.d(crest);w.d(level);w.d(castle);
            w.d(state);w.d(hall);w.d(0);w.d(rank);w.d(reputation);w.d(state);w.d(guilty);
            w.d(r.d());w.str(r.str());w.copy(r.take(12));w.d(0);
            return Done(r,w);
        }
        if(id==0x54 || id==0x55)
        {
            w.c(id==0x54?0x5b:0x5c);
            return ClanRow(r,w,id==0x55,id==0x54) && Done(r,w);
        }
        bool admin=id==0x90;
        w.c(admin?0x96:0x5a);
        if(admin){w.d(0);w.str(r.str());w.copy(r.take(8));}
        else {w.copy(r.take(12));w.d(0);}
        w.str(r.str());w.str(r.str());
        int crest=r.d(),level=r.d(),castle=r.d(),hall=r.d(),rank=r.d();
        int reputation=r.d(),state=r.d(),reserved=r.d(),ally=r.d();
        w.d(crest);w.d(level);
        if(admin)
        {
            w.d(castle);w.d(hall);w.d(0);w.d(10);w.d(reputation);w.d(state);w.d(0);w.d(reserved);
        }
        else
        {
            w.d(0);w.d(castle);w.d(0);w.d(hall);w.d(rank);w.d(reputation);w.d(state);w.d(reserved);
        }
        w.d(ally);w.str(r.str());w.copy(r.take(8));w.d(0);
        int members=r.d();if(!Rows(r,members,26))return false;
        w.d(members);
        for(int i=0;i<members;++i)if(!ClanRow(r,w,false,false))return false;
        return Done(r,w);
    }
}