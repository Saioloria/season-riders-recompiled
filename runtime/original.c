#include "original.h"

#include <windows.h>
#include <string.h>

#include "engine_info.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "steady_heap.h"

#define PAGE 4096u
#define PAGES 24576
#define REGIONS 8192
#define CALLERS 65536u
#define ARGUMENTS 4
#define RETURN_ADDRESS 0xDEAD0000u

typedef uint32_t(__cdecl *function_t)(uint32_t, uint32_t, uint32_t, uint32_t);

typedef struct {
    uint8_t *start;
    size_t size;
    DWORD protection;
} region_t;

static region_t regions[REGIONS];
static uint8_t *pages[PAGES], *before, *after;
static int region_count, page_count;
static bool watching, disturbed;
static DWORD own_thread;
static uint8_t callers_before[CALLERS], callers_after[CALLERS];

static LONG CALLBACK keep_page(EXCEPTION_POINTERS *error)
{
    const EXCEPTION_RECORD *record = error->ExceptionRecord;
    if (!watching || record->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || record->ExceptionInformation[0] != 1)
        return EXCEPTION_CONTINUE_SEARCH;
    disturbed |= GetCurrentThreadId() != own_thread;
    uint8_t *page = (uint8_t *)(record->ExceptionInformation[1] & ~(ULONG_PTR)(PAGE - 1));
    for (int i = 0; i < region_count; i++) {
        DWORD old;
        if (page < regions[i].start || page >= regions[i].start + regions[i].size)
            continue;
        if (page_count == PAGES) {
            disturbed = true;
        } else {
            memcpy(before + (size_t)page_count * PAGE, page, PAGE);
            pages[page_count++] = page;
        }
        VirtualProtect(page, PAGE, regions[i].protection, &old);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void add_region(uint8_t *start, const uint8_t *end)
{
    MEMORY_BASIC_INFORMATION region;
    for (; start < end && VirtualQuery(start, &region, sizeof region); start = (uint8_t *)region.BaseAddress + region.RegionSize) {
        size_t size = min(region.RegionSize, (size_t)(end - (uint8_t *)region.BaseAddress));
        if (region.State == MEM_COMMIT && region_count < REGIONS &&
            (region.Protect == PAGE_READWRITE || region.Protect == PAGE_EXECUTE_READWRITE))
            regions[region_count++] = (region_t){region.BaseAddress, size, region.Protect};
    }
}

static void find_regions(void)
{
    MEMORY_BASIC_INFORMATION image;
    uint8_t *base = (uint8_t *)(uintptr_t)engine_info.image_base;
    region_count = 0;
    for (uint8_t *at = base; VirtualQuery(at, &image, sizeof image) && image.AllocationBase == base; at += image.RegionSize)
        add_region(at, at + image.RegionSize);
    add_region(steady_heap_start(), steady_heap_end());
}

static void protect(bool on)
{
    DWORD old;
    for (int i = 0; i < region_count; i++)
        VirtualProtect(regions[i].start, regions[i].size,
                       !on ? regions[i].protection : regions[i].protection == PAGE_READWRITE ? PAGE_READONLY : PAGE_EXECUTE_READ,
                       &old);
}

static uint32_t call_original(uint32_t address, const uint32_t *arguments)
{
    uint16_t host, game = g_fpu_cw;
    MEMORY_BASIC_INFORMATION text;
    DWORD old;
    VirtualQuery((void *)(uintptr_t)address, &text, sizeof text);
    VirtualProtect(text.BaseAddress, text.RegionSize, PAGE_EXECUTE_READ, &old);
    __asm fnstcw host
    __asm fldcw game
    uint32_t result = ((function_t)(uintptr_t)address)(arguments[0], arguments[1], arguments[2], arguments[3]);
    __asm fldcw host
    VirtualProtect(text.BaseAddress, text.RegionSize, old, &old);
    return result;
}

static void keep_registers(uint32_t *kept, bool save)
{
    uint32_t *const all[] = {&g_eax, &g_ecx, &g_edx, &g_ebx, &g_esi, &g_edi, &g_ebp, &g_esp};
    for (int i = 0; i < 8; i++)
        *(save ? &kept[i] : all[i]) = *(save ? all[i] : &kept[i]);
}

static void compare(comparison_t *comparison, uint32_t start, const uint8_t *old, const uint8_t *ours, const uint8_t *theirs,
                    uint32_t size)
{
    for (uint32_t i = 0; i < size; i += 4) {
        float a, b;
        uint32_t x, y;
        if (!memcmp(old + i, ours + i, 4) && !memcmp(old + i, theirs + i, 4))
            continue;
        comparison->values++;
        memcpy(&x, ours + i, 4);
        memcpy(&y, theirs + i, 4);
        if (x == y || (x & 0xFFFF0000) == RETURN_ADDRESS)
            continue;
        if (comparison->different++ > 59)
            continue;
        memcpy(&a, ours + i, 4);
        memcpy(&b, theirs + i, 4);
        log_line("%s, call %u: at %08X our code writes %.9g (%08X), the original %.9g (%08X)", comparison->name, comparison->calls, start + i, a, x, b, y);
    }
}

static int find_page(const uint8_t *page, int from, int to)
{
    for (int i = from; i < to; i++)
        if (pages[i] == page)
            return i;
    return -1;
}

static bool prepare(void)
{
    if (before)
        return after != NULL;
    before = VirtualAlloc(NULL, (size_t)PAGES * PAGE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (before && AddVectoredExceptionHandler(1, keep_page))
        after = VirtualAlloc(NULL, (size_t)PAGES * PAGE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    return after != NULL;
}

static void take_back(int from, int to, const uint8_t *memory)
{
    for (int i = to - 1; i >= from; i--)
        memcpy(pages[i], memory + (size_t)i * PAGE, PAGE);
}

void original_compare(comparison_t *comparison, recomp_func_t lifted)
{
    uint32_t arguments[ARGUMENTS], registers[8], entry = g_esp;
    if (comparison->calls++ % (unsigned)comparison->every || watching || !prepare()) {
        lifted();
        return;
    }
    uint32_t callers = min(CALLERS, (MEM32(g_fs_base + 4) - entry) & ~3u);
    memcpy(arguments, (const void *)(uintptr_t)(entry + 4), sizeof arguments);
    memcpy(callers_before, (const void *)(uintptr_t)entry, callers);
    find_regions();
    page_count = 0;
    disturbed = false;
    own_thread = GetCurrentThreadId();
    watching = true;
    protect(true);
    lifted();
    protect(false);
    int touched = page_count;
    for (int i = 0; i < touched; i++)
        memcpy(after + (size_t)i * PAGE, pages[i], PAGE);
    take_back(0, touched, before);
    memcpy(callers_after, (const void *)(uintptr_t)entry, callers);
    memcpy((void *)(uintptr_t)entry, callers_before, callers);
    keep_registers(registers, true);
    protect(true);
    call_original(comparison->address, arguments);
    protect(false);
    watching = false;
    keep_registers(registers, false);
    if (disturbed)
        comparison->disturbed++;
    if (!disturbed) {
        comparison->compared++;
        for (int i = 0; i < touched; i++)
            compare(comparison, (uint32_t)(uintptr_t)pages[i], before + (size_t)i * PAGE, after + (size_t)i * PAGE, pages[i], PAGE);
        for (int i = touched; i < page_count; i++)
            if (find_page(pages[i], 0, touched) < 0)
                compare(comparison, (uint32_t)(uintptr_t)pages[i], before + (size_t)i * PAGE, before + (size_t)i * PAGE, pages[i], PAGE);
        compare(comparison, entry + 4, callers_before + 4, callers_after + 4, (const uint8_t *)(uintptr_t)(entry + 4), callers - 4);
    }
    take_back(touched, page_count, before);
    take_back(0, touched, after);
    memcpy((void *)(uintptr_t)entry, callers_after, callers);
}

void original_report(const comparison_t *comparison)
{
    if (options.verify && comparison->calls && !comparison->compared)
        log_line("%s: NOTHING WAS COMPARED, there was no room for it", comparison->name);
    if (options.verify)
        log_line("%s: %u of %u calls compared with the original, %u numbers, %u different. %u more were disturbed by other threads",
                 comparison->name, comparison->compared, comparison->calls, comparison->values, comparison->different,
                 comparison->disturbed);
}
