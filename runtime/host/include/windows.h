#ifndef SR_HOST_WINDOWS_H
#define SR_HOST_WINDOWS_H

#ifndef _WIN32
#include "elsewhere.h"
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include_next <windows.h>
#include <mmsystem.h>
#ifndef _WIN32
#include "elsewhere_after.h"
#endif

#include "../names.h"

#endif
