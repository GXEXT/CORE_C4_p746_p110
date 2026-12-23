#pragma once
#include "ClassicEconomy.h"
namespace Wire110
{
    inline bool Seals(Reader& r,Writer& w)
    {
        w.c(0xfb);int type=r.c();w.c(type);
        if(type==1)
        {
            w.copy(r.take(15));
            for(int k=0;k<2;++k)
            {
                for(int j=0;j<(k?3:5);++j)w.q((unsigned int)r.d());
                w.c(r.c());
            }
        }
        else if(type==2)
        {
            w.copy(r.take(3));int count=r.c();w.c(count);
            if(!Rows(r,count,15))return false;
            for(int i=0;i<count;++i)
            {
                w.copy(r.take(5));
                for(int side=0;side<2;++side)
                {
                    w.q((unsigned int)r.d());int n=r.c();w.c(n);
                    if(!Rows(r,n,2))return false;
                    for(int k=0;k<n;++k)w.str(r.str());
                }
            }
        }
        else w.copy(r.take(r.left));
        return Done(r,w);
    }
    inline bool Race(Reader& r,Writer& w)
    {
        int mode=r.d(),stage=r.d(),speed=r.d();
        if(!r.valid)return false;
        // The reference represents eight lanes as static racers and 20 speed samples.
        static const int radius[]={16,15,19,23,18,17,13,10};
        static const int height[]={9,8,5,8,11,13,7,9};
        w.c(0xe3);w.d(mode);w.d(stage);w.d(8);
        for(int i=0;i<8;++i)
        {
            int y=181875+58*(7-i);
            w.d(1+i);w.d(1031003+i);w.d(14107);w.d(y);w.d(-3566);
            w.d(12080);w.d(y);w.d(-3566);w.f(height[i]);w.f(radius[i]);w.d(120);
            for(int j=0;j<20;j++)w.c(mode?0:speed);
        }
        r.take(r.left);
        return Done(r,w);
    }
    inline bool World(int id,Reader& r,Writer& w,const Context& ctx)
    {
        switch(id)
        {
        case 0x0b:w.c(5);w.copy(r.take(24));w.q(r.d());w.d(r.d());w.zeros(3);break;
        case 0x0c:w.c(0x16);w.copy(r.take(24));w.c(r.d());w.q(r.d());r.d();w.zeros(4);break;
        case 0x29:case 0x2a:
            w.c(id==0x29?0x23:0x24);w.copy(r.take(id==0x29?20:16));
            w.d(r.left?r.d():0);break;
        case 0xa6:
            w.c(0xb9);w.d(1);w.copy(r.take(6));w.d(r.left?r.d():0);break;
        case 0x4c:
            {
                int object=r.d(),door=r.d();
                w.c(0x9f);w.d(door);w.d(object);w.d(1);w.copy(r.take(8));
                w.d(ctx.closed);w.copy(r.take(20));break;
            }
        case 0x4d:
            w.c(0x4d);w.copy(r.take(28));break;
        case 0x62:
            // The native build may append a fourth DWORD. The first three
            // are object, angle and direction. Source-110 sets the last one.
            if(r.left!=12 && r.left!=16)return false;
            w.c(0x7a);w.copy(r.take(12));if(r.left)r.d();w.d(65535);break;
        case 0x63:
            if(r.left!=8 && r.left!=12 && r.left!=16)return false;
            w.c(0x61);w.copy(r.take(8));r.take(r.left);w.d(65535);w.d(0);break;
        case 0x86:w.c(0x8c);w.copy(r.take(16));w.ints(ctx.pos,3);break;
        case 0x98:
            w.c(0x9e);w.d(r.d());w.str(r.str());w.copy(r.take(20));w.d(r.left?r.d():0);break;
        case 0x99:
            w.c(0x9f);w.copy(r.take(8));w.d(0);w.d(1);w.d(1);w.d(1);w.zeros(20);break;
        case 0xa0:w.c(0xa6);w.d(1);w.str(r.str());break;
        case 0xc7:
            if(r.left!=24 && r.left!=40)return false;
            w.c(0xd6);w.copy(r.take(r.left));w.zeros(45-w.size);break;
        case 0xdd:return Race(r,w);
        case 0xf5:return Seals(r,w);
        default:return false;
        }
        return Done(r,w);
    }
}
