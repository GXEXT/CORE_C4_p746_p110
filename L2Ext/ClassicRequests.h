#pragma once
#include "ClassicEconomy.h"
namespace Wire110
{
    // All ids here are C4 ids, after the Classic client table. Body length
    // excludes the frame header and opcode. C4 owns all gameplay decisions.
    inline bool Narrow(Reader& r,Writer& w,int low=1,int high=0x7fffffff)
    {
        __int64 x=r.q();
        if(!r.valid || x<low || x>high)return false;
        w.d((int)x);
        return w.valid;
    }
    inline bool Order(int id,Reader& r,Writer& w)
    {
        int width=12,limit=87;
        bool head=true,price=false;
        switch(id)
        {
        case 0x1e:width=16;limit=90;break; // NPC sale
        case 0x1f:limit=60;break;
        case 0x31:head=false;break;
        case 0x32:head=false;limit=199;break;
        case 0x74:width=20;limit=8;price=true;break;
        case 0x79:width=20;limit=11;price=true;break;
        case 0x91:width=54;head=false;limit=19;price=true;break;
        case 0x96:width=42;limit=9;price=true;break;
        case 0x9f:break;
        case 0xb2:head=false;limit=39;break;
        default:return false;
        }
        if(head)w.d(r.d());
        int n=r.d();w.d(n);
        if((n==0 && id!=0xb2) || n>limit || !Exact(r,n,width))return false;
        for(int i=0;i<n;++i)
        {
            w.d(r.d());
            if(id==0x1e || id==0x91)w.d(r.d());
            if(id==0x96)w.copy(r.take(8));
            if(!Narrow(r,w,id==0xb2?0:1))return false;
            if(price && !Narrow(r,w))return false;
            if(id==0x91 || id==0x96)
            {
                // C4 cannot represent extra enhancement/visual constraints.
                View extra=r.take(id==0x91?30:14);
                for(int j=0;j<extra.n;++j)if(extra.data[j])return false;
            }
        }
        return Done(r,w);
    }
    inline bool MacroRequest(Reader& r,Writer& w)
    {
        w.d(r.d());
        for(int k=0;k<3;++k)
        {
            View s=r.str();if(!r.valid || s.n>2046)return false;
            w.str(s);
        }
        int icon=r.d(),n=r.c();
        if(icon<0 || icon>255 || n>12 || !Rows(r,n,9))return false;
        w.c(icon);w.c(n);
        for(int i=0;i<n;++i)
        {
            w.copy(r.take(7));View cmd=r.str();
            if(cmd.n>2046)return false;
            w.str(cmd);
        }
        return Done(r,w);
    }
    inline bool RequestFields(int id,Reader& r,Writer& w)
    {
        switch(id)
        {
        case 0x12: // object, amount, drop point
            w.d(r.d());if(!Narrow(r,w))return false;
            w.copy(r.take(12));break;
        case 0x16:
            if(r.d()!=1)return false;
            w.d(1);w.d(r.d());if(!Narrow(r,w))return false;break;
        case 0xa7:
            w.copy(r.take(8));if(!Narrow(r,w,1,10000))return false;
            // Optional client-side enchant preview does not override the server list.
            r.take(r.left);break;
        case 0xb6:
            w.copy(r.take(8));if(!Narrow(r,w,0))return false;break;
        case 0x5f:r.c();w.d(r.d());break;
        case 0x7b:r.d();w.str(r.str());break;
        case 0x59:case 0x8b:case 0x8c:
            w.d(r.d());
            if(r.left==4){int amount=r.d();if(amount<1)return false;w.d(amount);}
            else if(!Narrow(r,w))return false;
            break;
        case 0xc1:return MacroRequest(r,w);
        default:return Order(id,r,w);
        }
        return Done(r,w);
    }
    // Never expose a partial rewrite to the native dispatcher. Changing the
    // enclosing TCP length would cause it to consume a second frame incorrectly.
    inline bool NormalizeFields(int id,unsigned char* body,int bytes)
    {
        if(!body || bytes<0 || bytes>16381)return false;
        unsigned char scratch[16384];
        Reader r(body,bytes);Writer w(scratch,bytes);
        if(!RequestFields(id,r,w) || !Done(r,w) || w.size>bytes)return false;
        memcpy(body,scratch,w.size);
        if(bytes>w.size)memset(body+w.size,0,bytes-w.size);
        return true;
    }
    inline bool Request(int id,unsigned char* body,int bytes)
    {
        switch(id)
        {
        case 0x12:case 0x16:case 0x1e:case 0x1f:case 0x31:case 0x32:
        case 0x59:case 0x5f:case 0x74:case 0x79:case 0x7b:case 0x8b:case 0x8c:
        case 0x91:case 0x96:case 0x9f:case 0xa7:case 0xb2:case 0xb6:case 0xc1:
            return NormalizeFields(id,body,bytes);
        case 0x58:
            {
                // EnchantItem. There is no support item in C4.
                Reader r(body,bytes);int target=r.d();
                return r.valid && target && (bytes==4 || (bytes==8 && !r.d()));
            }
        case 0x24:return bytes>=8; // Invite object and subunit
        case 0x25:return bytes>=4; // Invite reply
        case 0x6b:case 0x6c:return bytes>=12;
        case 0x2f:return bytes>=9;
        default:return true;
        }
    }
}
