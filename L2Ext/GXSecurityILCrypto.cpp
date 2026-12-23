#include "stdafx.h"
#include "GXSecurityILProtocol.h"
#include <vector>
// Dynamic CNG ABI: no bcrypt.h, modern SDK types or new import library on VC8.
namespace GXSecurityIL { namespace {
typedef LONG (WINAPI *OpenAlg)(PVOID*,LPCWSTR,LPCWSTR,ULONG);
typedef LONG (WINAPI *CloseAlg)(PVOID,ULONG);
typedef LONG (WINAPI *GetProp)(PVOID,LPCWSTR,PUCHAR,ULONG,ULONG*,ULONG);
typedef LONG (WINAPI *SetProp)(PVOID,LPCWSTR,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *CreateHash)(PVOID,PVOID*,PUCHAR,ULONG,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *HashData)(PVOID,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *FinishHash)(PVOID,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *Destroy)(PVOID);
typedef LONG (WINAPI *GenRandom)(PVOID,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *GenKey)(PVOID,PVOID*,PUCHAR,ULONG,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *Crypt)(PVOID,PUCHAR,ULONG,PVOID,PUCHAR,ULONG,PUCHAR,ULONG,ULONG*,ULONG);
typedef LONG (WINAPI *Import)(PVOID,PVOID,LPCWSTR,PVOID*,PUCHAR,ULONG,ULONG);
typedef LONG (WINAPI *VerifySig)(PVOID,PVOID,PUCHAR,ULONG,PUCHAR,ULONG,ULONG);
struct Api {
 HMODULE module; OpenAlg open; CloseAlg close; GetProp get; SetProp set; CreateHash create;
 HashData hash; FinishHash finish; Destroy destroyHash,destroyKey; GenRandom random; GenKey key;
 Crypt encrypt,decrypt; Import import; VerifySig verify;
 Api():module(0),open(0){
  WCHAR path[MAX_PATH];UINT n=GetSystemDirectoryW(path,MAX_PATH);
  if(!n||n>MAX_PATH-12)return;wcscat(path,L"\\bcrypt.dll");module=LoadLibraryW(path);if(!module)return;
#define LOAD(field,type,name) field=reinterpret_cast<type>(GetProcAddress(module,name))
  LOAD(open,OpenAlg,"BCryptOpenAlgorithmProvider");LOAD(close,CloseAlg,"BCryptCloseAlgorithmProvider");
  LOAD(get,GetProp,"BCryptGetProperty");LOAD(set,SetProp,"BCryptSetProperty");LOAD(create,CreateHash,"BCryptCreateHash");
  LOAD(hash,HashData,"BCryptHashData");LOAD(finish,FinishHash,"BCryptFinishHash");LOAD(destroyHash,Destroy,"BCryptDestroyHash");
  LOAD(destroyKey,Destroy,"BCryptDestroyKey");LOAD(random,GenRandom,"BCryptGenRandom");LOAD(key,GenKey,"BCryptGenerateSymmetricKey");
  LOAD(encrypt,Crypt,"BCryptEncrypt");LOAD(decrypt,Crypt,"BCryptDecrypt");LOAD(import,Import,"BCryptImportKeyPair");LOAD(verify,VerifySig,"BCryptVerifySignature");
#undef LOAD
 }
 ~Api(){if(module)FreeLibrary(module);}
 bool ready()const{return module&&open&&close&&get&&set&&create&&hash&&finish&&destroyHash&&destroyKey&&random&&key&&encrypt&&decrypt&&import&&verify;}
};
bool Hash(const Byte* secret,U32 secretSize,const Byte* data,U32 size,Byte out[32]){
 Api a;if(!a.ready())return false;PVOID alg=0,h=0;ULONG objSize=0,got=0;bool ok=false;
 if(a.open(&alg,L"SHA256",0,secret?8:0)<0)return false;
 if(a.get(alg,L"ObjectLength",(PUCHAR)&objSize,sizeof(objSize),&got,0)>=0&&objSize&&objSize<=65536){
  std::vector<Byte> obj(objSize);
  if(a.create(alg,&h,&obj[0],objSize,const_cast<Byte*>(secret),secretSize,0)>=0){
   ok=a.hash(h,const_cast<Byte*>(data),size,0)>=0&&a.finish(h,out,32,0)>=0;a.destroyHash(h);
  }SecureZeroMemory(&obj[0],obj.size());
 }a.close(alg,0);if(!ok)memset(out,0,32);return ok;
}
}
bool Random(Byte* p,U32 n){Api a;return a.ready()&&a.random(0,p,n,2)>=0;}
bool Sha256(const Byte* p,U32 n,Byte out[32]){return Hash(0,0,p,n,out);}
bool Hmac(const Byte* key,U32 keySize,const Byte* p,U32 n,Byte out[32]){return Hash(key,keySize,p,n,out);}
bool Aes(bool encrypt,const Byte key[32],const Byte iv[16],const Byte* in,U32 n,Bytes& out){
 out.size=0;if(n>MaxFrame)return false;Api a;if(!a.ready())return false;PVOID alg=0,k=0;ULONG objSize=0,got=0;bool ok=false;
 if(a.open(&alg,L"AES",0,0)<0)return false;
 WCHAR mode[]=L"ChainingModeCBC";
 if(a.set(alg,L"ChainingMode",(PUCHAR)mode,sizeof(mode),0)>=0&&a.get(alg,L"ObjectLength",(PUCHAR)&objSize,sizeof(objSize),&got,0)>=0&&objSize&&objSize<=65536){
  std::vector<Byte> obj(objSize);Byte ivCopy[16];memcpy(ivCopy,iv,16);
  if(a.key(alg,&k,&obj[0],objSize,const_cast<Byte*>(key),32,0)>=0){
   Crypt f=encrypt?a.encrypt:a.decrypt;
   ok=f(k,const_cast<Byte*>(in),n,0,ivCopy,16,out.data,sizeof(out.data),&got,1)>=0&&got<=sizeof(out.data);
   if(ok)out.size=got;a.destroyKey(k);
  }SecureZeroMemory(&obj[0],obj.size());
 }a.close(alg,0);if(!ok)SecureZeroMemory(out.data,sizeof(out.data));return ok;
}
bool Verify(const Byte pub[72],const Byte digest[32],const Byte sig[64]){
 Api a;if(!a.ready())return false;PVOID alg=0,k=0;bool ok=false;
 if(a.open(&alg,L"ECDSA_P256",0,0)<0)return false;
 if(a.import(alg,0,L"ECCPUBLICBLOB",&k,const_cast<Byte*>(pub),72,0)>=0){ok=a.verify(k,0,const_cast<Byte*>(digest),32,const_cast<Byte*>(sig),64,0)>=0;a.destroyKey(k);}
 a.close(alg,0);return ok;
}
}
