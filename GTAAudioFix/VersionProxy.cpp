#include "VersionProxy.h"






/*
	Loads %SystemRoot%\System32\version.dll once, so the proxy exports can forward to the real one.
	It's loaded on the first export call instead of DllMain to keep loader lock work minimal.
*/
void VersionProxy::EnsureRealVersion()
{
	if (realVersion != nullptr)
		return;

	wchar_t path[MAX_PATH] = {};
	UINT length = GetSystemDirectoryW(path, MAX_PATH);
	if (length == 0 || length >= MAX_PATH - 16)
		return;

	lstrcatW(path, L"\\version.dll");
	HMODULE loaded = LoadLibraryW(path);
	if (loaded != nullptr)
		InterlockedCompareExchangePointer((PVOID volatile*)&realVersion, loaded, nullptr);
}

FARPROC VersionProxy::GetFunction(const char* name)
{
	return realVersion != nullptr ? GetProcAddress(realVersion, name) : nullptr;
}

extern "C" DWORD WINAPI ProxyGetFileVersionInfoSizeA(LPCSTR fileName, LPDWORD handle)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(LPCSTR, LPDWORD);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoSizeA");
	return function != nullptr ? function(fileName, handle) : 0;
}

extern "C" DWORD WINAPI ProxyGetFileVersionInfoSizeW(LPCWSTR fileName, LPDWORD handle)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(LPCWSTR, LPDWORD);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoSizeW");
	return function != nullptr ? function(fileName, handle) : 0;
}

extern "C" DWORD WINAPI ProxyGetFileVersionInfoSizeExA(DWORD flags, LPCSTR fileName, LPDWORD handle)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPCSTR, LPDWORD);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoSizeExA");
	return function != nullptr ? function(flags, fileName, handle) : 0;
}

extern "C" DWORD WINAPI ProxyGetFileVersionInfoSizeExW(DWORD flags, LPCWSTR fileName, LPDWORD handle)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPCWSTR, LPDWORD);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoSizeExW");
	return function != nullptr ? function(flags, fileName, handle) : 0;
}

extern "C" BOOL WINAPI ProxyGetFileVersionInfoA(LPCSTR fileName, DWORD handle, DWORD length, LPVOID data)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(LPCSTR, DWORD, DWORD, LPVOID);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoA");
	return function != nullptr ? function(fileName, handle, length, data) : FALSE;
}

extern "C" BOOL WINAPI ProxyGetFileVersionInfoW(LPCWSTR fileName, DWORD handle, DWORD length, LPVOID data)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(LPCWSTR, DWORD, DWORD, LPVOID);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoW");
	return function != nullptr ? function(fileName, handle, length, data) : FALSE;
}

extern "C" BOOL WINAPI ProxyGetFileVersionInfoExA(DWORD flags, LPCSTR fileName, DWORD handle, DWORD length, LPVOID data)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(DWORD, LPCSTR, DWORD, DWORD, LPVOID);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoExA");
	return function != nullptr ? function(flags, fileName, handle, length, data) : FALSE;
}

extern "C" BOOL WINAPI ProxyGetFileVersionInfoExW(DWORD flags, LPCWSTR fileName, DWORD handle, DWORD length, LPVOID data)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(DWORD, LPCWSTR, DWORD, DWORD, LPVOID);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoExW");
	return function != nullptr ? function(flags, fileName, handle, length, data) : FALSE;
}

extern "C" BOOL WINAPI ProxyGetFileVersionInfoByHandle(DWORD flags, HANDLE file, LPVOID data)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(DWORD, HANDLE, LPVOID);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("GetFileVersionInfoByHandle");
	return function != nullptr ? function(flags, file, data) : FALSE;
}

extern "C" DWORD WINAPI ProxyVerFindFileA(DWORD flags, LPSTR fileName, LPSTR windowsDirectory, LPSTR applicationDirectory, LPSTR currentDirectory, PUINT currentLength, LPSTR destinationDirectory, PUINT destinationLength)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPSTR, LPSTR, LPSTR, LPSTR, PUINT, LPSTR, PUINT);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerFindFileA");
	return function != nullptr ? function(flags, fileName, windowsDirectory, applicationDirectory, currentDirectory, currentLength, destinationDirectory, destinationLength) : 0;
}

extern "C" DWORD WINAPI ProxyVerFindFileW(DWORD flags, LPWSTR fileName, LPWSTR windowsDirectory, LPWSTR applicationDirectory, LPWSTR currentDirectory, PUINT currentLength, LPWSTR destinationDirectory, PUINT destinationLength)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPWSTR, LPWSTR, LPWSTR, LPWSTR, PUINT, LPWSTR, PUINT);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerFindFileW");
	return function != nullptr ? function(flags, fileName, windowsDirectory, applicationDirectory, currentDirectory, currentLength, destinationDirectory, destinationLength) : 0;
}

extern "C" DWORD WINAPI ProxyVerInstallFileA(DWORD flags, LPSTR sourceFileName, LPSTR destinationFileName, LPSTR sourceDirectory, LPSTR destinationDirectory, LPSTR currentDirectory, LPSTR temporaryFile, PUINT temporaryLength)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPSTR, LPSTR, LPSTR, LPSTR, LPSTR, LPSTR, PUINT);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerInstallFileA");
	return function != nullptr ? function(flags, sourceFileName, destinationFileName, sourceDirectory, destinationDirectory, currentDirectory, temporaryFile, temporaryLength) : 0;
}

extern "C" DWORD WINAPI ProxyVerInstallFileW(DWORD flags, LPWSTR sourceFileName, LPWSTR destinationFileName, LPWSTR sourceDirectory, LPWSTR destinationDirectory, LPWSTR currentDirectory, LPWSTR temporaryFile, PUINT temporaryLength)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPWSTR, LPWSTR, LPWSTR, LPWSTR, LPWSTR, LPWSTR, PUINT);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerInstallFileW");
	return function != nullptr ? function(flags, sourceFileName, destinationFileName, sourceDirectory, destinationDirectory, currentDirectory, temporaryFile, temporaryLength) : 0;
}

extern "C" DWORD WINAPI ProxyVerLanguageNameA(DWORD language, LPSTR name, DWORD size)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPSTR, DWORD);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerLanguageNameA");
	return function != nullptr ? function(language, name, size) : 0;
}

extern "C" DWORD WINAPI ProxyVerLanguageNameW(DWORD language, LPWSTR name, DWORD size)
{
	VersionProxy::EnsureRealVersion();

	typedef DWORD (WINAPI *FunctionType)(DWORD, LPWSTR, DWORD);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerLanguageNameW");
	return function != nullptr ? function(language, name, size) : 0;
}

extern "C" BOOL WINAPI ProxyVerQueryValueA(LPCVOID block, LPCSTR subBlock, LPVOID* buffer, PUINT length)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(LPCVOID, LPCSTR, LPVOID*, PUINT);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerQueryValueA");
	return function != nullptr ? function(block, subBlock, buffer, length) : FALSE;
}

extern "C" BOOL WINAPI ProxyVerQueryValueW(LPCVOID block, LPCWSTR subBlock, LPVOID* buffer, PUINT length)
{
	VersionProxy::EnsureRealVersion();

	typedef BOOL (WINAPI *FunctionType)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
	FunctionType function = (FunctionType)VersionProxy::GetFunction("VerQueryValueW");
	return function != nullptr ? function(block, subBlock, buffer, length) : FALSE;
}
