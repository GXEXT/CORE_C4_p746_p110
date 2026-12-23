#pragma once
#include "ClassicSocial.h"
#include "ClassicExRequests.h"
#include "ClassicSide.h"
namespace Wire110
{
    // Index = C4 subopcode. 0x24 has no send in ExPacketsC4.cpp.
    // Skill enchanting (0x18) is handled separately.
    inline int NativeEx(int sub)
    {
        static const unsigned char op[]={
            0, 1,0x0d,0x0e,0x0f,0x10,0x1c,0x1d,2,3,4,5,6,7,8,9,
            10,11,12,0x1e,0x1f,0x27,0x28,0x29,0,0x20,0x21,0x22,0x23,0x24,0x25,0x26,
            0x2b,0x2c,0x79,0x7a,0,0x12,0x13,0x1a,0x1b,0x7b,0x7c,0x7d,0x2d,0x2e,0x2f,0x30,
            0x31};
        return sub>=0 && sub<(int)sizeof(op)?op[sub]:0;
    }
    inline bool GroupInfo(Reader& r,Writer& w,bool revised)
    {
        w.str(r.str());w.d(revised?r.d():0);w.d(r.d());
        int n=r.d();w.d(n);
        if(!Rows(r,n,revised?10:6))return false;
        for(int i=0;i<n;++i)
        {
            w.str(r.str());w.d(revised?r.d():0);w.d(r.d());
        }
        return Done(r,w);
    }
    inline bool ManorDetails(int sub,Reader& r,Writer& w)
    {
        if(sub==0x1b)
        {
            int size=r.d();if(!r.valid || size<0 || size>4090)return false;
            w.d(size);
            for(int i=0;i<size;++i)w.d(i+1);
            r.take(r.left);return Done(r,w);
        }
        if(sub==0x1c || sub==0x1d)w.copy(r.take(9));
        else if(sub==0x1e)w.c(r.c());
        else w.d(r.d());
        int n=r.d();w.d(n);
        if(!Rows(r,n,10))return false;
        for(int i=0;i<n;++i)
        {
            if(sub==0x1c || sub==0x1d)
            {
                w.d(r.d());w.q(r.d());w.q(r.d());w.q(r.d());
                if(sub==0x1c)r.d();else w.copy(r.take(5));
            }
            else if(sub==0x22)
            {
                w.d(r.d());w.q(r.d());w.q(r.d());w.c(r.c());continue;
            }
            else w.copy(r.take(sub==0x1e?16:(sub==0x21?12:8)));
            for(int j=0;j<2;++j)
            {
                int items=r.c();w.c(items);w.copy(r.take(items*4));
            }
            if(sub==0x1f || sub==0x20)
            {
                w.copy(r.take(16));w.q(r.d());w.q(r.d());
                if(sub==0x20)w.c(r.c());
                w.q(r.d());w.q(r.d());
                if(sub==0x20)w.c(r.c());
            }
            else if(sub==0x21)
            {
                w.d(r.d());w.q(r.d());w.q(r.d());w.c(r.c());w.q(r.d());
            }
            if(!r.valid || !w.valid)return false;
        }
        return Done(r,w);
    }
    inline bool EventData(int sub,Reader& r,Writer& w)
    {
        if(sub==3)
        {
            w.d(r.d());int enabled=r.c();w.c(enabled);
            if(enabled){w.c(r.c());w.str(r.str());w.str(r.str());w.copy(r.take(12));}
        }
        else if(sub==4 || sub==8 || sub==0x10 || sub==0x29)
        {
            w.copy(r.take(sub==4?1:sub==8?4:sub==0x10?8:5));w.str(r.str());
            int bytes=sub==4?0:sub==8?32:sub==0x10?16:20;
            w.copy(r.take(bytes));if(sub==0x10)w.d(0);
        }
        else if(sub==0x0a || sub==0x28)
        {
            w.copy(r.take(8));int n=r.d();
            if(!Exact(r,n,sub==0x0a?10:1))return false;
            w.d(n);w.copy(r.take(r.left));
        }
        else if(sub==0x27){w.str(r.str());w.d(0);}
        else if(sub==0x30)
        {
            Reader src=r;Writer dst=w;
            if(GroupInfo(src,dst,true)){r=src;w=dst;return true;}
            return GroupInfo(r,w,false);
        }
        else
        {
            if(sub==6)w.copy(r.take(5));
            else if(sub==0x0e)w.d(r.d());
            else if(sub==0x2f)
            {
                w.copy(r.take(6));w.str(r.str());w.c(r.c());w.str(r.str());w.c(r.c());
            }
            int n=r.d();w.d(n);
            if(!Rows(r,n,8))return false;
            for(int i=0;i<n;++i)
            {
                if(sub==2){w.d(r.d());w.str(r.str());w.str(r.str());}
                else if(sub==6){w.d(r.d());w.str(r.str());w.copy(r.take(40));}
                else if(sub==0x0e){w.d(r.d());w.str(r.str());w.copy(r.take(16));w.d(0);}
                else if(sub==0x23)
                {
                    for(int j=0;j<3;++j){w.str(r.str());w.d(r.d());}
                    w.d(r.d());w.d(0);
                }
                else if(sub==0x2f){w.copy(r.take(6));w.str(r.str());w.copy(r.take(8));}
                else return false;
                if(!r.valid || !w.valid)return false;
            }
        }
        return Done(r,w);
    }
    inline bool ClassicEx(Reader& r,Writer& w,int sub,const Context& ctx)
    {
        int newer=NativeEx(sub);
        if(!newer)return false;
        w.c(0xfe);w.h(newer);
        if(sub>=0x1b && sub<=0x22)return ManorDetails(sub,r,w);
        switch(sub)
        {
        case 0x01:case 0x16:w.copy(r.take(20));break;
        case 0x05:w.copy(r.take(12));break;
        case 0x07:case 0x0b:case 0x1a:w.d(r.d());break;
        case 0x09:w.copy(r.take(28));break;
        case 0x0c:case 0x14:w.copy(r.take(5));break;
        case 0x0d:case 0x0f:case 0x11:case 0x19:case 0x25:case 0x26:
        case 0x2c:case 0x2d:break;
        case 0x13:w.copy(r.take(20));w.zeros(8);break;
        case 0x15:w.copy(r.take(14));w.c(0);break;
        case 0x17:
            {
                int n=r.d();bool il=Exact(r,n,20);
                if(!il && !Exact(r,n,16))return false;
                w.d(0);w.d(n);
                for(int i=0;i<n;++i){w.copy(r.take(8));r.take(il?12:8);}
                break;
            }
        case 0x2a:
            {
                w.d(r.d());int n=r.d();w.d(n);
                if(!Exact(r,n,10))return false;
                for(int i=0;i<n;++i)
                {
                    int skill=r.d(),level=r.h(),time=r.d();
                    w.d(skill);SkillPair(w,skill,level,ctx);
                    w.d(ctx.visual?ctx.visual(skill,level):0);
                    if(time>=65535){w.h(65535);w.d(time);}else w.h(time);
                }
                break;
            }
        case 0x2b:w.c(r.c());break;
        default:return EventData(sub,r,w);
        }
        return Done(r,w);
    }
    inline bool ILExtra(Reader& r,Writer& w,int sub,const Context& ctx)
    {
        int op=sub+2;
        switch(sub)
        {
        case 0x38:
            // Custom TeamArenaEvent announcements. Preserve the text even
            // on clients without the Interlude overlay.
            r.take(40);w.c(0x4a);w.d(0);w.d(10);w.h(0);w.d(-1);w.str(r.str());w.h(0);
            return Done(r,w);
        case 0x31:case 0x33:op=sub;break;
        case 0x34:case 0x35:case 0x39:op=sub+1;break;
        case 0x3b:case 0x3c:case 0x3d:case 0x3e:case 0x3f:case 0x40:
        case 0x45:case 0x46:case 0x49:case 0x4a:case 0x4b:case 0x4c:
        case 0x4d:case 0x4e:case 0x4f:case 0x50:case 0x51:case 0x52:
        case 0x53:case 0x54:case 0x55:case 0x56:case 0x57:break;
        default:return false;
        }
        w.c(0xfe);w.h(op);
        switch(sub)
        {
        case 0x31:w.copy(r.take(14));break;
        case 0x33:w.copy(r.take(12));break;
        case 0x34:w.str(r.str());break;
        case 0x35:
            {
                w.d(r.d());int n=r.d();w.d(n);
                if(!Rows(r,n,10))return false;
                for(int i=0;i<n;++i){w.str(r.str());w.copy(r.take(8));w.d(-1);w.d(0);}
                break;
            }
        case 0x39:
            {
                int n=r.d();if(!Exact(r,n,8))return false;
                w.d(n);w.d(0);
                for(int i=0;i<n;++i)
                {
                    int skill=r.d(),level=r.d();w.d(skill);SkillPair(w,skill,level,ctx);
                }
                break;
            }
        case 0x3b:w.copy(r.take(76));break;
        case 0x3c:w.d(r.d());w.str(r.str());w.d(r.d());break;
        case 0x3d:
            w.d(r.d());w.str(r.str());w.str(r.str());w.d(r.d());
            for(int j=0;j<3;++j)w.str(r.str());
            break;
        case 0x3e:
            {
                // CPledge: type, reserved, count, rows Sdd -> type, count, rows Sddddd.
                int mode=r.d();r.d();int n=r.d();
                if(!Rows(r,n,10))return false;
                w.d(mode);w.d(n);
                for(int j=0;j<n;++j){w.str(r.str());w.copy(r.take(8));w.zeros(12);}
                break;
            }
        case 0x3f:w.copy(r.take(8));w.str(r.str());w.str(r.str());break;
        case 0x40:w.d(r.d());break;
        case 0x45:case 0x46:
            {
                int n=r.d();if(!Exact(r,n,sub==0x45?4:20))return false;
                w.d(n);w.copy(r.take(r.left));break;
            }
        case 0x49:w.copy(r.take(16));break;
        case 0x4a:
            {
                int n=r.d();if(!Rows(r,n,10))return false;
                w.d(n);
                for(int j=0;j<n;++j){w.str(r.str());w.copy(r.take(8));}
                break;
            }
        case 0x4b:w.str(r.str());w.d(r.d());break;
        case 0x4c:case 0x4d:case 0x4e:w.d(r.d());break;
        case 0x4f:w.str(r.str());w.copy(r.take(36));break;
        case 0x50:case 0x51:break;
        case 0x52:case 0x55:w.copy(r.take(12));break;
        case 0x53:w.copy(r.take(12));w.q(r.d());w.d(r.d());break;
        case 0x54:w.copy(r.take(8));w.q(r.d());r.d();w.q(0);w.d(r.d());break;
        case 0x56:w.copy(r.take(28));break;
        case 0x57:r.d();w.d(r.d());break;
        default:return false;
        }
        return Done(r,w);
    }
    inline bool ExLayout(int,Reader& r,Writer& w,const Context& ctx)
    {
        Reader initial=r;
        int sub=r.h();if(!r.valid)return false;
        // Equipment and name check have already been serialized for Classic.
        if(sub==0x156 || sub==0x10b || sub==0x12 || sub==0x2e)
        {
            if((sub==0x12 && r.left!=8) || (sub==0x2e && r.left!=28) ||
               (sub==0x10b && r.left!=4) || (sub==0x156 && r.left<11))return false;
            r=initial;return Extended(r,w);
        }
        if(sub==0x60 || sub==0x6b || sub==0xc7 || sub==0x13d || sub==0x13e || sub==0x157 ||
           sub==0x158 || sub==0x159 || sub==0xea)return SideLayout(sub,r,w);
        if(sub==ServiceReply)return SendService(r,w);
        if(sub==0x166)
        {
            w.c(0xfe);w.h(sub);w.copy(r.take(12));return Done(r,w);
        }
        if(sub==PreviewReply || sub==EstimateReply || sub==SupportReply)
        {
            w.c(0xfe);
            if(sub==PreviewReply){w.h(0x82);w.d(r.d());}
            if(sub==EstimateReply){w.h(0xe1);w.d(1);w.d(r.d());w.q(r.q());w.f(100.0);}
            if(sub==SupportReply)w.h(0x153);
            return Done(r,w);
        }
        if(sub==EnchantTreeReply)
        {
            w.c(0xfe);w.h(0x2a);w.copy(r.take(16));int n=r.d();
            if(!Exact(r,n,4))return false;
            w.d(n);w.copy(r.take(r.left));return Done(r,w);
        }
        if(sub==0x18)
        {
            // Native C4 sends SP, XP, chance and requirements. The 746
            // SendEnchantSkillInfo hook writes XP as F instead of D.
            int id=r.d(),level=r.d(),sp=r.d();
            if(r.left>=16 && (r.left-16)%16==0)r.f();else r.d();
            int rate=r.d(),n=r.d();
            if(!Exact(r,n,16))return false;
            w.c(0xfe);w.h(0x5f);w.d(3);w.d(id);SkillPair(w,id,level,ctx);
            w.q(sp);w.d(rate);w.d(n);
            for(int j=0;j<n;++j){r.d();w.d(r.d());w.d(r.d());r.d();}
            return Done(r,w);
        }
        if(sub<=0x30)return ClassicEx(r,w,sub,ctx);
        return ILExtra(r,w,sub,ctx);
    }
}
