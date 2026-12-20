#pragma once
#include <cstdarg>
#include <string>

#include <Windows.h>






/*
	Appends diagnostic messages to a file in the user's temporary folder.
	The path is resolved once on Initialize, all writes after that are plain appends.
*/
class Log
{
private:
	static inline wchar_t logFilePath[MAX_PATH] = {};
	static inline bool isInitialized = false;

	static void WriteLine(const char* buffer, int length);


public:
	static void Initialize(const wchar_t* fileName);
	static void Write(const char* format, ...);
};
