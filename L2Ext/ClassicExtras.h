#pragma once
#include "ClassicSocial.h"
#include "ClassicNotice.h"
namespace Wire110
{
    // EP30 Global 110 has no usable text template for message 8242.
    // Deliver the string to this recipient only, via the native announcement
    // layout. Do not broadcast or send a second system message.
    inline bool TextNotice(Reader& r,Writer& w,View text,bool normalize)
    {
        w.c(0x4a);w.d(0);w.d(10);w.h(0);w.d(-1);
        if(normalize)NoticeText(w,text);else w.str(text);
        w.h(0);
        return Done(r,w);
    }
    inline bool Message(Reader& r,Writer& w,const Context& ctx)
    {
        int msg=r.d(),n=r.d();
        if(msg<0 || msg>65535 || n>255 || !Rows(r,n,6))return false;
        if(n==0 && !r.left)
        {
            const wchar_t* text=ServerText(msg);
            if(text)
            {
                return TextNotice(r,w,View((const unsigned char*)text,(int)wcslen(text)*2),false);
            }
        }
        if(n==1 && (msg==614 || msg==8242 || CustomNotice(msg)))
        {
            Reader look=r;
            if(look.d()==0)
            {
                View text=look.str();
                if(!look.valid || look.left)return false;
                r=look;
                return TextNotice(r,w,text,CustomNotice(msg));
            }
        }
        w.c(0x62);w.h(msg);w.c(n);
        for(int i=0;i<n;++i)
        {
            int kind=r.d();w.c(kind);
            switch(kind)
            {
            case 0:w.str(r.str());break;
            case 1:case 2:case 3:case 5:case 14:w.d(r.d());break;
            case 4:
                {
                    int skill=r.d(),level=r.d();
                    w.d(skill);SkillPair(w,skill,level,ctx);break;
                }
            case 6:w.q(r.q());break;
            case 7:w.copy(r.take(12));break;
            default:return false;
            }
        }
        return Done(r,w);
    }
    inline bool MacroList110(Reader& r,Writer& w)
    {
        int type=r.c();w.c(0xe8);w.c(type);w.copy(r.take(6));
        if(type && r.left)
        {
            w.d(r.d());w.str(r.str());w.str(r.str());w.str(r.str());w.d(r.c());
            int count=r.c();if(!Rows(r,count,9))return false;
            w.c(count);
            for(int i=0;i<count;++i){w.copy(r.take(7));w.str(r.str());}
        }
        return Done(r,w);
    }
    inline bool Henna(int id,Reader& r,Writer& w)
    {
        if(id==0xe2 || id==0xe5)
        {
            w.c(id==0xe2?0xee:0xe6);
            w.q(r.d());w.d(r.d());int n=r.d();w.d(n);
            if(!Exact(r,n,20))return false;
            for(int i=0;i<n;++i)
            {
                w.copy(r.take(8));w.q(r.d());w.q(r.d());w.d(r.d());
            }
        }
        else if(id==0xe3 || id==0xe6)
        {
            w.c(id==0xe3?0xe4:0xe7);
            w.copy(r.take(8));w.q(r.d());w.q(r.d());w.d(r.d());w.q(r.d());
            for(int i=0;i<6;++i){w.d(r.d());w.h(r.c());}
            w.zeros(id==0xe3?4:16);
        }
        else
        {
            w.c(id==0xe4?0xe5:0xf0);
            for(int i=0;i<6;++i)w.h((signed char)r.c());
            w.d(0);w.d(r.d());int n=r.d();w.d(n);
            if(!Exact(r,n,8))return false;
            for(int j=0;j<n;++j){w.copy(r.take(8));w.zeros(12);}
        }
        return Done(r,w);
    }
    inline bool Recipes(int id,Reader& r,Writer& w)
    {
        w.c(id+6);
        if(id==0xda)
        {
            w.copy(r.take(20));w.zeros(17);return Done(r,w);
        }
        w.copy(r.take(12));
        if(id==0xd8)
        {
            int available=r.d();w.d(available);
            if(!Rows(r,available,8))return false;
            w.copy(r.take(available*8));
        }
        else w.q(r.d());
        int n=r.d();if(!Exact(r,n,12))return false;
        w.d(n);
        for(int i=0;i<n;++i){w.copy(r.take(8));w.q(r.d());}
        return Done(r,w);
    }
    inline bool PetFrame(Reader& r,Writer& w)
    {
        int mode=r.d(),pet=r.d(),npc=r.d();r.d();
        w.c(0xb2);w.c(mode);w.d(pet);w.d(npc);w.copy(r.take(16));r.d();
        w.copy(r.take(8));
        for(int i=0;i<8;++i)w.h(r.d());
        w.copy(r.take(44));r.c();int run=r.c(),battle=r.c(),dead=r.c();r.c();
        w.c(2);w.d(-1);w.str(r.str());w.d(-1);w.str(r.str());r.d();
        w.c(r.d());w.d(int(0u-(unsigned)r.d()));w.copy(r.take(24));
        w.q((unsigned int)r.d());w.c(r.d());
        if(r.left==90)w.copy(r.take(24)); // extended from SummonInfo.cpp
        else if(r.left==78)for(int j=0;j<3;++j)w.q((unsigned int)r.d());
        else return false;
        int s[14];r.ints(s,14);
        w.ints(s,4);w.ints(s+6,3);w.ints(s+4,2);w.zeros(12);w.ints(s+9,3);
        r.c();w.c(s[13]);w.c(r.c());w.c(r.d());w.c(r.d());
        w.zeros(12); // no additional stats, visual state list empty on C4
        w.c(2 | ((run || dead)?4:0) | (battle?8:0) | (s[13]?32:0));
        return Done(r,w);
    }
    inline bool Extra(int id,Reader& r,Writer& w,const Context& ctx)
    {
        switch(id)
        {
        case 0x64:return Message(r,w,ctx);
        case 0x6e:
            // C4 showboard uses a one-byte display flag with variable HTML strings.
            // No new services are advertised by the bridge.
            w.c(0x7b);w.c(r.c());w.copy(r.take(r.left));break;
        case 0xb0:w.c(0xb1);w.d(r.d());w.d(ctx.petId);break;
        case 0xb1:return PetFrame(r,w);
        case 0xb5:
            w.c(0xb6);w.copy(r.take(20));w.str(r.str());w.copy(r.take(28));
            if(r.left==24)w.copy(r.take(24));
            else if(r.left==12)for(int j=0;j<3;++j)w.q((unsigned int)r.d());
            else return false;
            w.d(1);break;
        case 0xd8:case 0xd9:case 0xda:return Recipes(id,r,w);
        case 0xe2:case 0xe3:case 0xe4:case 0xe5:case 0xe6:case 0xea:return Henna(id,r,w);
        case 0xe7:return MacroList110(r,w);
        default:return false;
        }
        return Done(r,w);
    }
}
