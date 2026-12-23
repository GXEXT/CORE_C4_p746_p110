#pragma once
#include "ClassicEconomy.h"

namespace Wire110
{
    // Optional services are separate from the native handler table. A recognized
    // frame is not permission to perform a transaction missing from C4.
    enum ServiceCode {
        ServiceBase=0x7200, ServiceReply=0x7400, Off=0,
        ItemLink,
        LoadKeys,
        SaveKeys,
        RemoveBuff,
        MailItems,
        Inbox,
        Outbox,
        Vote,
        Contacts,
        Points,
        Products,
        FriendDetail,
        Commissions,
        SaleList,
        Registered,
        Recruit,
        Applicants,
        Drafts,
        Abilities,
        RaidSpawn,
        RaidInfo
    };
    struct ServiceRule { int key;const char* fields;int action; };
    inline const ServiceRule* Service(int sub)
    {
        static const ServiceRule table[]={
            {0x1e, "D", ItemLink},
            {0x21, "", LoadKeys},
            {0x22, "B", SaveKeys},
            {0x48, "DDD", RemoveBuff},
            {0x62, "", MailItems},
            {0x63, "SDSSM", Off},
            {0x64, "", Inbox},
            {0x65, "L", Off},
            {0x66, "D", Off},
            {0x67, "D", Off},
            {0x68, "D", Off},
            {0x69, "", Outbox},
            {0x6a, "L", Off},
            {0x6b, "D", Off},
            {0x6c, "D", Off},
            {0x72, "DL", Off},
            {0x75, "D", Off},
            {0x76, "D", Off},
            {0x77, "DDD", Off},
            {0x7b, "D", Vote},
            {0x81, "S", Off},
            {0x82, "S", Off},
            {0x83, "", Contacts},
            {0x86, "", Points},
            {0x87, "", Products},
            {0x88, "?", Off},
            {0x89, "DD", Off},
            {0x8a, "", Off},
            {0x94, "N", FriendDetail},
            {0x95, "NS", Off},
            {0x98, "", Commissions},
            {0x99, "D", Off},
            {0x9a, "DSQQD", Off},
            {0x9c, "QDD", Off},
            {0x9d, "DDDDS", SaleList},
            {0x9e, "Q", Off},
            {0x9f, "Q", Off},
            {0xa0, "", Registered},
            {0xd3, "D", Off},
            {0xd4, "DDDSDDDD", Recruit},
            {0xd5, "DDSSDD", Off},
            {0xd6, "D", Off},
            {0xd7, "DDS", Off},
            {0xd8, "", Off},
            {0xd9, "D", Applicants},
            {0xda, "DD", Off},
            {0xdb, "DDD", Off},
            {0xdc, "DDDSDD", Drafts},
            {0xdd, "DD", Off},
            {0xde, "", Off},
            {0xe9, "DAAA", Off},
            {0xea, "", Abilities},
            {0xeb, "", Off},
            {0x106, "", Off},
            {0x107, "", Off},
            {0x10e, "", Off},
            {0x129, "L", RaidSpawn},
            {0x12a, "", RaidInfo},
        };
        int lo=0,hi=sizeof(table)/sizeof(table[0]);
        while(lo<hi)
        {
            int mid=lo+(hi-lo)/2;
            if(table[mid].key==sub)return table+mid;
            if(table[mid].key<sub)lo=mid+1;else hi=mid;
        }
        return 0;
    }
    inline bool ReadGroup(Reader& r,int width,int limit)
    {
        int n=r.d();if(!Rows(r,n,width) || n>limit)return false;
        r.take(n*width);return r.valid;
    }
    inline bool Fields(Reader r,const char* fields)
    {
        for(;*fields && r.valid;++fields)
        {
            switch(*fields)
            {
            case 'C':r.c();break;
            case 'H':r.h();break;
            case 'D':r.d();break;
            case 'Q':r.q();break;
            case 'S':if(r.str().n>4096)return false;break;
            case 'N':
                {
                    View name=r.str();
                    if(!name.n || name.n>48)return false;
                    break;
                }
            case 'L':if(!ReadGroup(r,4,4093))return false;break;
            case 'A':if(!ReadGroup(r,8,2046))return false;break;
            case 'M':
                {
                    int n=r.d();
                    if(n<0 || n>8 || !Rows(r,n,12))return false;
                    r.take(n*12);if(n || r.left)r.q();break;
                }
            case 'B':
                {
                    int length=r.d();if(length<1 || length>=8000)return false;
                    r.take(length);break;
                }
            case '?':if(r.left)r.d();break;
            default:return false;
            }
        }
        return r.valid && !r.left;
    }
    inline int OptionalRequest(int sub,const unsigned char* p,int n)
    {
        const ServiceRule* rule=Service(sub);
        if(!rule || !Fields(Reader(p,n),rule->fields))return -1;
        return ServiceBase+sub;
    }

