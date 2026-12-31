#ifndef SR_HUD_H
#define SR_HUD_H

#include <stdbool.h>
#include <stdint.h>

void hud_frame(void);
void hud_reason(const char *reason);
void hud_file(const char *path, bool writes);
void hud_waited(uint64_t since, const char *reason);
void hud_test_stutter(int milliseconds);
void hud_picture(unsigned width, unsigned height, int samples);
void hud_show(float width, float height);
void hud_next(void);
void hud_report_speed(void);

#endif
