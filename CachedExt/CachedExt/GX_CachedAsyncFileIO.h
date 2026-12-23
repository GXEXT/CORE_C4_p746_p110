#pragma once

#include <windows.h>

void GXAsyncFileIO_ConfigureFromIni(const WCHAR* iniFile);
BOOL GXAsyncFileIO_InstallCachedWriteHook();
void GXAsyncFileIO_SetRuntimeReady();
BOOL GXAsyncFileIO_ShouldIntercept();
BOOL GXAsyncFileIO_Enqueue(HANDLE hFile, const void* buffer, DWORD bytes, const char* source);
