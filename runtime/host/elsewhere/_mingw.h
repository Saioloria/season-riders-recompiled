#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>
#include <wchar.h>
#define _WIN32 1
#define _WIN64 1
#if defined(__x86_64__)
#define _AMD64_ 1
#else
#define _ARM64_ 1
#endif
#ifndef __clang__
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
#define _cdecl
#define _stdcall
#define _fastcall
#endif
#ifndef __declspec
#define __declspec(kind) __attribute__((kind))
#endif
#define _INC_CORECRT
#define _INC_CRTDEFS
#define _CRT_PACKING 8
#define _SIZE_T_DEFINED
#define _SSIZE_T_DEFINED
#define _RSIZE_T_DEFINED
#define _INTPTR_T_DEFINED
#define _UINTPTR_T_DEFINED
#define _PTRDIFF_T_DEFINED
#define _PTRDIFF_T_
#define _WCHAR_T_DEFINED
#define _WCTYPE_T_DEFINED
#define _TIME_T_DEFINED
#define _ERRCODE_DEFINED
#include_next <_mingw.h>
#undef _WIN32
