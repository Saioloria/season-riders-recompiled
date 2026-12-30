#ifndef SR_NAMES_H
#define SR_NAMES_H

HWND WINAPI host_CreateWindowExA(DWORD extended, LPCSTR name, LPCSTR title, DWORD style, int x, int y, int width, int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID data);
BOOL WINAPI host_GetClientRect(HWND window, RECT *area);
BOOL WINAPI host_GetWindowRect(HWND window, RECT *area);
BOOL WINAPI host_SetWindowPos(HWND window, HWND after, int x, int y, int width, int height, UINT flags);
BOOL WINAPI host_AdjustWindowRect(RECT *area, DWORD style, BOOL menu);
BOOL WINAPI host_IsIconic(HWND window);
BOOL WINAPI host_IsZoomed(HWND window);
BOOL WINAPI host_ShowWindow(HWND window, int how);
HMONITOR WINAPI host_MonitorFromWindow(HWND window, DWORD flags);
HMONITOR WINAPI host_MonitorFromPoint(POINT point, DWORD flags);
BOOL WINAPI host_GetMonitorInfoA(HMONITOR monitor, MONITORINFO *info);
LONG_PTR WINAPI host_SetWindowLongPtrA(HWND window, int index, LONG_PTR value);
LRESULT WINAPI host_CallWindowProcA(WNDPROC procedure, HWND window, UINT message, WPARAM wide, LPARAM value);
LRESULT WINAPI host_SendMessageA(HWND window, UINT message, WPARAM wide, LPARAM value);
BOOL WINAPI host_PostMessageA(HWND window, UINT message, WPARAM wide, LPARAM value);

#define CreateWindowExA host_CreateWindowExA
#define GetClientRect host_GetClientRect
#define GetWindowRect host_GetWindowRect
#define SetWindowPos host_SetWindowPos
#define AdjustWindowRect host_AdjustWindowRect
#define IsIconic host_IsIconic
#define IsZoomed host_IsZoomed
#define ShowWindow host_ShowWindow
#define MonitorFromWindow host_MonitorFromWindow
#define MonitorFromPoint host_MonitorFromPoint
#undef GetMonitorInfoA
#define GetMonitorInfoA host_GetMonitorInfoA
#undef SetWindowLongPtrA
#define SetWindowLongPtrA host_SetWindowLongPtrA
#define CallWindowProcA host_CallWindowProcA
#define SendMessageA host_SendMessageA
#define PostMessageA host_PostMessageA

#endif
