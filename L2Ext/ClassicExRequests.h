#pragma once
#include "ClassicRequests.h"
#include "ClassicServices.h"
namespace Wire110
{
    // These are internal only: a Classic user request never selects a native
    // opcode or a function address directly. Follows CUserExPacket::Handle.
    enum { EnchantRoutes=0x7101, RefreshBag=0x7102, EnchantTreeReply=0x7103,
        Stop=0x7104, SelectPrevious, WholeStore, SelectItem, CancelItem,
        ClearSupport, Estimate, CancelEstimate, PreviewReply, EstimateReply, SupportReply };
    inline bool EXName(Reader& r,int limit=48)
    {
        View name=r.str();return r.valid && name.n<limit;
    }
    inline bool ManorOrder(int sub,unsigned char* payload,int bytes)
    {
        Reader r(payload,bytes);
        unsigned char tmp[16384];Writer w(tmp,bytes);
        if(sub!=2)w.d(r.d());
        int count=r.d();w.d(count);
        if(count<=0 || !Exact(r,count,sub==4?21:20))return false;
        for(int i=0;i<count;++i)
        {
            w.copy(r.take(sub==2?12:4));
            if(!Narrow(r,w,sub==2?1:0))return false;
            if(sub!=2 && !Narrow(r,w,0))return false;
            if(sub==4)w.c(r.c());
        }
        if(!Done(r,w))return false;
        memcpy(payload,tmp,w.size);memset(payload+w.size,0,bytes-w.size);
        return true;
    }
    inline bool EnchantRequest(Reader& r,unsigned char* data,int sub)
    {
        int type=r.d(),skill=r.d(),base=r.h(),path=r.h();
        if(!r.valid || r.left || type<0 || skill<=0 || !base || path<=100 || path>170)return false;
        if(path>130 && path<141)return false;
        // Only normal C4 enchanting is supported. Never downgrade an alternative mode.
        if(sub==0x0f && type!=0 && type!=3)return false;
        memcpy(data,&skill,4);memcpy(data+4,&path,4);memset(data+8,0,4);
        return true;
    }
    inline int RequestSub(int sub,unsigned char* body,int n)
    {
        Reader r(body,n);
        if(!r.valid || n>16379)return -1;
        switch(sub)
        {
        case 0x01:return !n?8:-1;
        case 0x02:case 0x03:case 0x04:return ManorOrder(sub,body,n)?sub+7:-1;
        case 0x05:return EXName(r,1024) && !r.left?0x0c:-1;
        case 0x06:case 0x08:return EXName(r) && !r.left?sub+7:-1;
        case 0x07:return n>=4?0x0e:-1;
        case 0x09:case 0x0a:case 0x0b:return n>=4?sub-8:-1;
        case 0x0c:return EXName(r) && !r.left?4:-1;
        case 0x0d:return n>=8?5:-1;
        case 0x0e:return n==8?EnchantRoutes:-1;
        case 0x0f:case 0x43:return EnchantRequest(r,body,sub)?(sub==0x0f?7:6):-1;
        case 0x10:return n==4?16:-1;
        case 0x11:
            {
                int size=r.d();return r.valid && size>=0 && size==r.left?17:-1;
            }
        case 0x12:
            r.d();return EXName(r) && EXName(r) && !r.left?0x19:-1;
        case 0x13:return 0x1a;
        case 0x14:case 0x16:
            r.d();return EXName(r) && !r.left?sub+7:-1;
        case 0x15:return EXName(r) && r.left==4?0x1c:-1;
        case 0x17:return n>=8?0x1e:-1;
        case 0x1b:return EXName(r) && r.left==4?0x27:-1;
        case 0x1c:return n==12?0x28:-1;
        case 0x25:return !n?0x17:-1;
        case 0x26:return n==4?0x29:-1;
        case 0x27:return n==8?0x2a:-1;
        case 0x28:case 0x3e:
            if(n!=16 && n!=20)return -1;
            r.take(12);
            if(n==20)
            {
                __int64 q=r.q();if(q<1 || q>0x7fffffff)return -1;
                memset(body+16,0,4);
            }
            else if(r.d()<1)return -1;
            return sub==0x28?0x2b:0x2c;
        case 0x29:return 0x12;
        case 0x2a:case 0x2b:return sub-8;
        case 0x2c:
            r.d();if(!EXName(r))return -1;
            r.d();return EXName(r) && !r.left?0x24:-1;
        case 0x2d:return n>=4?0x26:-1;
        case 0x2f:return EXName(r) && !r.left?0x14:-1;
        case 0x30:return n==4?0x15:-1;
        case 0x31:return n>=16?0x16:-1;
        case 0x3d:return 0x18;
        case 0x3f:case 0x40:return n>=4?sub-18:-1;
        case 0x41:return n>=16?0x2f:-1;
        case 0x42:return !n?0x30:-1;
        case 0x47:return EXName(r,58) && !r.left?WholeStore:-1;
        case 0x49:return n==4?SelectItem:-1;
        case 0x4b:return !n?CancelItem:-1;
        case 0x8e:
            {
                int object=r.d();__int64 amount=r.q();
                return n==12 && object!=0 && amount==1?Estimate:-1;
            }
        case 0x8f:return !n?CancelEstimate:-1;
        case 0xe4:return !n?ClearSupport:-1;
        case 0xed:return !n?Stop:-1;
        case 0xfe:return n==4?SelectPrevious:-1;
        case 0x73:return !n?RefreshBag:-1;
        case 0x85:return n>=1?0x13:-1;
        default:return OptionalRequest(sub,body,n);
        }
    }
    inline bool NormalizeEX(unsigned char* body,int bytes,bool authenticated,bool playing)
    {
        if(!body || !authenticated || bytes<2 || bytes>16381)return false;
        Reader r(body,bytes);int sub=r.h();
        if(!playing)
        {
            if(sub==0x33)return r.left==0; // return to the roster
            if(sub!=0xa9)return false;     // check the proposed name
            View name=r.str();
            return r.valid && !r.left && name.n>=2 && name.n<=32;
        }
        int mapped=RequestSub(sub,body+2,bytes-2);
        if(mapped<1)return false;
        unsigned short native=(unsigned short)mapped;
        memcpy(body,&native,2);return true;
    }
}
