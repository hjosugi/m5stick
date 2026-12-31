#pragma once

// Defaults for the stock sketch. The manager sets these in a separate build copy.
#ifndef WC_INBOX
#define WC_INBOX 1
#endif
#ifndef WC_WEATHER
#define WC_WEATHER 1
#endif
#ifndef WC_BATTERY
#define WC_BATTERY 1
#endif
#ifndef WC_TILT
#define WC_TILT 1
#endif
#ifndef WC_ROOM
#define WC_ROOM 1
#endif
#ifndef WC_VOICE
#define WC_VOICE 1
#endif
#ifndef WC_STEPS
#define WC_STEPS 1
#endif
#ifndef WC_LIFT
#define WC_LIFT 1
#endif
#ifndef WC_SOUND
#define WC_SOUND 1
#endif
#ifndef WC_MOTION
#define WC_MOTION 1
#endif
#ifndef WC_MAZE
#define WC_MAZE 1
#endif
#ifndef WC_PRESSURE
#define WC_PRESSURE 1
#endif
#ifndef WC_BLE
#define WC_BLE 1
#endif
// The unconfigured example contains every app but does not monitor in the dark.
#ifndef WC_BACKGROUND
#define WC_BACKGROUND 0
#endif
#ifndef WC_FACE
#define WC_FACE 0
#endif
#ifndef WC_ROTATION
#define WC_ROTATION 0
#endif
#ifndef WC_SECONDS
#define WC_SECONDS 1
#endif
#ifndef WC_HOUR12
#define WC_HOUR12 0
#endif
#ifndef WC_CHARGE
#define WC_CHARGE 1
#endif
#ifndef WC_JAPANESE
#define WC_JAPANESE 1
#endif

#if WC_INBOX && !WC_JAPANESE
#error "USB notifications require the Japanese font"
#endif
