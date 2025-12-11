#include <stdio.h>

#include <cvkm.h>
#include <pixeldump.h>
#include <SDL3/SDL.h>
#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

SDL_AppResult SDL_AppInit(void** app_state, const int argc, char** argv) {
    (void)argc;
    (void)argv;

    pd_config_flags_t flags = PD_CONFIG_FLAG_PREFER_LOW_POWER;
#ifndef NDEBUG
    flags |= PD_CONFIG_FLAG_DEBUG;
#endif

    pd_context_t* context = pd_init(
        &(pd_config_t){
            .window_title = "Pixeldump tests",
            .window_width = 640,
            .window_height = 480,
            .present_mode = PD_PRESENT_MODE_IMMEDIATE,
            .flags = flags,
        });
    if (!context) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fatal error", pd_get_last_error(context), NULL);
        return SDL_APP_FAILURE;
    }

    SDL_Log("Pixeldump initialized.");
    SDL_Log("%s", pd_get_gpu_name(context));

    *app_state = context;
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void* app_state) {
    const float time = (float)pd_get_time(app_state);
    pd_set_clear_color(
        app_state,
        &(vkm_vec4){ {
            vkm_sin(time * 1.1f) * 0.5f + 0.5f,
            vkm_cos(time * 0.5f) * 0.5f + 0.5f,
            vkm_sin(time * 0.2f) * 0.5f + 0.5f,
            1.0f,
        } });
    const int success = pd_render(app_state);
    if (!success) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Fatal error", pd_get_last_error(app_state), NULL);
        return SDL_APP_FAILURE;
    }
//    pd_render(app_state);
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* app_state, SDL_Event* event) {
    (void)app_state;

    if (event->type == SDL_EVENT_QUIT) {
        SDL_Log("Received a quit event.");
        return SDL_APP_SUCCESS;
    }

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void* app_state, const SDL_AppResult result) {
    (void)result;
    SDL_Log("Quitting...");
    pd_fini(app_state);
}
