#include "StdAfx.h"
#include "MultiProtocol.h"
#include "PacketHandler.h"
#include "Protocol110.h"
#include "ClassicFormats.h"
#include "ClassicExRequests.h"
#include "ObjectDB.h"
#include "SkillAcquireDB.h"
#include "CSummon.h"
#include "StaticObjectData.h"
#include "LevelUP.h"

extern "C" INT32 nExpTable[];

namespace MultiProtocol
{
    static bool enabled=false;
    static bool trace=false;

    // Only the format of the native status panel changes. The core still
    // supplies the numeric version, history mode and SG status on each draw.
    static bool labelReady=false;
    static void ShowSupportedProtocols()
    {
        static wchar_t label[] = L"VER[%d+110], %s, %s";
        static const BYTE original[] = { 0x4C,0x8D,0x05,0x55,0xAE,0x3C,0x00 };
        const UINT64 statusLine = 0x644B7C;
        const INT64 distance = reinterpret_cast<INT64>(label) - static_cast<INT64>(statusLine + sizeof(original));
        if (distance < INT_MIN || distance > INT_MAX ||
            memcmp(reinterpret_cast<const void*>(statusLine), original, sizeof(original)) != 0 ||
            wcscmp(reinterpret_cast<const wchar_t*>(0xA0F9D8), L"VER[%d], %s, %s") != 0)
        {
            return;
        }
        g_HookManager.WriteRelativeAddress(statusLine, 3, label, 0);
        labelReady=true;
    }

    void Configure()
    {
        enabled=GetPrivateProfileInt(L"MultiProtocol",L"Enabled",0,g_ConfigFile)!=0;
        trace=enabled && GetPrivateProfileInt(L"MultiProtocol",L"Trace",0,g_ConfigFile)!=0;
        if(enabled)ShowSupportedProtocols();
    }

    void Init()
    {
        if (enabled)
        {
            if(!labelReady)
                g_Log.Add(CLog::Blue, "[Multi] Unrecognized status panel. Keeping the original label.");
            g_Log.Add(CLog::Blue,"[Multi] 746 + 110 per socket; trace=%d",int(trace));
        }
    }

    double ExperienceFraction(int level,__int64 amount)
    {
        // C4 LevelUP.cpp, 82 cumulative entries, including the compressed
        // server levels. The wire value is already uncompressed.
        if(level<1 || level>80)return 0;
        return Wire110::Fraction(amount,CL2LevelUP::GetExperience(nExpTable[level]),
            CL2LevelUP::GetExperience(nExpTable[level+1]));
    }

    bool Enabled(){ return enabled; }
    bool Classic(const CUserSocket* s)
    {
        return enabled && s && s->pED && s->pED->clientRevision==Wire110::Classic;
    }

    void Trace(CUserSocket* s,const char* dir,int wire,int native,int n)
    {
        if(trace && s && s->pED)
            g_Log.Add(CLog::Blue,"[Multi] socket=%d rev=%d %s wire=%02X core=%02X size=%d",
                (int)s->s,(int)s->pED->clientRevision,dir,wire,native,n);
    }

