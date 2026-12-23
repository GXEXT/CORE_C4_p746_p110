#pragma once
#include "ClassicEconomy.h"
namespace Wire110
{
    // Extra packets in Source-110 UserInfo.cpp and PlayerAction.cpp.
    // Emitted with final subcodes. Avoid overlap with native C4 EX.
    inline bool SideLayout(int sub,Reader& r,Writer& w)
    {
        w.c(0xfe);w.h(sub);
        switch(sub)
        {
        case 0x60:
            {
                int n=r.d();if(!Exact(r,n,4))return false;
                w.d(n);w.copy(r.take(r.left));break;
            }
        case 0x6b:w.d(r.d());w.c(r.c());w.d(r.d());break;
        case 0xc7:
            {
                int n=r.h();if(!Rows(r,n,41))return false;
                w.h(n);
                for(int i=0;i<n;++i)
                {
                    int mask=r.c();if(mask>1)return false;
                    w.c(mask);w.copy(r.take(40+mask*8));
                }
                if(r.h()!=0)return false;
                w.h(0);break;
            }
        case 0x13d:w.d(r.d());break;
        case 0x13e:w.q(r.q());w.d(r.d());break;
        case 0x157:
            {
                w.d(r.d());int n=r.h();w.h(n);
                if(!Rows(r,n,2))return false;
                w.copy(r.take(2*n));w.d(r.d());break;
            }
        case 0x158:
            {
                w.copy(r.take(8));int n=r.d();
                if(!Exact(r,n,2))return false;
                w.d(n);w.copy(r.take(r.left));break;
            }
        case 0x159:w.d(r.d());w.c(r.c());w.copy(r.take(12));break;
        case 0xea:
            {
                w.c(r.c());w.copy(r.take(8));int n=r.d();
                if(n>4 || !Exact(r,n,13))return false;
                w.d(n);w.copy(r.take(r.left));break;
            }
        default:return false;
        }
        return Done(r,w);
    }
    // Source-110 SkillAcquireDB::ExAcquireSkillInfo. This independent
    // Classic character-panel list is NOT the C4 trainer response FE FA.
    // Input: row count, then id, rank, SP, level, item, quantity as DWORDs.
    // A caller needs approved offers from the character learning service.
    // Do not send this instead of an NPC list or fabricate available skills.
    inline bool SkillOffers(Reader& r,Writer& w,bool liveLayout)
    {
        int count=r.d();
        if(count>65535 || !Exact(r,count,24))return false;
        w.c(0x90);w.h(count);
        for(int i=0;i<count;++i)
        {
            int id=r.d(),rank=r.d(),sp=r.d(),required=r.d(),item=r.d(),amount=r.d();
            if(id<=0 || rank<=0 || rank>65535 || sp<0 || required<=0 || required>255 ||
               item<0 || amount<0 || ((item==0)!=(amount==0)))return false;
            w.d(id);w.h(rank);w.q(sp);w.c(required);w.c(0);w.c(item!=0);
            if(item){w.d(item);w.q(amount);}
            w.c(0);
            if(liveLayout)w.h(0);
            if(!w.valid)return false;
        }
        return Done(r,w);
    }
    inline void Actions(Writer& w)
    {
        // User::SendBasicActionList, exactly the three ranges and four gaps.
        w.c(0xfe);w.h(0x60);w.d(261);
        for(int i=0;i<=92;++i)if(i!=75 && i!=91)w.d(i);
        for(int j=1000;j<=1155;++j)if(j!=1085 && j!=1105)w.d(j);
        for(int k=5000;k<=5015;++k)w.d(k);
    }
    inline void Cubics(Writer& w,const SideInfo& s)
    {
        w.c(0xfe);w.h(0x157);w.d(s.id);w.h(s.cubicCount);w.copy(s.cubeIds);w.d(0);
    }
    inline void Fishing(Writer& w,const SideInfo& s)
    {
        w.c(0xfe);w.h(0x159);w.d(s.id);w.c(s.fishing?1:0);
        if(s.fishing)w.copy(s.point);else w.zeros(12);
    }
    inline void Effects(Writer& w,int id,bool translucent,bool shop,bool protectedSpawn)
    {
        w.c(0xfe);w.h(0x158);w.d(id);w.d(0);w.d(int(translucent)+int(shop)+int(protectedSpawn));
        if(translucent)w.h(21);if(shop)w.h(8);if(protectedSpawn)w.h(22);
    }
    inline void QuestRow(Writer& w,int object,int item,unsigned int count,int slot,int enchant)
    {
        w.c(0);w.d(object);w.d(item);w.c(0);w.q(count);
        w.c(3);w.c(0);w.h(0);w.q((unsigned int)slot);
        w.c(enchant);w.c(0);w.d(0);w.d(-9999);w.c(1);
    }
}