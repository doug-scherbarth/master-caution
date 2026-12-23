// src/hal_teensy/audio_glue.cpp
// Teensy Audio Library wrapper — plays WAV files from the built-in SD card.
//
// Files must be 16-bit PCM 44100 Hz stereo, named 0.WAV, 1.WAV, …
// on a FAT32 microSD inserted in the Teensy 4.1's underside slot.
//
// Wiring (PCM5102A breakout):
//   Teensy pin 7  → PCM5102A DIN
//   Teensy pin 20 → PCM5102A LRCK
//   Teensy pin 21 → PCM5102A BCK
//   FMT/SCK/FLT/DEMP/XSMT pulled per PCM5102A datasheet defaults

#include <Audio.h>
#include <SD.h>
#include "audio_glue.h"
#include "play_gate.h"

static bool             g_sd_ok = false;
static play_gate_t      g_gate;
static AudioPlaySdWav   g_player;
static AudioAmplifier   g_amp_l;
static AudioAmplifier   g_amp_r;
static AudioOutputI2S   g_i2s;
static AudioConnection  g_patch_pl(g_player, 0, g_amp_l, 0);
static AudioConnection  g_patch_pr(g_player, 1, g_amp_r, 0);
static AudioConnection  g_patch_al(g_amp_l,  0, g_i2s,   0);
static AudioConnection  g_patch_ar(g_amp_r,  0, g_i2s,   1);

void audio_glue_init(void) {
    AudioMemory(24);
    g_amp_l.gain(0.3f);   // default; overridden by audio_cfg_load() in app_init()
    g_amp_r.gain(0.3f);
    if (SD.begin(BUILTIN_SDCARD)) {
        File f = SD.open("0.WAV");
        g_sd_ok = (bool)f;
        if (f) f.close();
    }
}

void audio_glue_set_gain(float gain) {
    g_amp_l.gain(gain);
    g_amp_r.gain(gain);
}

void audio_glue_play(uint8_t wav_id) {
    char name[8];
    snprintf(name, sizeof(name), "%u.WAV", wav_id);
    play_gate_start(&g_gate, millis(), g_player.play(name));
}

void audio_glue_stop(void) {
    g_player.stop();
    play_gate_stop(&g_gate);
}

// isPlaying() alone is false until the header has been read: see play_gate.h.
bool audio_glue_busy(void) {
    const bool playing = g_player.isPlaying();
    const bool stopped = g_player.isStopped();
    return play_gate_busy(&g_gate, millis(), playing, stopped);
}
bool audio_glue_sd_ok(void) { return g_sd_ok; }