    bool Receive(CUserSocket* s, char* body, int n, BYTE op)
    {
        if(!enabled) return true;
        if(!s || !s->pED || !body || n<3 || n>16384) return false;
        unsigned char* p=(unsigned char*)body;
        LONG version=s->pED->clientRevision;
        if(version==Wire110::Unknown)
        {
            if(op==0 && n>=7)
            {
                int request=0;
                memcpy(&request,p,4);
                if(request==-3 || request==-4) return true; // C4 status requests only
            }
            const LONG detected=Wire110::Identify(op,p,n);
            if(!detected || InterlockedCompareExchange(&s->pED->clientRevision,detected,0)!=0)
            {
                Trace(s,"reject",op,0xff,n);
                s->Close(L"MultiProtocol::Handshake");
                return false;
            }
            if(detected==Wire110::Classic)
            {
                // Remove the extra account field in the normalized packet. Preserve
                // the original frame length so the following TCP frame is untouched.
                int nativeVersion=Wire110::Interlude;
                memcpy(p,&nativeVersion,4);
                memmove(p+4,p+8,n-11);
                memset(p+n-7,0,4);
                p[-1]=0;
            }
            Trace(s,"hello",op,0,n);
            return true;
        }
        int mapped=Wire110::Incoming(version,op,p,n-3);
        if(mapped==Wire110::Ignore || mapped==0)
        {
            Trace(s,"ignore",op,mapped,n);
            return false;
        }
        if(version==Wire110::Classic)
        {
            if(!Wire110::Request(mapped,p,n-3))
            {
                Trace(s,"invalid-request",op,mapped,n);
                return false;
            }
            if(mapped==0xd0)
            {
                unsigned short sub=0;
                memcpy(&sub,p,2);
                Trace(s,"ex",sub,mapped,n);
                const bool playing=s->GetUser()!=0;
                if(!Wire110::NormalizeEX(p,n-3,s->accountId>0,playing))
                {
                    Trace(s,"ignore-ex",sub,mapped,n);
                    return false;
                }
                // C4 does not accept D0 in character selection. Source-110
                // dispatches the lobby commands through the extension itself.
                // Keep the normal socket checks and dispatch exactly once.
                if(!playing)
                {
                    p[-1]=(BYTE)mapped;
                    Trace(s,"lobby",sub,mapped,n);
                    if(PacketHandler::HandleUserPacket(s,p))
                        s->Close(L"MultiProtocol::Lobby");
                    return false;
                }
            }
            p[-1]=(BYTE)mapped;
        }
        Trace(s,"in",op,mapped,n);
        return true; // native dispatcher owns the only invocation of the handler
    }


    // Read inventory under its normal read lock, then send outside of it.
    // This is also used after a quest update, so no serialized snapshot can
    // outlive an item deletion or move to another character.
    static void SendInventorySide(CUserSocket* s,User* u)
    {
        BYTE out[16380];Wire110::Writer w(out,sizeof(out));
        w.c(0xfe);w.h(0xc7);w.h(0);
        unsigned short quests=0;
        int count=0;
        u->inventory.ReadLock(__FILEW__,__LINE__);
        int index=u->inventory.GetFirstItemIndex();
        while(index>=0 && count<430)
        {
            CSharedItemData* item=CSharedItemData::FromIndex(index);
            if(!item){w.valid=false;break;}
            if(item->nItemType==3)
            {
                Wire110::QuestRow(w,item->nObjectID,item->nItemID,item->nItemAmount,
                    item->nSlotType,item->nEnchantLevel);
                ++quests;
            }
            ++count;
            index=item->nNextIndex;
        }
        u->inventory.ReadUnlock();
        if(index>=0 || !w.valid)
        {
            Trace(s,"inventory-count",0xc7,0x1b,count);
            return;
        }
        w.h(0);memcpy(out+3,&quests,2);
        if(w.valid)s->Send("b",w.size,out);
        __int64 adena=u->inventory.GetAdenaAmount();
        Wire110::Writer purse(out,sizeof(out));
        purse.c(0xfe);purse.h(0x13e);purse.q(adena);purse.d(count);
        if(purse.valid)s->Send("b",purse.size,out);
    }
    void EnterClassic(CUserSocket* s,bool changed)
    {
        if(!Classic(s) || !s->pUser || !s->pUser->ValidUser() || !s->pUser->pSD)return;
        BYTE buf[1100];
        if(!changed)
        {
            Wire110::Writer actions(buf,sizeof(buf));
            Wire110::Actions(actions);if(actions.valid)s->Send("b",actions.size,buf);
            InterlockedExchange(&s->pED->pendingWeight,1);
            CPledge* clan=s->pUser->GetPledge();
            if(clan && clan->pSD)
            {
                UserVector online;clan->GetAllMembers(online);
                s->Send("chd",0xfe,0x13d,(int)online.size());
            }
        }
        // Only the active class level is present on a C4 user. Never use
        // offsets from Source-110 or invent levels for inactive subclasses.
        CreatureSharedData* sd=s->pUser->pSD;
        if(sd->nSubClassIndex<4)
        {
            Wire110::Writer cls(buf,sizeof(buf));
            cls.c(0xfe);cls.h(0xea);cls.c(changed?1:0);
            cls.d(sd->nClass);cls.d(sd->nRace);cls.d(1);
            cls.d(sd->nSubClassIndex);cls.d(sd->nClass);cls.d(sd->nLevel);
            cls.c(sd->nSubClassIndex?2:0);
            if(cls.valid)s->Send("b",cls.size,buf);
        }
    }
    // Never call Send from Serialize/Shared: those may hold the queue lock.
    // Coalesce list and delta updates for the same user tick.
    void SendWeight(CUserSocket* s)
    {
        if(!Classic(s) || !s->pUser || !s->pUser->ValidUser() || !s->pUser->pSD)return;
        if(!InterlockedExchange(&s->pED->pendingWeight,0))return;
        CreatureSharedData* sd=s->pUser->pSD;
        s->Send("chddd",0xfe,0x166,sd->nObjectID,sd->nCurrWeight,(int)sd->fMaxLoad);
        SendInventorySide(s,s->pUser);
    }

