// lib/app/callout_audio.h
//
// Playback of flight callouts. Callouts are not alarms: they never touch the
// alarm table, button, acknowledge, alarm log or alarm audio queue.
//
//   - A callout starts only when no alarm WAV is queued or playing.
//   - An alarm stops a callout at once. The callout is not resumed.
//   - Highest priority first, then oldest. Each expires after its ttl.
//   - A missing or endless WAV cannot hold the channel.

#ifndef CALLOUT_AUDIO_H
#define CALLOUT_AUDIO_H

#include "types.h"

void callout_audio_init(void);

// Higher prio plays first. event_ms is when the callout was raised; it is
// dropped if it has not started ttl_ms later. A clip already waiting is
// refreshed, not doubled.
void callout_audio_push(uint8_t wav_id, uint8_t prio, uint16_t ttl_ms, uint32_t event_ms);

// Drop a waiting clip that is no longer true. Does not stop a playing one.
void callout_audio_cancel(uint8_t wav_id);

// Call once per pass, just before audio_queue_tick().
void callout_audio_tick(uint32_t now_ms);

// Stop any callout and empty the queue (startup and test mode).
void callout_audio_discard(void);

bool callout_audio_playing(void);

#endif // CALLOUT_AUDIO_H
