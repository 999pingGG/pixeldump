#pragma once
#ifndef PIXELDUMP_H_
#define PIXELDUMP_H_
#include <stdbool.h>
#include <stdint.h>

#include <cvkm.h>
#include <SDL3/SDL.h>

#ifndef PD_MALLOC
#include <stdlib.h>
#define PD_MALLOC(size) malloc(size)
#endif

#ifndef PD_CALLOC
#include <stdlib.h>
#define PD_CALLOC(count, size) calloc(count, size)
#endif

#ifndef PD_FREE
#include <stdlib.h>
#define PD_FREE(ptr) free(ptr)
#endif

#ifndef PD_STRDUP
#include <string.h>
#ifdef _MSC_VER
#define PD_STRDUP(string) _strdup(string)
#else
#define PD_STRDUP(string) strdup(string)
#endif
#endif

#ifndef PD_API
#define PD_API
#endif

#define PD_SDL_SUBSYSTEMS (SDL_INIT_VIDEO)

typedef struct pd_context_t pd_context_t;

typedef uint8_t pd_present_mode_t;

typedef enum pd_present_modes {
    PD_PRESENT_MODE_VSYNC       = SDL_GPU_PRESENTMODE_VSYNC,
    PD_PRESENT_MODE_IMMEDIATE   = SDL_GPU_PRESENTMODE_IMMEDIATE,
    PD_PRESENT_MODE_MAILBOX     = SDL_GPU_PRESENTMODE_MAILBOX,
} pd_present_modes;

typedef uint8_t pd_config_flags_t;

typedef enum pd_config_flags_bits {
    PD_CONFIG_FLAG_DEBUG            = 1 << 0,
    PD_CONFIG_FLAG_PREFER_LOW_POWER = 1 << 1,
    PD_CONFIG_FLAG_FULLSCREEN       = 1 << 2,
} pd_config_flags_bits;

typedef struct pd_config_t {
    const char* window_title;
    uint16_t window_width, window_height;
    pd_present_mode_t present_mode;
    pd_config_flags_t flags;
} pd_config_t;

#define PD_SET_ERROR(error) do { \
    PD_FREE(context->last_error); \
    context->last_error = PD_STRDUP(error); \
} while (false)

#define PD_CHECKED_SDL_CALL(function, ...) do { \
    if (!function(__VA_ARGS__)) { \
        PD_SET_ERROR(SDL_GetError()); \
        goto error; \
    } \
} while (false)

#define PD_CHECKED_SDL_ASSIGNMENT(variable, function, ...) do { \
    variable = function(__VA_ARGS__); \
    if (!variable) { \
        PD_FREE(context->last_error); \
        context->last_error = PD_STRDUP(SDL_GetError()); \
        goto error; \
    } \
} while (false)

PD_API pd_context_t* pd_init(const pd_config_t* config);

PD_API const char* pd_get_gpu_name(const pd_context_t* context);

PD_API const char* pd_get_last_error(const pd_context_t* context);

PD_API double pd_get_delta_time(const pd_context_t* context);

PD_API double pd_get_time(const pd_context_t* context);

PD_API uint64_t pd_get_current_frame(const pd_context_t* context);

PD_API double pd_get_fps(const pd_context_t* context);

PD_API void pd_set_clear_color(pd_context_t* context, const vkm_vec4* color);

PD_API bool pd_render(pd_context_t* context);

PD_API void pd_fini(pd_context_t* context);
#endif