    void SendUserInfo(CUserSocket* s,const char* data,int n)
    {
        if(!s || !data || n<2) return;
        if(!Classic(s)){s->Send("b",n,data);return;}
        Wire110::Reader r((const BYTE*)data+1,n-1);
        BYTE userInfo[3072],equipment[1024];
        Wire110::Writer w(userInfo,sizeof(userInfo)),slots(equipment,sizeof(equipment));
        Wire110::SideInfo side;
        if(!Wire110::UserInfo(r,w,slots,&side,&ExperienceFraction))
        {
            Trace(s,"invalid-user",0x32,4,n);
            return;
        }
        s->Send("b",w.size,userInfo);
        s->Send("b",slots.size,equipment);
        BYTE extra[1024];
        if(side.cubicCount>0)
        {
            Wire110::Writer cubes(extra,sizeof(extra));Wire110::Cubics(cubes,side);
            if(cubes.valid)s->Send("b",cubes.size,extra);
        }
        User* u=s->pUser;
        if(u && u->ValidUser() && u->pSD && u->pSD->nObjectID==(UINT)side.id)
        {
            Wire110::Writer visuals(extra,sizeof(extra));
            Wire110::Effects(visuals,side.id,u->pSD->pExData && u->pSD->pExData->SkillMod.semiInvisible,
                u->pSD->activateOfflineShopTime!=0,u->pED && u->pED->spawnProtection==2);
            if(visuals.valid)s->Send("b",visuals.size,extra);
        }
        Wire110::Writer hook(extra,sizeof(extra));Wire110::Fishing(hook,side);
        if(hook.valid)s->Send("b",hook.size,extra);
    }

    static bool StackableItem(int id)
    {
        if(id<=0)return false;
        CObject* obj=g_ObjectDB.GetTemplateObject(id);
        CItem* item=obj?obj->SafeCastItem():0;
        return item && item->IsValidItem() && item->pSID && item->pSID->nConsumeType==2;
    }

