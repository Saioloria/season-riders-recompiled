#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <wchar.h>
#define _WIN32 1
#define _WIN64 1
#if defined(__x86_64__)
#define _AMD64_ 1
#else
#define _ARM64_ 1
#endif
#define _INC_CORECRT
#define _INC_CRTDEFS
#define _CRT_PACKING 8
#ifndef __declspec
#define __declspec(kind) __attribute__((kind))
#endif
#include_next <_mingw.h>
#undef _WIN32
