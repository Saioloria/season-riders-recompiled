#ifndef SR_NOTICE_H
#define SR_NOTICE_H

#include <stdbool.h>

void notice_saved(bool saved);
void notice_saved_by_itself(void);
void notice_textures(void);
void notice_reload(void);
void notice_picture(void);
void notice_filter(void);
void notice_trial(void);
void notice_photo(bool saved);
void notice_wait(void);
void notice_show(float width, float height);

#endif
