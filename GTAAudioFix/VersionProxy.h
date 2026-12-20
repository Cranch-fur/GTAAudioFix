#pragma once
#include <Windows.h>






/* Loads the real system version.dll on first use and resolves its exports. */
class VersionProxy
{
private:
	static inline HMODULE realVersion = nullptr;


public:
	static void EnsureRealVersion();
	static FARPROC GetFunction(const char* name);
};




/*
	The exported names are the same as the system version.dll exports, see VersionProxy.def.
	They are implemented under Proxy* names because winver.h already declares the real ones as dllimport.
*/
extern "C"
{
	DWORD WINAPI ProxyGetFileVersionInfoSizeA(LPCSTR fileName, LPDWORD handle);
	DWORD WINAPI ProxyGetFileVersionInfoSizeW(LPCWSTR fileName, LPDWORD handle);
	DWORD WINAPI ProxyGetFileVersionInfoSizeExA(DWORD flags, LPCSTR fileName, LPDWORD handle);
	DWORD WINAPI ProxyGetFileVersionInfoSizeExW(DWORD flags, LPCWSTR fileName, LPDWORD handle);

	BOOL WINAPI ProxyGetFileVersionInfoA(LPCSTR fileName, DWORD handle, DWORD length, LPVOID data);
	BOOL WINAPI ProxyGetFileVersionInfoW(LPCWSTR fileName, DWORD handle, DWORD length, LPVOID data);
	BOOL WINAPI ProxyGetFileVersionInfoExA(DWORD flags, LPCSTR fileName, DWORD handle, DWORD length, LPVOID data);
	BOOL WINAPI ProxyGetFileVersionInfoExW(DWORD flags, LPCWSTR fileName, DWORD handle, DWORD length, LPVOID data);
	BOOL WINAPI ProxyGetFileVersionInfoByHandle(DWORD flags, HANDLE file, LPVOID data);

	DWORD WINAPI ProxyVerFindFileA(DWORD flags, LPSTR fileName, LPSTR windowsDirectory, LPSTR applicationDirectory, LPSTR currentDirectory, PUINT currentLength, LPSTR destinationDirectory, PUINT destinationLength);
	DWORD WINAPI ProxyVerFindFileW(DWORD flags, LPWSTR fileName, LPWSTR windowsDirectory, LPWSTR applicationDirectory, LPWSTR currentDirectory, PUINT currentLength, LPWSTR destinationDirectory, PUINT destinationLength);
	DWORD WINAPI ProxyVerInstallFileA(DWORD flags, LPSTR sourceFileName, LPSTR destinationFileName, LPSTR sourceDirectory, LPSTR destinationDirectory, LPSTR currentDirectory, LPSTR temporaryFile, PUINT temporaryLength);
	DWORD WINAPI ProxyVerInstallFileW(DWORD flags, LPWSTR sourceFileName, LPWSTR destinationFileName, LPWSTR sourceDirectory, LPWSTR destinationDirectory, LPWSTR currentDirectory, LPWSTR temporaryFile, PUINT temporaryLength);

	DWORD WINAPI ProxyVerLanguageNameA(DWORD language, LPSTR name, DWORD size);
	DWORD WINAPI ProxyVerLanguageNameW(DWORD language, LPWSTR name, DWORD size);

	BOOL WINAPI ProxyVerQueryValueA(LPCVOID block, LPCSTR subBlock, LPVOID* buffer, PUINT length);
	BOOL WINAPI ProxyVerQueryValueW(LPCVOID block, LPCWSTR subBlock, LPVOID* buffer, PUINT length);
}
