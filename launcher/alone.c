#include "api.h"
#include "focus.h"
#include "input.h"
#include "pages.h"
#include "quality.h"
#include "settings.h"
#include "wheel.h"

bool api_works(int graphics)
{
    return graphics == GRAPHICS_VULKAN;
}

bool api_failed(int graphics)
{
    (void)graphics;
    return false;
}

void api_forget_failure(void)
{
}

bool focus_fills_screen(void)
{
    return false;
}

bool pages_open(void)
{
    return false;
}

bool wheel_open(void)
{
    return false;
}

level_t quality_level(void)
{
    return settings.quality ? (level_t)(settings.quality - 1) : LEVEL_HIGHEST;
}

float quality_scale(int width, int height)
{
    (void)width;
    (void)height;
    return 1.0f;
}

bool input_test_pad(const char *name, float value)
{
    (void)name;
    (void)value;
    return false;
}

bool input_test_controller(const char *family)
{
    (void)family;
    return false;
}
