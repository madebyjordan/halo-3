#ifndef PORT_LINUX_PAD_H
#define PORT_LINUX_PAD_H

#include "port_input.h"

#define PORT_JS_DIGITAL_LT 0x10000u
#define PORT_JS_DIGITAL_RT 0x20000u

// hid-playstation reports face buttons by position. xpad instead uses the
// historical BTN_X / BTN_Y aliases. Steam Input's virtual Xbox pad uses xpad.
static inline int port_linux_playstation(const char *vendor, const char *product, const char *name)
{
    if (*vendor && *product)
        return !__builtin_strcmp(vendor, "054c") &&
            (!__builtin_strcmp(product, "0ce6") || !__builtin_strcmp(product, "0df2") ||
             !__builtin_strcmp(product, "05c4") || !__builtin_strcmp(product, "09cc") ||
             !__builtin_strcmp(product, "0ba0"));
    // A sandbox may hide sysfs. Avoid matching generic "Wireless Controller" names.
    return __builtin_strstr(name, "DualSense") != 0 || __builtin_strstr(name, "DualShock 4") != 0;
}

static inline unsigned port_linux_playstation_button(unsigned bit, int analog_lt, int analog_rt)
{
    if (bit == PORT_XINPUT_X) return PORT_XINPUT_Y; // Triangle (north)
    if (bit == PORT_XINPUT_Y) return PORT_XINPUT_X; // Square (west)
    // The same pull also sends a digital button event. Preserve partial travel.
    if ((bit == PORT_JS_DIGITAL_LT && analog_lt) || (bit == PORT_JS_DIGITAL_RT && analog_rt))
        return 0;
    return bit;
}

// hid-generic passes the USB button usages through in report order. These are
// already the physical controls, so don't apply the hid-playstation X/Y swap.
static inline unsigned port_linux_playstation_hid_button(unsigned usage, int analog_lt, int analog_rt)
{
    switch (usage) {
    case 1: return PORT_XINPUT_X; // Square
    case 2: return PORT_XINPUT_A; // Cross
    case 3: return PORT_XINPUT_B; // Circle
    case 4: return PORT_XINPUT_Y; // Triangle
    case 5: return PORT_XINPUT_LEFT_SHOULDER;
    case 6: return PORT_XINPUT_RIGHT_SHOULDER;
    case 7: return analog_lt ? 0 : PORT_JS_DIGITAL_LT;
    case 8: return analog_rt ? 0 : PORT_JS_DIGITAL_RT;
    case 9: return PORT_XINPUT_BACK;
    case 10: return PORT_XINPUT_START;
    case 11: return PORT_XINPUT_LEFT_THUMB;
    case 12: return PORT_XINPUT_RIGHT_THUMB;
    case 13: return PORT_XINPUT_GUIDE;
    default: return 0; // touchpad, mute and additional buttons
    }
}

#endif
