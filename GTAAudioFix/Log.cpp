#include "Log.h"






/* Builds "%TEMP%\<fileName>"; if the temp path can't be read, logging stays disabled. */
void Log::Initialize(const wchar_t* fileName)
{
	isInitialized = false;
	logFilePath[0] = L'\0';

	wchar_t tempPath[MAX_PATH] = {};
	DWORD length = GetTempPathW(MAX_PATH, tempPath);
	if (length == 0 || length >= MAX_PATH)
		return;

	std::wstring path(tempPath);
	if (path.empty() == false && path.back() != L'\\' && path.back() != L'/')
		path += L'\\';
	path += fileName;

	if (path.size() >= MAX_PATH)
		return;

	for (size_t i = 0; i <= path.size(); i++)
		logFilePath[i] = path[i];

	isInitialized = true;
}

/* One line per call, prefixed with the local time. */
void Log::Write(const char* format, ...)
{
	if (isInitialized == false)
		return;

	char buffer[1024];
	SYSTEMTIME time = {};
	GetLocalTime(&time);

	int length = wsprintfA(buffer, "[%02d:%02d:%02d] ", time.wHour, time.wMinute, time.wSecond);
	if (length < 0)
		length = 0;

	va_list arguments;
	va_start(arguments, format);
	length += wvsprintfA(buffer + length, format, arguments);
	va_end(arguments);

	if (length > (int)sizeof(buffer) - 3)
		length = (int)sizeof(buffer) - 3;

	buffer[length++] = '\r';
	buffer[length++] = '\n';

	WriteLine(buffer, length);
}

/* Appends to the log file, creating it if it doesn't exist yet. */
void Log::WriteLine(const char* buffer, int length)
{
	HANDLE file = CreateFileW(logFilePath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;

	DWORD bytesWritten = 0;
	WriteFile(file, buffer, (DWORD)length, &bytesWritten, nullptr);
	CloseHandle(file);
}
