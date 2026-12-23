// lib/app/link_watch.h
//
// Has the Horizon's serial line come up since boot? Runs from the main loop next
// to startup and the alarms, and never waits for anything.
//
//   WAITING ──5 good frames in a row──► ONLINE   (stays; the callout engine then
//      │                                 ▲         watches for lost data)
//      └──wait_ms without that──► OFFLINE┘   (keeps listening)

#ifndef LINK_WATCH_H
#define LINK_WATCH_H

#include "types.h"

#define LINK_GOOD_FRAMES 5u

typedef enum { LINK_WAITING = 0, LINK_ONLINE, LINK_OFFLINE } link_state_t;

void         link_watch_init(uint32_t now_ms, uint32_t wait_ms);
void         link_watch_bad_line(void);                   // restarts the count
void         link_watch_frame(bool palt_ok, float palt_ft, bool ias_ok, float ias_kt);
void         link_watch_tick(uint32_t now_ms);            // WAITING → OFFLINE
link_state_t link_watch_state(void);

#endif // LINK_WATCH_H
