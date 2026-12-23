#pragma once
#include "ClassicServices.h"
#include "ClassicSettings.h"
namespace ClassicUI
{
    inline void Name(Wire110::Writer& w,const WCHAR* text,int limit)
    {
        int n=0;if(text)while(n<limit && text[n])++n;
        if(n)w.bytes(text,2*n);w.h(0);
    }
    inline bool FriendRecord(User* user,const unsigned char* p,Wire110::Writer& w)
    {
        WCHAR name[25]={0};Disassemble(p,"S",sizeof(name),name);
        User* other=g_UserDB.GetUserByName(name);
        if(!other || !other->ValidUser() || !other->pSD || !user->IsFriend(other))return false;
        w.h(0xec);w.d(other->nDBID);Name(w,other->pSD->wszName,24);
        w.d(1);w.d(other->pSD->nObjectID);w.h(other->pSD->nLevel);w.h(other->pSD->nClass);
        CPledge* clan=other->GetPledge();
        if(clan && clan->pSD && clan->pSD->nDBID==other->pSD->nPledgeID)
        {
            w.d(clan->pSD->nDBID);w.d(clan->pSD->nCrestID);Name(w,clan->pSD->wszClanName,24);
            int ally=clan->GetAllianceID();
            if(ally){w.d(ally);w.d(clan->GetAllianceCrestID());Name(w,clan->GetAllianceName(),24);}
            else w.zeros(10);
        }
        else w.zeros(20);
        SYSTEMTIME now;GetLocalTime(&now);
        w.c(1);w.c(now.wMonth);w.c(now.wDay);w.d((int)time(0));w.h(0);
        return w.valid;
    }
    // Like CCreature::DispelByAbnormal, with the id, level and effect checked
    // under the same lock. A cancel operation cannot target a different actor.
    inline bool RemoveOwnBuff(User* u,const unsigned char* p)
    {
        Wire110::Reader r(p,12);UINT owner=r.d();int id=r.d(),level=r.d();
        if(owner!=u->pSD->nObjectID || id<=0 || level<=0 || level>65535)return false;
        bool removed=false;
        u->abnormalStatusLock.Lock(__FILEW__,__LINE__);
        for(AbnormalDataVector::iterator it=u->vAbnormalStatus.begin();it!=u->vAbnormalStatus.end();++it)
        {
            CSkillInfo* si=it->pSI;
            if(!si || si->nSkillID!=id || si->nLevel!=level || si->nDebuff || si->nResistCancel)continue;
            int type=si->nAbnormalType;if(type<1)break;
            if(type>63 && type<78 && u->songSlotsUsed>0)--u->songSlotsUsed;
            else if(type>77 && type<91 && u->danceSlotsUsed>0)--u->danceSlotsUsed;
            u->vAbnormalStatus.erase(it);
            u->pSD->DeleteAbnormalStatus(type);removed=true;break;
        }
        u->abnormalStatusLock.Unlock();
        if(removed)
        {
            u->lpSharedDataLock->Lock(__FILEW__,__LINE__);
            u->ValidateAllOnSIM();
            u->lpSharedDataLock->Unlock();
            u->broadcastInfoPacket=true;
            u->CheckAbnormalVisualEffect();u->RequestUpdateSpelledInfo();
            u->SendAbnormalStatusInfo();u->SetUserInfoChanged();u->SetCharInfoChanged();
        }
        return removed;
    }
    inline bool Dispatch(CUserSocket* s,User* u,int sub,const unsigned char* p)
    {
        using namespace Wire110;
        const ServiceRule* rule=Service(sub);if(!rule)return false;
        int action=rule->action;
        if(action==Off || action==ItemLink)
        {
            MultiProtocol::Trace(s,"unavailable-ex",sub,0xd0,0);
            u->ActionFailed();return false;
        }
        if(action==RemoveBuff)
        {
            if(!RemoveOwnBuff(u,p))u->ActionFailed();
            return false;
        }
        if(action==SaveKeys)
        {
            int length=0;memcpy(&length,p,4);
            if(!ClassicSettings::Save(s->accountId,u->nDBID,p+4,length))u->ActionFailed();
            return false;
        }
        unsigned char result[16384];Writer w(result,sizeof(result));
        w.c(0xfe);w.h(ServiceReply);
        if(action==LoadKeys)
        {
            int len=ClassicSettings::Load(s->accountId,u->nDBID,result+9,7999);
            if(!len)return false;
            w.h(0x71);w.d(len);w.size+=len;
        }
        else if(action==FriendDetail)
        {
            if(!FriendRecord(u,p,w)){u->ActionFailed();return false;}
        }
        else if(action==RaidSpawn)
        {
            int count=0;memcpy(&count,p,4);
            if(count<0 || count>4093)return false;
            // Source-110 replies with the ids supplied by the request.
            w.h(0x1b9);w.bytes(p,4+count*4);
        }
        else if(!EmptyView(w,action,(int)time(0),u->nObjectID))return false;
        if(w.valid)s->Send("b",w.size,result);
        return false;
    }
}