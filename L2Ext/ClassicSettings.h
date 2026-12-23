#pragma once
// Isolated per account and character, never shared with 746. The local C4
// CacheD has no keymap table. Use fixed numeric names under the game server.
namespace ClassicSettings
{
    inline bool KeyFilename(wchar_t* path,size_t capacity,UINT account,UINT character,bool create)
    {
        if(!account || !character)return false;
        wchar_t dir[MAX_PATH]={0};
        DWORD len=GetModuleFileNameW(NULL,dir,MAX_PATH);
        if(!len || len>=MAX_PATH)return false;
        wchar_t* p=wcsrchr(dir,L'\\');if(!p)return false;*p=0;
        if(wcscat_s(dir,MAX_PATH,L"\\Classic110Keys")!=0)return false;
        if(create && !CreateDirectoryW(dir,0) && GetLastError()!=ERROR_ALREADY_EXISTS)return false;
        DWORD attr=GetFileAttributesW(dir);
        if(attr==INVALID_FILE_ATTRIBUTES || !(attr&FILE_ATTRIBUTE_DIRECTORY) || (attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
        return swprintf_s(path,capacity,L"%s\\%u_%u.bin",dir,account,character)>0;
    }
    inline bool Save(UINT account,UINT character,const unsigned char* data,int len)
    {
        wchar_t path[MAX_PATH],tmp[MAX_PATH];
        if(!data || len<1 || len>=8000 || !KeyFilename(path,MAX_PATH,account,character,true))return false;
        if(swprintf_s(tmp,MAX_PATH,L"%s.%u.tmp",path,GetCurrentThreadId())<=0)return false;
        HANDLE handle=CreateFileW(tmp,GENERIC_WRITE,0,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
        if(handle==INVALID_HANDLE_VALUE)return false;
        DWORD written=0;
        bool ok=WriteFile(handle,data,len,&written,0)!=FALSE && written==(DWORD)len;
        CloseHandle(handle);
        if(ok && MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING))return true;
        DeleteFileW(tmp);return false;
    }
    inline int Load(UINT account,UINT character,unsigned char* dest,int capacity)
    {
        wchar_t path[MAX_PATH];
        if(!dest || !KeyFilename(path,MAX_PATH,account,character,false))return 0;
        DWORD attr=GetFileAttributesW(path);
        if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_REPARSE_POINT))return 0;
        HANDLE handle=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
        if(handle==INVALID_HANDLE_VALUE)return 0;
        DWORD count=0;LARGE_INTEGER len;
        bool ok=GetFileSizeEx(handle,&len)!=FALSE && len.QuadPart>0 && len.QuadPart<8000 &&
            len.QuadPart<=capacity && ReadFile(handle,dest,len.LowPart,&count,0)!=FALSE && count==len.LowPart;
        CloseHandle(handle);return ok?(int)count:0;
    }
}