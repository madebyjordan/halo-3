// Host-independent checks for the Linux controller layout selection and XInput bits.
#include "../../sdk/input/linux_pad.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main(void)
{
    CHECK(port_linux_playstation("054c", "0ce6", "Wireless Controller"));
    CHECK(port_linux_playstation("054c", "0df2", ""));
    CHECK(port_linux_playstation("054c", "09cc", ""));
    CHECK(port_linux_playstation("", "", "Sony Interactive Entertainment DualSense Wireless Controller"));
    CHECK(!port_linux_playstation("28de", "11ff", "Microsoft X-Box 360 pad 0"));
    CHECK(!port_linux_playstation("045e", "028e", "DualSense via Steam Input"));
    CHECK(!port_linux_playstation("", "", "Wireless Controller"));
    CHECK(port_linux_playstation_button(PORT_XINPUT_A, 1, 1) == PORT_XINPUT_A);
    CHECK(port_linux_playstation_button(PORT_XINPUT_B, 1, 1) == PORT_XINPUT_B);
    CHECK(port_linux_playstation_button(PORT_XINPUT_X, 1, 1) == PORT_XINPUT_Y);
    CHECK(port_linux_playstation_button(PORT_XINPUT_Y, 1, 1) == PORT_XINPUT_X);
    CHECK(port_linux_playstation_button(PORT_XINPUT_BACK, 1, 1) == PORT_XINPUT_BACK);
    CHECK(port_linux_playstation_button(PORT_XINPUT_START, 1, 1) == PORT_XINPUT_START);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_LT, 1, 0) == 0);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_RT, 0, 1) == 0);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_LT, 0, 1) == PORT_JS_DIGITAL_LT);
    CHECK(port_linux_playstation_button(PORT_JS_DIGITAL_RT, 1, 0) == PORT_JS_DIGITAL_RT);
    CHECK(port_linux_playstation_hid_button(1, 1, 1) == PORT_XINPUT_X);
    CHECK(port_linux_playstation_hid_button(2, 1, 1) == PORT_XINPUT_A);
    CHECK(port_linux_playstation_hid_button(3, 1, 1) == PORT_XINPUT_B);
    CHECK(port_linux_playstation_hid_button(4, 1, 1) == PORT_XINPUT_Y);
    CHECK(port_linux_playstation_hid_button(7, 1, 0) == 0);
    CHECK(port_linux_playstation_hid_button(8, 0, 1) == 0);
    CHECK(port_linux_playstation_hid_button(7, 0, 1) == PORT_JS_DIGITAL_LT);
    CHECK(port_linux_playstation_hid_button(8, 1, 0) == PORT_JS_DIGITAL_RT);
    CHECK(port_linux_playstation_hid_button(14, 1, 1) == 0);
    CHECK(port_linux_playstation_hid_button(15, 1, 1) == 0);
    return 0;
}
