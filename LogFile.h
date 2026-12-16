#pragma once

#include <stdio.h>
#include <stdarg.h>

extern FILE* dbgFile;

inline void LOG(const char* message, ...)
{
	char text[1024];
	va_list ap;
	va_start(ap, message);
	vsnprintf(text, sizeof(text), message, ap);
	va_end(ap);
	if (dbgFile) {
		fputs(text, dbgFile);
		fflush(dbgFile);
	}
}

inline void FileLOG(FILE* f, const char* message, ...)
{
	char text[1024];
	va_list ap;
	va_start(ap, message);
	vsnprintf(text, sizeof(text), message, ap);
	va_end(ap);
	if (f) {
		fputs(text, f);
		fflush(f);
	}
}

inline int ConsoleAndFilePrintf(const char* message, ...)
{
	char text[2048];
	va_list ap;
	va_start(ap, message);
	int res = vsnprintf(text, sizeof(text), message, ap);
	va_end(ap);
	fputs(text, stdout);
	if (dbgFile) {
		fputs(text, dbgFile);
		fflush(dbgFile);
	}
	return res;
}

#define printf ConsoleAndFilePrintf
