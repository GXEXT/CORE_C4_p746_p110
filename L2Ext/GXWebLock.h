#pragma once
#include <windows.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

// L2Server and the authenticated panel share one short ASCII INI.
// Only the core's callback can translate a symbolic command into a game action.
namespace GXWebLock {
enum Outcome { Done, Dispatched, Failed, Unsupported };
struct Request {
    char id[33], core[3], command[96], status[16];
    int character, slot, value;
};
typedef Outcome (*Handler)(const Request&);

inline bool Number(const char* input, int minimum, int maximum, int& out) {
    const char* p=input;
    if (*p=='-') ++p;
    if (!*p) return false;
    for (; *p; ++p) if (*p<'0' || *p>'9') return false;
    if (strlen(input)>11) return false;
    const __int64 v=_atoi64(input);
    if (v<minimum || v>maximum) return false;
    out=(int)v;
    return true;
}

inline bool ReadRecord(const wchar_t* path, Request& rec) {
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return false;
    char bytes[1025]; DWORD n=0;
    BOOL ok=ReadFile(f,bytes,sizeof(bytes)-1,&n,NULL); CloseHandle(f);
    if (!ok || !n || n>=sizeof(bytes)-1 || memchr(bytes,0,n)) return false;
    bytes[n]=0;
    unsigned fields=0; char* ctx=NULL;
    char* line=strtok_s(bytes,"\r\n",&ctx);
    if (!line || strcmp(line,"[WebLock]")) return false;
    while ((line=strtok_s(NULL,"\r\n",&ctx))!=NULL) {
        char* v=strchr(line,'='); if (!v) return false;
        *v++=0;
        unsigned bit=0;
        if (!strcmp(line,"Request") && strlen(v)==32 && strspn(v,"0123456789abcdef")==32) {
            strcpy_s(rec.id,v); bit=1;
        } else if (!strcmp(line,"Core") && (!strcmp(v,"H5") || !strcmp(v,"C4"))) {
            strcpy_s(rec.core,v); bit=2;
        } else if (!strcmp(line,"Command") && *v && strlen(v)<sizeof(rec.command) &&
                strspn(v,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_")==strlen(v)) {
            strcpy_s(rec.command,v); bit=4;
        } else if (!strcmp(line,"Status") && *v && strlen(v)<sizeof(rec.status)) {
            strcpy_s(rec.status,v); bit=8;
        } else if (!strcmp(line,"Updated") && *v && strlen(v)<=12 && strspn(v,"0123456789")==strlen(v)) {
            bit=16;
        } else if (!strcmp(line,"Character") && Number(v,1,INT_MAX,rec.character)) bit=32;
        else if (!strcmp(line,"Slot") && Number(v,0,1,rec.slot)) bit=64;
        else if (!strcmp(line,"Value") && Number(v,-1,0xffffff,rec.value)) bit=128;
        else return false;
        if (fields & bit) return false;
        fields|=bit;
    }
    const unsigned args=fields & 224;
    return (fields & 15)==15 && (strcmp(rec.command,"SetCharacterColor") ? args==0 : args==224);
}

inline bool ChangeState(const wchar_t* path, const Request& rec, const char* state) {
    wchar_t tmp[MAX_PATH];
    if (_snwprintf_s(tmp,MAX_PATH,_TRUNCATE,L"%s.native.tmp",path)<0) return false;
    char args[96]={0};
    if (!strcmp(rec.command,"SetCharacterColor"))
        sprintf_s(args,"Character=%d\r\nSlot=%d\r\nValue=%d\r\n",rec.character,rec.slot,rec.value);
    char body[512];
    int size=sprintf_s(body,"[WebLock]\r\nRequest=%s\r\nCore=%s\r\nCommand=%s\r\nStatus=%s\r\nUpdated=%I64d\r\n%s",
                       rec.id,rec.core,rec.command,state,(__int64)time(NULL),args);
    if (size<=0) return false;
    HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    bool ok=WriteFile(f,body,(DWORD)size,&written,NULL) && written==(DWORD)size && FlushFileBuffers(f);
    CloseHandle(f);
    if (ok) ok=MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if (!ok) DeleteFileW(tmp);
    return ok;
}

inline void Poll(const wchar_t* path, const char* core, Handler handle) {
    // The cheap initial read skips file creation/locking while there is no work.
    Request rec={0};
    if (!ReadRecord(path,rec) || strcmp(rec.core,core) ||
        (strcmp(rec.status,"pending") && strcmp(rec.status,"processing"))) return;
    wchar_t lockpath[MAX_PATH];
    if (_snwprintf_s(lockpath,MAX_PATH,_TRUNCATE,L"%s.native.lock",path)<0) return;
    HANDLE lock=CreateFileW(lockpath,GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (lock==INVALID_HANDLE_VALUE) return;
    struct Unlock { HANDLE h; ~Unlock(){CloseHandle(h);} } unlock={lock};
    if (!ReadRecord(path,rec) || strcmp(rec.core,core)) return;
    if (!strcmp(rec.status,"processing")) {
        // No active executor owns the lock. A prior execution may already have
        // affected the world; leave its outcome unknown instead of replaying it.
        ChangeState(path,rec,"uncertain");
        return;
    }
    if (strcmp(rec.status,"pending") || !ChangeState(path,rec,"processing")) return;
    Outcome result=Failed;
    try { result=handle(rec); } catch (...) { result=Failed; }
    const char* state=result==Done ? "done" : result==Dispatched ? "dispatched" :
                      result==Unsupported ? "unsupported" : "error";
    ChangeState(path,rec,state);
}
}
