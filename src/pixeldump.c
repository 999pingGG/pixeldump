#include "pixeldump.h"

#include <SDL3/SDL.h>

#define PD_BACKGROUND_DELAY 100

typedef struct pd_context_t {
    SDL_FColor clear_color;
    SDL_GPUDevice* device;
    SDL_Window* window;
    Uint64 performance_counter_frequency, initial_performance_counter, last_performance_counter, current_frame;
    double fractional_performance_counter_to_double, delta_time;
    vkm_usvec2 window_size;
    char* last_error;
} pd_context_t;

// Workaround for SDL issue where internal Vulkan calls that SDL_WaitAndAcquireGPUSwapchainTexture() make
// when switching between apps or turning the screen off in Android fail.
// Remove this workaround when and if that issue is fixed.
#ifdef ANDROID
#define PD_ERRORS_TO_IGNORE 3
static int pd__errors_to_ignore = PD_ERRORS_TO_IGNORE;
#endif
static bool pd__foreground = true;

static bool pd__process_event(void* user_data, SDL_Event* event) {
    (void)user_data;

    switch (event->type) {
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
        case SDL_EVENT_WINDOW_HIDDEN:
        case SDL_EVENT_WINDOW_MINIMIZED:
#ifdef ANDROID
            pd__errors_to_ignore = PD_ERRORS_TO_IGNORE;
#endif
            pd__foreground = false;
            break;
        case SDL_EVENT_DID_ENTER_FOREGROUND:
        case SDL_EVENT_WINDOW_SHOWN:
        case SDL_EVENT_WINDOW_MAXIMIZED:
        case SDL_EVENT_WINDOW_RESTORED:
            pd__foreground = true;
            break;
        case SDL_EVENT_TERMINATING:
            pd__foreground = false;
            break;
        default:
            break;
    }

    return true;
}

PD_API pd_context_t* pd_init(const pd_config_t* config) {
    SDL_PropertiesID props = 0;

    pd_context_t* context = PD_CALLOC(1, sizeof(*context));

    PD_CHECKED_SDL_CALL(SDL_InitSubSystem, PD_SDL_SUBSYSTEMS);

    props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    SDL_SetBooleanProperty(
            props,
            SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN,
            (config->flags & PD_CONFIG_FLAG_DEBUG) > 0);
    SDL_SetBooleanProperty(
            props,
            SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN,
            (config->flags & PD_CONFIG_FLAG_PREFER_LOW_POWER) > 0);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_D3D12_ALLOW_FEWER_RESOURCE_SLOTS_BOOLEAN, true);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);
    PD_CHECKED_SDL_ASSIGNMENT(context->device, SDL_CreateGPUDeviceWithProperties, props);
    SDL_DestroyProperties(props);
    props = 0;

    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
#ifdef ANDROID
    // Android always has a fullscreen
    flags |= SDL_WINDOW_FULLSCREEN;
#else
    if (config->flags & PD_CONFIG_FLAG_FULLSCREEN) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
#endif

    PD_CHECKED_SDL_ASSIGNMENT(
            context->window,
            SDL_CreateWindow,
            config->window_title,
            config->window_width,
            config->window_height,
            flags);
    // get the actual window dimensions
    int width, height;
    SDL_GetWindowSize(context->window, &width, &height);
    context->window_size = (vkm_usvec2){ { (uint16_t)width, (uint16_t)height } };

    PD_CHECKED_SDL_CALL(SDL_ClaimWindowForGPUDevice, context->device, context->window);
    SDL_SetGPUSwapchainParameters(
            context->device,
            context->window,
            SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
#ifdef ANDROID
            // force vsync on Android due to power/thermal constraints
            SDL_GPU_PRESENTMODE_VSYNC);
#else
            config->present_mode);
