#pragma once
#include "ClassicEconomy.h"
namespace Wire110
{
    // Source-110 Item.cpp uses different increments for armor past +4.
    // Estimate only: C4 calculates and credits the actual reward itself.
    inline __int64 Crystals(int type,int grade,int base,int plus,bool full)
    {
        if(type<0 || type>2 || grade<1 || grade>5 || base<1 || plus<0 || plus>65535)return 0;
        int units=plus;
        if(type==0){if(plus>3)units+=plus-3;}
        else
        {
            if(plus>3 && full)++units;
            if(plus>4)units+=2*(plus-4);
        }
        return (__int64)base+grade*units;
    }
    inline bool EnchantChoice(int scroll,int crystal,int kind,int grade,int item)
    {
        if(crystal<1 || crystal>5 || grade!=crystal || (item>=6611 && item<=6621))return false;
        if(scroll==19 || scroll==21)return kind==0;
        if(scroll==20 || scroll==22)return kind==1 || kind==2;
        return false;
    }
    inline bool Result(int id,Reader& r,Writer& w,const Context&)
    {
        if(id==0x81)
        {
            w.c(0x87);w.d(r.d());
            if(r.left==28)w.copy(r.take(28));
            else
            {
                if(r.left==8){w.d(r.d());w.q(r.d());}else w.zeros(12);
                w.zeros(16);
            }
        }
        else return false;
        return Done(r,w);
    }
}