#ifndef SR_BARE_JUMP_SIZE_H
#define SR_BARE_JUMP_SIZE_H

#if defined(__APPLE__) && defined(__aarch64__)
typedef int bare_jump_t[48];
#elif defined(__APPLE__) && defined(__x86_64__)
typedef int bare_jump_t[37];
#elif defined(__linux__) && defined(__x86_64__)
typedef long bare_jump_t[25];
#else
#error "the size of jmp_buf is not known here"
#endif

#endif
