#pragma warning(push, 0)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#ifdef __ARM_NEON
#define STBI_NEON
#endif
#include "stb_image.h"
#pragma warning(pop)
