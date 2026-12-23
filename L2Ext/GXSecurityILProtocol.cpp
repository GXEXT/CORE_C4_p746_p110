#include "stdafx.h"

#include "GXSecurityILProtocol.h"
#include "GXSecurityILKey.h"
namespace GXSecurityIL {
U32 Read32(const Byte* p){return U32(p[0])|(U32(p[1])<<8)|(U32(p[2])<<16)|(U32(p[3])<<24);}
void Write32(Byte* p,U32 x){for(int i=0;i<4;++i)p[i]=Byte(x>>(i*8));}
bool Equal(const Byte* a,const Byte* b,size_t n){Byte v=0;for(size_t i=0;i<n;++i)v|=a[i]^b[i];return v==0;}
static bool Nonzero(const Byte* p,size_t n){Byte v=0;for(size_t i=0;i<n;++i)v|=p[i];return v!=0;}
static U32 BindBytes(const Binding& b,Byte* p){memcpy(p,b.sid,16);Write32(p+16,b.account);memcpy(p+20,b.serverNonce,16);memcpy(p+36,b.clientNonce,16);return 52;}
bool Digest(const char* domain,const Binding& b,const Byte* p,U32 n,Byte out[32]){
 Byte buf[640];size_t l=strlen(domain);if(l>80||n>MaxPlain)return false;
 memcpy(buf,domain,l);BindBytes(b,buf+l);if(n)memcpy(buf+l+52,p,n);return Sha256(buf,U32(l)+52+n,out);
}
static bool Expand(const Byte* material,U32 n,U32 direction,Keys& out){
 Byte buf[128];if(n>120)return false;memcpy(buf,material,n);Write32(buf+n,direction);
 memcpy(buf+n+4,"ENC1",4);if(!Hmac(kBootstrapRoot,32,buf,n+8,out.enc))return false;
 memcpy(buf+n+4,"MAC1",4);return Hmac(kBootstrapRoot,32,buf,n+8,out.mac);
}
bool Bootstrap(U32 direction,Keys& out){const char label[]="GXSEC-IL-BOOTSTRAP-V1";return Expand((const Byte*)label,sizeof(label)-1,direction,out);}
bool Derive(const Binding& b,U32 direction,Keys& out){Byte buf[80];const char label[]="GXSEC-IL-SESSION-V1";memcpy(buf,label,sizeof(label)-1);BindBytes(b,buf+sizeof(label)-1);return Expand(buf,sizeof(label)-1+52,direction,out);}
bool Seal(const Keys& k,U32 type,U32 direction,const Byte sid[16],U32 seq,const Byte* p,U32 n,Bytes& out){
 out.size=0;if(n>MaxPlain||(!p&&n)||type<1||type>5||(direction!=C2S&&direction!=S2C))return false;
 Byte iv[16];Bytes cipher;if(!Random(iv,16)||!Aes(true,k.enc,iv,p,n,cipher))return false;
 if(!cipher.size||cipher.size>MaxFrame-80||cipher.size%16)return false;
 Byte* f=out.data;memcpy(f,"GXIL",4);f[4]=Version;f[5]=0;f[6]=Byte(type);f[7]=Byte(direction);
 memcpy(f+8,sid,16);Write32(f+24,seq);Write32(f+28,cipher.size);memcpy(f+32,iv,16);memcpy(f+48,cipher.data,cipher.size);
 if(!Hmac(k.mac,32,f,48+cipher.size,f+48+cipher.size))return false;out.size=80+cipher.size;return true;
}
bool Open(const Keys& k,U32 type,U32 direction,const Byte sid[16],U32 seq,const Byte* p,U32 n,Bytes& out){
 out.size=0;if(!p||n<96||n>MaxFrame)return false;
 if(memcmp(p,"GXIL",4)||p[4]!=Version||p[5]||p[6]!=type||p[7]!=direction||!Equal(p+8,sid,16)||Read32(p+24)!=seq)return false;
 U32 size=Read32(p+28);if(!size||size%16||size>MaxFrame-80||n!=80+size)return false;
 Byte tag[32];if(!Hmac(k.mac,32,p,n-32,tag)||!Equal(tag,p+n-32,32))return false;
 if(!Aes(false,k.enc,p+32,p+48,size,out)||out.size>MaxPlain){out.size=0;return false;}return true;
}
bool CheckDevice(const Binding& b,const Device& d){
 if(d.version!=2||(d.keyType!=1&&d.keyType!=2)||d.reserved||(d.mask&~127u))return false;
 if(Read32(d.publicKey)!=0x31534345u||Read32(d.publicKey+4)!=32)return false;
 for(int i=0;i<7;++i)if(Nonzero(d.hashes[i+1],32)!=((d.mask&(1u<<i))!=0))return false;
 Byte keyId[32],digest[32];return Sha256(d.publicKey,72,keyId)&&Equal(keyId,d.hashes[0],32)&&
 Digest("GXSEC-IL-DEVICE-IDENTITY-V2",b,(const Byte*)&d,offsetof(Device,signature),digest)&&Verify(d.publicKey,digest,d.signature);
}
bool CheckReport(const Binding& b,const Device& d,const Probe& q,const Report& p,U32 lastHeartbeat){
 if(p.id!=q.id||!Equal(p.nonce,q.nonce,16)||!p.heartbeat||p.heartbeat<=lastHeartbeat||p.heartbeat<q.minHeartbeat||p.epoch<q.minEpoch)return false;
 if((p.health&~HealthAllowed)||(p.integrityFlags&~3u))return false;
 if((p.available&~7u)||(p.evidence&~EvidenceAllowed)||((p.available&AvailableSend)&&!(p.available&AvailableStructural)))return false;
 if(p.state==Unavailable){if(p.available||p.evidence)return false;}
 else if(p.state==NoneInScope){if(!(p.available&AvailableStructural)||!p.epoch||p.evidence)return false;}
 else if(p.state==Suspect){if(!(p.available&(AvailableStructural|AvailableRaw))||!p.epoch||(p.evidence&(EvidencePersistent|EvidenceStable|EvidenceSend|EvidenceRawStable)))return false;
  if((p.evidence&0x1Fu)&&!(p.available&AvailableStructural))return false;
  if((p.evidence&EvidenceRawRead)&&!(p.available&AvailableRaw))return false;}
 else if(p.state==Confirmed){if(!p.epoch||((p.evidence&StructuralRequired)!=StructuralRequired&&(p.evidence&RawRequired)!=RawRequired))return false;}
 else return false;
 if((p.evidence&EvidenceRawStable)&&!(p.evidence&EvidenceRawRead))return false;
 if((p.evidence&EvidenceSend)&&(p.evidence&0x7fu)!=0x7fu)return false;
 Byte digest[32];return Digest("GXSEC-IL-RUNTIME-PROOF-V2",b,(const Byte*)&p,offsetof(Report,signature),digest)&&Verify(d.publicKey,digest,p.signature);
}
bool PrimaryKey(const Device& d,Byte out[32]){Byte buf[58];const char label[]="GXDEVICE-V2-CRYPTO-KEY";memcpy(buf,label,sizeof(label)-1);Write32(buf+sizeof(label)-1,d.keyType);memcpy(buf+sizeof(label)-1+4,d.hashes[0],32);return Sha256(buf,sizeof(label)-1+36,out);}
static bool RecoveryPair(const Device& d,int i,int j,const char* label,Byte out[32]){if(!(d.mask&(1u<<(i-1)))||!(d.mask&(1u<<(j-1))))return false;Byte buf[128];size_t n=strlen(label);memcpy(buf,label,n);memcpy(buf+n,d.hashes[i],32);memcpy(buf+n+32,d.hashes[j],32);return Sha256(buf,U32(n)+64,out);}
bool RecoveryKeys(const Device& d,Byte a[32],Byte b[32],U32& confidence){
 memset(a,0,32);memset(b,0,32);confidence=0;
 if(RecoveryPair(d,1,2,"GXDEVICE-V2-A-UUID-BOARD",a))confidence=80;
 else if(RecoveryPair(d,1,3,"GXDEVICE-V2-A-UUID-SYS",a))confidence=75;
 else if(RecoveryPair(d,2,3,"GXDEVICE-V2-A-BOARD-SYS",a))confidence=70;
 else if(RecoveryPair(d,1,6,"GXDEVICE-V2-A-UUID-CPU",a))confidence=65;
 else if(RecoveryPair(d,2,6,"GXDEVICE-V2-A-BOARD-CPU",a))confidence=60;
 else if(RecoveryPair(d,3,6,"GXDEVICE-V2-A-SYS-CPU",a))confidence=60;
 else if(RecoveryPair(d,1,5,"GXDEVICE-V2-A-UUID-DISK",a))confidence=55;
 else return false;
 if(!RecoveryPair(d,3,6,"GXDEVICE-V2-B-SYS-CPU",b)&&!RecoveryPair(d,4,6,"GXDEVICE-V2-B-CHASSIS-CPU",b)&&!RecoveryPair(d,5,6,"GXDEVICE-V2-B-DISK-CPU",b)&&!RecoveryPair(d,2,5,"GXDEVICE-V2-B-BOARD-DISK",b)&&!RecoveryPair(d,1,5,"GXDEVICE-V2-B-UUID-DISK",b))memcpy(b,a,32);
 return true;
}
bool NextSequence(U32 current,U32 received){return current!=0xffffffffu&&received==current+1;}
}