#endif

    context->performance_counter_frequency = SDL_GetPerformanceFrequency();
    context->fractional_performance_counter_to_double = 1.0 / (double)context->performance_counter_frequency;
    context->initial_performance_counter = context->last_performance_counter = SDL_GetPerformanceCounter();

    SDL_AddEventWatch(pd__process_event, NULL);

    return context;

    error:
    SDL_ReleaseWindowFromGPUDevice(context->device, context->window);
    SDL_DestroyWindow(context->window);
    SDL_DestroyGPUDevice(context->device);
    SDL_DestroyProperties(props);
    SDL_QuitSubSystem(PD_SDL_SUBSYSTEMS);
    PD_FREE(context);
    return false;
}

PD_API const char* pd_get_gpu_name(const pd_context_t* context) {
    return SDL_GetStringProperty(SDL_GetGPUDeviceProperties(context->device), SDL_PROP_GPU_DEVICE_NAME_STRING, NULL);
}

PD_API const char* pd_get_last_error(const pd_context_t* context) {
    return context->last_error;
}

static double pd__performance_counter_to_double(const pd_context_t* context, const uint64_t performance_counter) {
    const uint64_t seconds = performance_counter / context->performance_counter_frequency;
    const uint64_t remainder = performance_counter % context->performance_counter_frequency;

    return (double)seconds + (double)remainder * context->fractional_performance_counter_to_double;
}

PD_API double pd_get_delta_time(const pd_context_t* context) {
    return context->delta_time;
}

PD_API double pd_get_time(const pd_context_t* context) {
    return pd__performance_counter_to_double(
            context,
            SDL_GetPerformanceCounter() - context->initial_performance_counter);
}

PD_API uint64_t pd_get_current_frame(const pd_context_t* context) {
    return context->current_frame;
}

PD_API double pd_get_fps(const pd_context_t* context) {
    return 1.0 / context->delta_time;
}

PD_API void pd_set_clear_color(pd_context_t* context, const vkm_vec4* color) {
    context->clear_color = *(const SDL_FColor*)color;
}

PD_API bool pd_render(pd_context_t* context) {
    SDL_GPUCommandBuffer* command_buffer = NULL;

    if (!pd__foreground) {
#ifdef ANDROID
        pd__errors_to_ignore = PD_ERRORS_TO_IGNORE;
#else
        SDL_Delay(PD_BACKGROUND_DELAY);
#endif
    }

    const Uint64 performance_counter = SDL_GetPerformanceCounter();
    const Uint64 delta_performance_counter = performance_counter - context->last_performance_counter;
    context->delta_time = pd__performance_counter_to_double(context, delta_performance_counter);
    context->last_performance_counter = performance_counter;

    PD_CHECKED_SDL_ASSIGNMENT(command_buffer, SDL_AcquireGPUCommandBuffer, context->device);

    SDL_GPUTexture* swapchain_texture;
    PD_CHECKED_SDL_CALL(
            SDL_WaitAndAcquireGPUSwapchainTexture,
            command_buffer,
            context->window,
            &swapchain_texture,
            NULL,
            NULL);
    if (swapchain_texture) {
        SDL_GPURenderPass* render_pass = SDL_BeginGPURenderPass(
                command_buffer,
                &(SDL_GPUColorTargetInfo){
                    .texture = swapchain_texture,
                    .clear_color = context->clear_color,
                    .load_op = SDL_GPU_LOADOP_CLEAR,
                    .store_op = SDL_GPU_STOREOP_STORE,
                },
                1,
                NULL);
        SDL_EndGPURenderPass(render_pass);
    }

    SDL_SubmitGPUCommandBuffer(command_buffer);
    return true;

    error:
    SDL_SubmitGPUCommandBuffer(command_buffer);
#ifdef ANDROID
    if (pd__errors_to_ignore) {
        pd__errors_to_ignore--;
        return true;
    }
#endif
    return false;
}

PD_API void pd_fini(pd_context_t* context) {
    SDL_ReleaseWindowFromGPUDevice(context->device, context->window);
    SDL_DestroyWindow(context->window);
    SDL_DestroyGPUDevice(context->device);
    SDL_QuitSubSystem(PD_SDL_SUBSYSTEMS);
    PD_FREE(context);
}
