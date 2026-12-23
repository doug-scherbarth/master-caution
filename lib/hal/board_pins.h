// lib/hal/board_pins.h
//
// Teensy pins for the 14 alarm channels, and the Horizon serial option.
//
// HORIZON_SERIAL = 0 (default): the production board pin map.
// HORIZON_SERIAL = 1: the Horizon's serial line replaces the Vfe discrete.

#ifndef BOARD_PINS_H
#define BOARD_PINS_H

#ifndef HORIZON_SERIAL
#define HORIZON_SERIAL 0
#endif

#define PIN_NONE 0xFFu   // channel has no pin: always reads de-asserted

// ===== HORIZON WIRING: EDIT HERE ONLY ======================================
// J1 numbers are PCB NET numbers. The number moulded on the connector may be
// mirrored (net 11 = moulded 13, net 13 = moulded 11). NOT CONFIRMED: check
// continuity from the connector to the Teensy pin before wiring.
//
//   Signal              flag 0                flag 1
//   FUEL_PRESS_LOW      J1 net 11, pin 16     J1 net 13, pin 22
//   AIRSPEED_OVER_VFE   J1 net 13, pin 22     no pin, derived from serial IAS
//   Horizon RX          none                  J1 net 11, pin 16 (Serial4 RX)
//
// Serial4 also claims pin 17 (its TX), which is the FLAPS_DEPLOYED input.
// hal_init() opens the port before any alarm pinMode() so pin 17 goes back to
// being an input. If you move to another port, check its TX pin the same way.
#if HORIZON_SERIAL
#define PIN_FUEL_PRESS_LOW     22
#define PIN_AIRSPEED_OVER_VFE  PIN_NONE
#define HORIZON_PORT           Serial4   // RX pin 16, TX pin 17
#define HORIZON_RX_PIN         16
#define HORIZON_BAUD           115200
#define HORIZON_FORMAT         SERIAL_8N1   // through an RS-232 converter
#else
#define PIN_FUEL_PRESS_LOW     16
#define PIN_AIRSPEED_OVER_VFE  22
#endif
// ===== END HORIZON WIRING ==================================================

// Indexed by channel_id.
#define ALARM_PIN_LIST { \
     0,  1,  5,  6,  8,  9, 11, 12, 14, 15, \
    PIN_FUEL_PRESS_LOW, 17, PIN_AIRSPEED_OVER_VFE, 10 }

#endif // BOARD_PINS_H