    static int MaxBaseLevel(int id)
    {
        const Wire110::RouteInfo* route=Wire110::Routes(id);
        return route?route->base:g_SkillAcquireDB.GetMaxNotEnchantedSkillLevel(id);
    }
    static int AbnormalType(int id,int level)
    {
        CSkillInfo* skill=g_SkillDB.GetSkillInfo(id,level);
        return skill?skill->nAbnormalType:0;
    }
    static int AbnormalVisual(int id,int level)
    {
        CSkillInfo* skill=g_SkillDB.GetSkillInfo(id,level);
        return skill?skill->nAbnormalVisualEffect:0;
    }
    static bool PartyPet(int ownerId,Wire110::Writer& w)
    {
        UINT sid=ownerId;
        User* owner=User::GetUserBySID(&sid);
        if(!owner || !owner->ValidUser())return false;
        CSummon* pet=owner->GetSummonOrPet();
        if(!pet || !pet->ValidCreature() || !pet->pSD)return false;
        CreatureSharedData* sd=pet->pSD;
        w.d(1);w.d(sd->nObjectID);w.d(sd->nNpcClassID);w.c(pet->IsPet()?2:1);
        int n=0;while(n<25 && sd->wszName[n])++n;
        w.bytes(sd->wszName,n*2);w.h(0);
        w.d((int)sd->fHP);w.d((int)sd->MaxHP);w.d((int)sd->fMP);w.d((int)sd->MaxMP);
        w.c(sd->nLevel);
        return true;
    }
    static void Describe(CUserSocket* s,BYTE id,Wire110::Reader source,Wire110::Context& ctx)
    {
        ctx.fraction=&ExperienceFraction;
        ctx.baseLevel=&MaxBaseLevel;ctx.visual=&AbnormalVisual;ctx.abnormal=&AbnormalType;ctx.companion=&PartyPet;
        if(id==0x41 || id==0x42)ctx.stackable=&StackableItem;
        if(id==0x86 && source.left>=16)
        {
            UINT rider=source.d();
            User* actor=User::GetUserBySID(&rider);
            if(actor && actor->ValidUser() && actor->pSD)
            {
                ctx.pos[0]=(int)actor->pSD->Pos.x;ctx.pos[1]=(int)actor->pSD->Pos.y;
                ctx.pos[2]=(int)actor->pSD->Pos.z;
            }
        }
        if(id==0x4c && source.left==36)
        {
            UINT oid=source.d();
            CDoor* door=g_DoorDB.GetDoor(source.d());
            if(door && door->IsValidDoor() && door->pSD && door->nObjectID==oid)
                ctx.closed=door->pSD->isOpen?0:1;
        }
        if(id!=0x10 && id!=0x11 && id!=0x1e && id!=0x42 && id!=0x80 &&
            id!=0x6d && id!=0x58 && id!=0xb0 && id!=0x8b)return;
        if(!s || !s->pUser || !s->pUser->ValidUser() || !s->pUser->pSD)return;
        User* u=s->pUser;
        ctx.slots=u->pSD->nCurrSlot;
        ctx.player=u->nObjectID;
        ctx.level=u->pSD->nLevel;
        if(id==0x8b && source.left>=20)
        {
            int skill=source.d(),rank=source.d(),cost=source.d(),mode=source.d();
            if(mode==0 && skill>0 && rank>0 && rank<=100 && cost>=0)
                ctx.learnLevel=g_SkillAcquireDB.ClassicLearnLevel(u->pSD->nClass,skill,rank,cost);
        }
        if(id==0xb0)
        {
            CSummon* pet=u->GetSummonOrPet();
            if(pet && pet->ValidCreature() && pet->pSD)ctx.petId=pet->pSD->nObjectID;
        }
        if(id==0x80)memcpy(ctx.quests,u->pSD->OneTimeQuestBitMap,sizeof(ctx.quests));
        if(id==0x1e && source.left>=6)
        {
            UINT otherId=source.d();
            User* other=User::GetUserBySID(&otherId);
            if(other && other->ValidUser() && other->pSD)
            {
                if(u->IsFriend(other))ctx.mask|=1;
                if(u->pSD->nPledgeID && u->pSD->nPledgeID==other->pSD->nPledgeID)ctx.mask|=2;
                if(u->pSD->nAllianceID && u->pSD->nAllianceID==other->pSD->nAllianceID)ctx.mask|=8;
                if(other->pSD->nBuilder>0)ctx.mask|=16;
                ctx.traderLevel=other->pSD->nLevel;
            }
        }
    }

    static bool Convert(BYTE id,Wire110::Reader& r,Wire110::Writer& w)
    {
        using namespace Wire110;
        if(id==3 || id==0x16)
        {
            if(r.left<20) return false;
            Reader peek=r;
            if(id==3) peek.take(16);
            UINT objectId=peek.d();
            int hp=0,mp=0,cp=0,maxHp=0,maxMp=0;
            CCreature* actor=CCreature::GetCreatureBySID(&objectId);
            if(actor && actor->ValidCreature() && actor->pSD)
            {
                hp=(int)actor->pSD->fHP;mp=(int)actor->pSD->fMP;cp=(int)actor->pSD->fCP;
                maxHp=(int)actor->pSD->MaxHP;maxMp=(int)actor->pSD->MaxMP;
            }
            if(id==0x16)
            {
                bool summon=actor && actor->ValidCreature() && (actor->IsSummon() || actor->IsPet());
                return Npc(r,w,hp,mp,maxHp,maxMp,summon);
            }
            return Character(r,w,cp,maxHp,hp,maxMp,mp);
        }
        if(id==5 || id==0x60 || id==0x48)
        {
            if(r.left<8)return false;
            Reader peek=r;UINT casterId=peek.d(),targetId=peek.d();
            int tx=0,ty=0,tz=0,grade=-1;
            CCreature* target=CCreature::GetCreatureBySID(&targetId);
            if(target && target->ValidCreature() && target->pSD)
            {
                tx=(int)target->pSD->Pos.x;
                ty=(int)target->pSD->Pos.y;
                tz=(int)target->pSD->Pos.z;
            }
            if(id==5)
            {
                CCreature* caster=CCreature::GetCreatureBySID(&casterId);
                if(caster && caster->ValidCreature() && caster->pSD)
                    grade=caster->pSD->nSoulshotGrade-1;
            }
            return Combat(id,r,w,tx,ty,tz,grade,&MaxBaseLevel);
        }
        return Lists(id,r,w,&MaxBaseLevel,true);
    }

