#include <os.h>
#include <libndls.h>
#include <SDL/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libretro.h"

static SDL_Surface *screen = NULL;
static bool quit_emu = false;

static void core_log(enum retro_log_level level, const char *fmt, ...) {
    (void)level;
    (void)fmt;
}

static bool core_environment(unsigned cmd, void *data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
            struct retro_log_callback *cb = (struct retro_log_callback *)data;
            cb->log = core_log;
            return true;
        }
        case RETRO_ENVIRONMENT_GET_CAN_DUPE: {
            *(bool *)data = true;
            return true;
        }
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            enum retro_pixel_format fmt = *(enum retro_pixel_format *)data;
            return (fmt == RETRO_PIXEL_FORMAT_RGB565);
        }
        default:
            return false;
    }
}

static void core_video_refresh(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (!data || !screen) return;

    if (SDL_MUSTLOCK(screen)) SDL_LockSurface(screen);

    int offset_x = (320 - (int)width) / 2;
    int offset_y = (240 - (int)height) / 2;

    const uint8_t *src = (const uint8_t *)data;
    uint16_t *dst = (uint16_t *)screen->pixels + (offset_y * 320) + offset_x;

    for (unsigned y = 0; y < height; y++) {
        memcpy(dst, src, width * sizeof(uint16_t));
        src += pitch;
        dst += 320;
    }

    if (SDL_MUSTLOCK(screen)) SDL_UnlockSurface(screen);
    SDL_Flip(screen);
}

static void core_audio_sample(int16_t left, int16_t right) {
    (void)left;
    (void)right;
}

static size_t core_audio_sample_batch(const int16_t *data, size_t frames) {
    (void)data;
    return frames;
}

static void core_input_poll(void) {
    if (isKeyPressed(KEY_NSPIRE_ESC)) {
        quit_emu = true;
    }
}

static int16_t core_input_state(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)index;
    if (port != 0 || device != RETRO_DEVICE_JOYPAD) return 0;

    switch (id) {
        case RETRO_DEVICE_ID_JOYPAD_UP:     return isKeyPressed(KEY_NSPIRE_UP) || isKeyPressed(KEY_NSPIRE_8);
        case RETRO_DEVICE_ID_JOYPAD_DOWN:   return isKeyPressed(KEY_NSPIRE_DOWN) || isKeyPressed(KEY_NSPIRE_2);
        case RETRO_DEVICE_ID_JOYPAD_LEFT:   return isKeyPressed(KEY_NSPIRE_LEFT) || isKeyPressed(KEY_NSPIRE_4);
        case RETRO_DEVICE_ID_JOYPAD_RIGHT:  return isKeyPressed(KEY_NSPIRE_RIGHT) || isKeyPressed(KEY_NSPIRE_6);
        case RETRO_DEVICE_ID_JOYPAD_A:      return isKeyPressed(KEY_NSPIRE_CTRL) || isKeyPressed(KEY_NSPIRE_ENTER);
        case RETRO_DEVICE_ID_JOYPAD_B:      return isKeyPressed(KEY_NSPIRE_SHIFT) || isKeyPressed(KEY_NSPIRE_TAB);
        case RETRO_DEVICE_ID_JOYPAD_START:  return isKeyPressed(KEY_NSPIRE_MENU) || isKeyPressed(KEY_NSPIRE_SPACE);
        default: return 0;
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        show_msgbox("nRace", "Associate .ngp / .ngc with nRace in ndless.cfg, then open a ROM directly.");
        return 0;
    }

    const char *rom_path = argv[1];
    FILE *f = fopen(rom_path, "rb");
    if (!f) {
        show_msgbox("nRace Error", "Could not open ROM file.");
        return 1;
    }

    fseek(f, 0, SEEK_END);
    size_t rom_size = ftell(f);
    fseek(f, 0, SEEK_SET);

    void *rom_data = malloc(rom_size);
    if (!rom_data || fread(rom_data, 1, rom_size, f) != rom_size) {
        fclose(f);
        free(rom_data);
        show_msgbox("nRace Error", "Failed to read ROM into memory.");
        return 1;
    }
    fclose(f);

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        free(rom_data);
        return 1;
    }
    screen = SDL_SetVideoMode(320, 240, 16, SDL_SWSURFACE);
    SDL_ShowCursor(SDL_DISABLE);

    retro_set_environment(core_environment);
    retro_set_video_refresh(core_video_refresh);
    retro_set_audio_sample(core_audio_sample);
    retro_set_audio_sample_batch(core_audio_sample_batch);
    retro_set_input_poll(core_input_poll);
    retro_set_input_state(core_input_state);

    retro_init();

    struct retro_game_info game = { rom_path, rom_data, rom_size, NULL };
    if (!retro_load_game(&game)) {
        retro_deinit();
        free(rom_data);
        SDL_Quit();
        show_msgbox("nRace Error", "RACE core failed to load ROM.");
        return 1;
    }

    char save_path[512];
    snprintf(save_path, sizeof(save_path), "%s.sav.tns", rom_path);
    size_t save_size = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void *save_data = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if (save_data && save_size > 0) {
        FILE *sf = fopen(save_path, "rb");
        if (sf) {
            fread(save_data, 1, save_size, sf);
            fclose(sf);
        }
    }

    while (!quit_emu) {
        retro_run();
    }

    if (save_data && save_size > 0) {
        FILE *sf = fopen(save_path, "wb");
        if (sf) {
            fwrite(save_data, 1, save_size, sf);
            fclose(sf);
        }
    }

    retro_unload_game();
    retro_deinit();
    free(rom_data);
    SDL_Quit();
    return 0;
}
