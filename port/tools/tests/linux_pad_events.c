// Linux CPU test. Feed joydev events through the game's real poller without a controller.
// clang -std=gnu11 -pthread port/tools/tests/linux_pad_events.c -o /tmp/linux_pad_events
#include "../../sdk/runtime/input_linux.c"

void PORT_MS_ABI port_write_error(const char *text) { (void)text; }

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

static int feed(int fd, unsigned type, unsigned number, short value, port_input_gamepad *out)
{
    const struct js_event event = { .type = type, .number = number, .value = value };
    return write(fd, &event, sizeof(event)) == sizeof(event) && port_input_hardware_state(0, out, 1);
}

int main(void)
{
    int fds[2];
    CHECK(pipe(fds) == 0);
    CHECK(fcntl(fds[0], F_SETFL, O_NONBLOCK) == 0);
    g_pads_initialized = 1;
    g_pads[0].fd = fds[0];
    reset_state(0);
    port_input_gamepad pad;
    unsigned short hid[15];
    for (unsigned i = 0; i < COUNT(hid); ++i)
        hid[i] = BTN_GAMEPAD + i;
    const enum pad_layout generic = pad_layout_for("054c", "0ce6", "Wireless Controller", hid, COUNT(hid));
    const enum pad_layout native = pad_layout_for("054c", "0ce6", "DualSense", k_playstation_buttons,
                                                   COUNT(k_playstation_buttons));
    CHECK(generic == k_pad_ps_hid && native == k_pad_ps);
    CHECK(pad_layout_for("", "", "Wireless Controller", hid, COUNT(hid)) == generic);
    CHECK(pad_layout_for("", "", "Wireless Controller", k_playstation_buttons, COUNT(k_playstation_buttons)) == native);
    CHECK(pad_layout_for("", "", "Xbox Wireless Controller", hid, COUNT(hid)) == k_pad_default);
    CHECK(pad_layout_for("045e", "028e", "Wireless Controller", hid, COUNT(hid)) == k_pad_default);
    CHECK(pad_layout_for("28de", "11ff", "Microsoft X-Box 360 pad 0", k_xpad_buttons, COUNT(k_xpad_buttons))
          == k_pad_default);

    // Square, Cross, Circle, Triangle, then shoulders, Create, Options, L3, R3, PS.
    const unsigned expected[] = { PORT_XINPUT_X, PORT_XINPUT_A, PORT_XINPUT_B, PORT_XINPUT_Y,
        PORT_XINPUT_LEFT_SHOULDER, PORT_XINPUT_RIGHT_SHOULDER, PORT_XINPUT_BACK, PORT_XINPUT_START,
        PORT_XINPUT_LEFT_THUMB, PORT_XINPUT_RIGHT_THUMB, PORT_XINPUT_GUIDE };
    const unsigned raw[] = { 0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 12 };
    const unsigned ps[] = { 3, 0, 1, 2, 4, 5, 8, 9, 11, 12, 10 };
    const unsigned xbox[] = { 2, 0, 1, 3, 4, 5, 6, 7, 9, 10, 8 };
    for (int pass = 0; pass < 3; ++pass) {
        const unsigned *indices = pass == 0 ? raw : pass == 1 ? ps : xbox;
        if (pass == 0)
            map_controls(0, generic, k_xpad_axes, COUNT(k_xpad_axes), hid, COUNT(hid));
        else if (pass == 1)
            map_controls(0, native, k_xpad_axes, COUNT(k_xpad_axes), k_playstation_buttons, COUNT(k_playstation_buttons));
        else
            map_controls(0, k_pad_default, k_xpad_axes, COUNT(k_xpad_axes), k_xpad_buttons, COUNT(k_xpad_buttons));
        for (unsigned i = 0; i < COUNT(expected); ++i) {
            CHECK(feed(fds[1], JS_EVENT_BUTTON, indices[i], 1, &pad) && pad.buttons == expected[i]);
            CHECK(feed(fds[1], JS_EVENT_BUTTON, indices[i], 0, &pad) && pad.buttons == 0);
        }
    }

    // A remapped joydev index still follows its code. The digital L2 event must
    // leave partial travel alone, and neither stick should drive a trigger.
    hid[0] = BTN_C;
    hid[2] = BTN_SOUTH;
    map_controls(0, generic, k_xpad_axes, COUNT(k_xpad_axes), hid, COUNT(hid));
    CHECK(feed(fds[1], JS_EVENT_BUTTON, 0, 1, &pad) && pad.buttons == PORT_XINPUT_B);
    CHECK(feed(fds[1], JS_EVENT_BUTTON, 0, 0, &pad) && pad.buttons == 0);
    CHECK(feed(fds[1], JS_EVENT_AXIS, 2, 12345, &pad) && pad.thumb_rx == 12345);
    CHECK(feed(fds[1], JS_EVENT_AXIS, 5, -23456, &pad) && pad.thumb_ry == 23456);
    CHECK(!pad.left_trigger && !pad.right_trigger);
    CHECK(feed(fds[1], JS_EVENT_AXIS, 3, 0, &pad) && pad.left_trigger == 127);
    CHECK(feed(fds[1], JS_EVENT_BUTTON, 6, 1, &pad) && pad.left_trigger == 127);
    CHECK(feed(fds[1], JS_EVENT_AXIS, 4, 32767, &pad) && pad.right_trigger == 255);
    CHECK(pad.thumb_rx == 12345 && pad.thumb_ry == 23456);
    close(fds[0]);
    close(fds[1]);
    return 0;
}