    static bool Variable(BYTE id)
    {
        return id==5 || id==0x48 || id==0x60 || id==6 || id==0x2d || id==0x7f ||
            id==3 || id==0x16 || id==0x1b || id==0x27 || id==0x0e ||
            id==0x45 || id==0x44 || id==0x28 || id==0x61 || id==0x4a;
    }

    // Each packet is converted in a private workspace. Native broadcast buffers
    // can be shared with Interlude sessions and must never be modified in place.
    static int Adapt(CUserSocket* s,BYTE* p,int len,int capacity,bool fixed)
    {
        BYTE id=p[0];
        Wire110::FormatFn layout=Wire110::Layout(id);
        if(layout || Variable(id))
        {
            BYTE out[16384];
            Wire110::Reader r(p+1,len-1);
            Wire110::Writer w(out,capacity<16384?capacity:16384);
            Wire110::Context ctx;
            if(layout)Describe(s,id,r,ctx);
            bool converted=layout?layout(id,r,w,ctx):Convert(id,r,w);
            if(!converted || !w.valid || !r.valid || w.size<1 || w.size>capacity)
            {
                Trace(s,"unsupported",Wire110::Outgoing(110,id),id,len);
                p[0]=0x1f; // ActionFailed, without a partial or incompatible body
                if(fixed) memset(p+1,0,len-1);
                return fixed?len:1;
            }
            if(id==0x1b || id==0x27)InterlockedExchange(&s->pED->pendingWeight,1);
            memcpy(p,out,w.size);
            if(fixed && w.size<len) memset(p+w.size,0,len-w.size);
            if(!fixed) len=w.size;
            if(layout || (id==0x16 && p[0]==0xfe))return len; // layout already wrote the final opcode including EX prefix
        }
        p[0]=Wire110::Outgoing(110,p[0]);
        return len;
    }

    int Serialize(CUserSocket* s, BYTE* frame, int& n, int capacity)
    {
        if(!enabled || !s || !frame || n<3 || n>capacity) return 0;
        BYTE id=frame[2];
        if(Classic(s))
        {
            n=2+Adapt(s,frame+2,n-2,capacity-2,false);
            unsigned short len=(unsigned short)n;
            memcpy(frame,&len,2);
        }
        Trace(s,"out",frame[2],id,n);
        if(id==0x28 && Classic(s))
        {
            int split=Wire110::TeleportPair(frame,n,capacity);
            if(split)Trace(s,"activate",0x14a,id,n-split);
            return split;
        }
        return 0;
    }

    int Shared(CUserSocket* s,BYTE* dest,int& n,bool appended)
    {
        if(!Classic(s) || !dest || n<1) return 0;
        const BYTE id=dest[0];
        // Existing iob.asm: paths 39/42 copy a whole frame into a fresh CIOBuffer.
        // Only 41 appends to the current send queue and cannot change its extent.
#ifdef EXTEND_IOBUFFER
        if(!appended && n<=16382)
        {
            CIOBuffer* dst=CONTAINING_RECORD(dest-2,CIOBuffer,buffEx);
            unsigned short framed=0;memcpy(&framed,dest-2,2);
            if(dst->size==n+2 && framed==n+2)
            {
                n=Adapt(s,dest,n,sizeof(dst->buffEx)-2,false);
                dst->size=n+2;
                framed=(unsigned short)dst->size;memcpy(dest-2,&framed,2);
                Trace(s,"copy",dest[0],id,n);
                if(id==0x28)
                {
                    int split=Wire110::TeleportPair(dest-2,dst->size,sizeof(dst->buffEx));
                    if(split)Trace(s,"activate",0x14a,id,dst->size-split);
                    n=dst->size-2;
                    return split;
                }
                return 0;
            }
        }
#endif
        Adapt(s,dest,n,n,true);
        Trace(s,"shared",dest[0],id,n);
        return 0;
    }
}
