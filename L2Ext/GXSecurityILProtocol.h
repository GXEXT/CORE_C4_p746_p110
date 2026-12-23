#pragma once
#include <stddef.h>
#include <string.h>
namespace GXSecurityIL {
typedef unsigned char Byte;
#ifdef _WIN32
typedef unsigned long U32;
#else
typedef unsigned int U32;
#endif
typedef char U32MustBeFourBytes[sizeof(U32)==4 ? 1 : -1];
enum { CustomId=224, Version=4, MaxPlain=448, MaxFrame=544, HeaderSize=48,
       ServerHello=1, ClientHello=2, Identity=3, Challenge=4, Proof=5,
       C2S=1, S2C=2, Unavailable=1, NoneInScope=2, Suspect=3, Confirmed=4,
       AvailableStructural=1, AvailableSend=2, AvailableRaw=4,
       EvidenceGlobal=1, EvidenceUnh=2, EvidenceLarge=4, EvidenceDensity=8,
       EvidenceLayout=16, EvidencePersistent=32, EvidenceStable=64, EvidenceSend=0x20000,
       EvidenceRawRead=0x8000, EvidenceRawStable=0x10000, RawRequired=0x18000,
       StructuralRequired=0x6F, EvidenceAllowed=0x3807F };
enum { HealthChannel=1, HealthDetector=2, HealthStructural=4, HealthBridge=8,
       HealthIntegrity=16, HealthVMProtect=32, HealthEngine=64, HealthAllowed=127,
       IntegrityChanged=1, IntegrityUnavailable=2 };
struct Bytes { Byte data[MaxFrame]; U32 size; Bytes():size(0){memset(data,0,sizeof(data));} };
struct Keys { Byte enc[32], mac[32]; Keys(){memset(this,0,sizeof(*this));} };
struct Binding { Byte sid[16]; U32 account; Byte serverNonce[16],clientNonce[16]; Binding(){memset(this,0,sizeof(*this));} };
#pragma pack(push,1)
struct Device { U32 version,keyType,mask,reserved; Byte hashes[8][32]; Byte publicKey[72],signature[64]; };
struct Probe { U32 id; Byte nonce[16]; U32 minHeartbeat,minEpoch; };
struct Report { U32 id; Byte nonce[16]; U32 heartbeat,epoch,available,state,evidence; U32 health,channelEpoch,workerEpoch,structuralEpoch,bridgeEpoch,integrityEpoch,integrityFlags; Byte signature[64]; };
#pragma pack(pop)
typedef char DeviceSize[sizeof(Device)==408?1:-1];
typedef char ReportSize[sizeof(Report)==132?1:-1];
U32 Read32(const Byte* p); void Write32(Byte* p,U32 x);
bool Equal(const Byte* a,const Byte* b,size_t n);
bool Random(Byte* p,U32 n);
bool Sha256(const Byte* p,U32 n,Byte out[32]);
bool Hmac(const Byte* key,U32 keySize,const Byte* p,U32 n,Byte out[32]);
bool Aes(bool encrypt,const Byte key[32],const Byte iv[16],const Byte* in,U32 n,Bytes& out);
bool Verify(const Byte pub[72],const Byte digest[32],const Byte sig[64]);
bool Bootstrap(U32 direction,Keys& out);
bool Derive(const Binding& b,U32 direction,Keys& out);
bool Seal(const Keys& k,U32 type,U32 direction,const Byte sid[16],U32 seq,const Byte* p,U32 n,Bytes& out);
bool Open(const Keys& k,U32 type,U32 direction,const Byte sid[16],U32 seq,const Byte* p,U32 n,Bytes& out);
bool Digest(const char* domain,const Binding& b,const Byte* p,U32 n,Byte out[32]);
bool CheckDevice(const Binding& b,const Device& d);
bool CheckReport(const Binding& b,const Device& d,const Probe& q,const Report& p,U32 lastHeartbeat);
bool PrimaryKey(const Device& d,Byte out[32]);
bool RecoveryKeys(const Device& d,Byte a[32],Byte b[32],U32& confidence);
// Commit only after full semantic and signature validation; no wrap/replay accepted.
bool NextSequence(U32 current,U32 received);
}
