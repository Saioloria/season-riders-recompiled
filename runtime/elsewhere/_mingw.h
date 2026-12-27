#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <wchar.h>
#define _WIN32 1
#define _X86_ 1
#define _INC_CORECRT
#define _INC_CRTDEFS
#define _CRT_PACKING 8
#include_next <_mingw.h>
#undef _WIN32