    // Empty views and explicit negative list responses when an optional
    // service has no local entries. No fabricated orders, currencies or items.
    inline bool EmptyView(Writer& w,int action,int now,int object)
    {
        switch(action)
        {
        case Inbox:case Outbox:w.h(action==Inbox?0xab:0xad);w.d(now);w.d(0);
            if(action==Inbox)w.zeros(8);
            break;
        case MailItems:w.h(0xb3);w.d(0);break;
        case Contacts:w.h(0xd4);w.d(0);break;
        case Points:w.h(0xd6);w.d(object);w.q(0);w.d(0);break;
        case Products:w.h(0x185);w.zeros(29);break;
        case Commissions:w.h(0xf3);w.d(0);break;
        case SaleList:case Registered:w.h(0xf7);w.d(action==SaleList?-1:-2);break;
        case Recruit:w.h(0x141);w.d(1);w.d(1);w.d(0);break;
        case Applicants:w.h(0x144);w.d(0);break;
        case Drafts:w.h(0x146);w.d(0);break;
        case Abilities:w.h(0x15f);w.zeros(24);break;
        case RaidInfo:w.h(0x1ba);break;
        default:return false;
        }
        return w.valid;
    }
    // 110-only replies are addressed by a server-side marker. These helpers
    // validate full lists as well as empty ones. There is no route from a
    // client-provided subcode to this reply dispatcher.
    inline const char* FixedReply(int code)
    {
        switch(code)
        {
        case 0x71:return "B";
        case 0x81:return "DS";
        case 0xa8:return "D";
        case 0xaa:return "D";
        case 0xb4:return "DDDD";
        case 0xb5:return "D";
        case 0xbc:return "DD";
        case 0xc0:return "SD";
        case 0xc1:return "DD";
        case 0xc2:return "DD";
        case 0xd6:return "DQD";
        case 0xec:return "DNDDHHDDSDDSCCCDS";
        case 0xf2:return "D";
        case 0xf4:return "DDQQDD";
        case 0xf5:return "D";
        case 0xf6:return "D";
        case 0xfb:return "DDD";
        case 0xfd:return "D";
        case 0x100:return "DD";
        case 0x112:return "";
        case 0x13a:return "D";
        case 0x13c:return "D";
        case 0x140:return "D";
        case 0x142:return "DDSSDD";
        case 0x143:return "DSSDDDSS";
        case 0x145:return "DS";
        case 0x147:return "";
        case 0x175:return "D";
        case 0x189:return "CQDQQQQQQQQQQCQDDDDDDQ";
        case 0x1b9:return "L";
        case 0x1ba:return "";
        case 0x1c5:return "DQS";
        case 0x1c6:return "DQS";
        default:return 0;
        }
    }
    inline bool ClassicItem(Reader& r)
    {
        int flag=r.c();if(flag>1)return false;
        r.take(40+8*flag);return r.valid;
    }
    inline bool EffectList(Reader r,bool kind)
    {
        r.d();int count=r.h();
        if(!Rows(r,count,kind?16:14))return false;
        for(int i=0;i<count && r.valid;++i)
        {
            r.take(8);if(kind && r.h()!=1)return false;
            if(r.h()==32767)r.d();r.d();
        }
        return r.valid && !r.left;
    }
    inline bool ReplyRows(int sub,Reader r)
    {
        int n=0;
        switch(sub)
        {
        case 0x6d:if(!ClassicItem(r))return false;break;
        case 0xab:case 0xad:
            r.d();n=r.d();
            if(!Rows(r,n,36))return false;
            for(int i=0;i<n && r.valid;++i)
            {
                if(sub==0xab){int kind=r.d();if(kind==4 || kind==5)r.d();}
                r.d();r.str();r.str();r.take(28);
            }
            if(sub==0xab)r.take(8); // reception includes message and slot fees
            break;
        case 0xac:case 0xae:
            r.take(sub==0xac?20:12);r.str();r.str();r.str();n=r.d();
            if(!Rows(r,n,45))return false;
            for(int i=0;i<n;++i){if(!ClassicItem(r))return false;r.d();}
            r.take(16);break;
        case 0xb3:case 0xf3:
            n=r.d();if(!Rows(r,n,41))return false;
            for(int i=0;i<n;++i)if(!ClassicItem(r))return false;
            break;
        case 0xd4:
            n=r.d();if(!Rows(r,n,2))return false;
            for(int i=0;i<n && r.valid;++i)r.str();
            break;
        case 0xe6:return EffectList(r,false) || EffectList(r,true);
        case 0xf7:
            {
                int type=r.d();
                if(type==-1 || type==-2)break;
                if(type!=2 && type!=3)return false;
                r.take(8);n=r.d();if(!Rows(r,n,71))return false;
                for(int i=0;i<n;++i){r.take(28);r.str();if(!ClassicItem(r))return false;}
                break;
            }
        case 0xf8:case 0xf9:
            {
                int ok=r.d();if(!ok)break;
                if(ok!=1)return false;
                if(sub==0xf8){r.take(20);if(!ClassicItem(r))return false;}
                else r.take(16);
                break;
            }
        case 0x13f:
            r.str();r.str();r.take(8);n=r.d();
            if(n!=0 && n!=1)return false;
            if(n)r.d();r.str();break;
        case 0x141:
            r.take(8);n=r.d();if(!Rows(r,n,42))return false;
            r.take(n*8);
            for(int i=0;i<n && r.valid;++i)
            {
                r.take(8);r.str();r.str();r.take(12);r.str();r.take(8);
            }
            break;
        case 0x144:case 0x146:
            n=r.d();if(!Rows(r,n,sub==0x144?14:18))return false;
            for(int i=0;i<n && r.valid;++i){r.d();r.str();r.take(sub==0x144?8:12);}
            break;
        case 0x15f:
            r.take(20);n=r.d();return Exact(r,n,8);
        case 0x185:
            r.take(25);n=r.d();if(!Rows(r,n,18))return false;
            for(int i=0;i<n && r.valid;++i){r.take(17);int items=r.c();r.take(items*8);}
            break;
        default:return false;
        }
        return r.valid && !r.left;
    }
    inline bool SendService(Reader& r,Writer& w)
    {
        int code=r.h();if(!r.valid)return false;
        const char* shape=FixedReply(code);
        if(shape?!Fields(r,shape):!ReplyRows(code,r))return false;
        w.c(0xfe);w.h(code);w.copy(r.take(r.left));return Done(r,w);
    }
}