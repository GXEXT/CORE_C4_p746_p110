#pragma once
#include "ClassicEconomy.h"
#include "ClassicRoutes.h"
namespace Wire110
{
    inline int SkillPair(Writer& w,int id,int level,const Context& ctx)
    {
        return SkillCode(w,id,level,ctx.baseLevel);
    }
    inline bool Party(int id,Reader& r,Writer& w,const Context& ctx)
    {
        if(id==0xee)
        {
            w.c(0xf4);w.copy(r.take(8));int n=r.d();w.d(n);
            if(!Exact(r,n,10))return false;
            for(int i=0;i<n;++i)
            {
                int skill=r.d(),lvl=r.h(),duration=r.d();
                w.d(skill);int base=SkillPair(w,skill,lvl,ctx);
                w.d(ctx.abnormal?ctx.abnormal(skill,base):0);
                if(duration>32767){w.h(32767);w.d(duration);}
                else w.h(duration<0?0:duration);
            }
        }
        else if(id==0x96)
        {
            w.c(0x9c);w.d(r.d());int n=r.d();w.d(n);
            if(!Rows(r,n,28))return false;
            for(int i=0;i<n;++i)
            {
                w.d(r.d());w.str(r.str());w.copy(r.take(12));r.d();w.d(r.d());
                w.str(r.str());w.zeros(12);
            }
        }
        else if(id==0x3a)
        {
            w.c(0x3a);w.d(r.d());w.d(0);
        }
        else
        {
            w.c(id);int n=1;
            if(id==0x4e)
            {
                w.d(r.d());w.c(r.d());n=r.d();
                if(n>255 || !Rows(r,n,46))return false;
                w.c(n);
            }
            else if(id==0x4f)w.copy(r.take(8));
            for(int i=0;i<n;++i)
            {
                int object=r.d();View name=r.str();
                w.d(object);if(id==0x52)w.h(255);else w.str(name);
                w.copy(r.take(24));if(id!=0x52)w.d(0);
                w.c(r.d());w.h(r.d());
                if(id!=0x52)
                {
                    int status=r.d();w.c(id==0x4e?status:0);w.h(r.d());
                    if(!r.valid)return false;
                    if(id==0x4e && (!ctx.companion || !ctx.companion(object,w)))w.d(0);
                }
            }
        }
        return Done(r,w);
    }
    inline bool Social(int id,Reader& r,Writer& w,const Context& ctx)
    {
        switch(id)
        {
        case 0x7a:
            {
                int n=r.d();w.c(0x58);w.d(n);
                if(!Rows(r,n,14))return false;
                for(int i=0;i<n;++i)
                {
                    w.d(r.d());w.str(r.str());w.copy(r.take(8));w.zeros(8);
                }
                break;
            }
        case 0x7d:w.c(0x83);w.c(1);w.str(r.str());break;
        case 0x6c:case 0xae:
            {
                w.c(id==0x6c?0x6a:0xaf);w.d(0);w.d(r.d());int size=r.d();
                if(size!=r.left)return false;
                w.d(size);w.copy(r.take(size));break;
            }
        case 0x83:w.c(0x89);w.d(0);w.d(r.d());w.str(r.str());w.str(r.str());break;
        case 0xa8:w.c(0xbb);w.d(r.d());w.h(0);w.h(0);w.str(r.str());break;
        case 0xcd:
            w.c(0xcd);w.d(0);w.copy(r.take(24));w.d(r.left?r.d():0);break;
        case 0xce:
            {
                int object=r.d();unsigned int old=r.d();
                // The two clan war flags moved down one bit on Classic.
                int relation=(old & 0x1ff0) | ((old & 0x18000)>>1);
                w.c(0xce);w.c(4);w.h(1);w.d(object);w.d(relation);
                w.c(r.d());w.d(int(0u-(unsigned)r.d()));w.c(r.d());break;
            }
        default:return Party(id,r,w,ctx);
        }
        return Done(r,w);
    }
    // Source-110 SkillAcquireDB::ShowSkillInfo uses FE FC for ordinary
    // class learning. Never lose requirements of a clan or special trainer.
    // Use the native form if the class, cost or requirement shape differs.
    inline bool LearnDetail110(Reader source,int required,Writer& target)
    {
        if(required<1 || required>80 || source.left<20)return false;
        int skill=source.d(),rank=source.d(),sp=source.d(),mode=source.d(),count=source.d();
        if(skill<=0 || rank<=0 || rank>100 || sp<0 || mode || count<0 || count>1)return false;
        int item=0,qty=0;
        if(count==1 && source.left==16)
        {
            if(source.d()!=1)return false;
            item=source.d();qty=source.d();
            if(source.d()!=0 || item<=0 || qty<=0)return false;
        }
        else if(count==1 && source.left==8)
        {
            if(source.d()!=0 || source.d()!=0)return false;
            count=0;
        }
        else if(count || source.left)return false;
        if(!source.valid || source.left)return false;
        target.c(0xfe);target.h(0xfc);target.d(skill);target.d(rank);target.q(sp);
        target.h(required);target.h(0);target.d(count);
        if(count){target.d(item);target.q(qty);}
        target.d(0);
        return true;
    }
    inline bool Skills(int id,Reader& r,Writer& w,const Context& ctx)
    {
        if(id==0x8a)
        {
            int kind=r.d(),n=r.d();
            if(!Exact(r,n,20))return false;
            w.c(0xfe);w.h(0xfa);w.h(kind);w.h(n);
            for(int i=0;i<n;++i)
            {
                int skill=r.d(),level=r.d();w.d(skill);SkillPair(w,skill,level,ctx);
                w.c(r.d());w.q(r.d());w.c(r.d());
            }
        }
        else if(id==0x8b)
        {
            if(LearnDetail110(r,ctx.learnLevel,w))
            {
                r.take(r.left);
                return Done(r,w);
            }
            int skill=r.d(),level=r.d();
            w.c(0x91);w.d(skill);SkillPair(w,skill,level,ctx);w.q(r.d());int mode=r.d();w.d(mode);
            int n=r.d();
            // SkillMaster and ClanSys also send 1, count, (item, amount)*, 0.
            if(n==1 && (r.left==8 || (mode==2 && r.left>16)))
            {
                int count=r.d();
                if(count<0 || count>800 || r.left!=8*count+4)return false;
                w.d(count);
                for(int i=0;i<count;++i){w.d(1);w.d(r.d());w.q(r.d());w.d(0);}
                if(r.d()!=0)return false;
            }
            else
            {
                if(!Exact(r,n,16))return false;
                w.d(n);
                for(int i=0;i<n;++i){w.copy(r.take(8));w.q(r.d());w.d(r.d());}
            }
        }
        else if(id==0x76)
        {
            w.c(0x54);w.d(0);w.d(r.d());
            int skill=r.d(),level=r.d(),n=r.d();
            if(!Exact(r,n,4))return false;
            w.d(skill);SkillPair(w,skill,level,ctx);w.d(n);w.copy(r.take(r.left));
        }
        else if(id==0xf4)
        {
            w.c(0xfa);int skill=r.d(),level=r.d();
            w.d(skill);SkillPair(w,skill,level,ctx);w.d(r.d());
        }
        else if(id==0x58)
        {
            int n=r.d();if(!Exact(r,n,13))return false;
            w.c(0x5f);w.d(n);
            for(int i=0;i<n;++i)
            {
                int passive=r.d(),lvl=r.d(),skill=r.d(),disabled=r.c();
                w.d(passive);SkillPair(w,skill,lvl,ctx);w.d(skill);w.d(-1);
                const RouteInfo* choice=ctx.level>75?Routes(skill):0;
                w.c(disabled);w.c(choice && choice->next(lvl)?1:0);
            }
            w.d(0);
        }
        else if(id==0x6d)
        {
            w.c(0x6b);w.d(ctx.player);w.d(r.d());int ms=r.d();w.d(ms);w.d(r.left?r.d():ms);
        }
        else if(id==0x80)
        {
            int n=r.h();if(!Rows(r,n,8))return false;
            w.c(0x86);w.h(n);w.copy(r.take(n*8));
            int items=r.h();if(!Exact(r,items,16))return false;
            r.take(r.left);
            unsigned char mask[128];memset(mask,0,sizeof(mask));
            for(int i=0;i<32;++i)
            {
                int q=ctx.quests[i];
                if(q)mask[q/8]|=1<<(q%8);
            }
            w.bytes(mask,sizeof(mask));
        }
        else return false;
        return Done(r,w);
    }
}
