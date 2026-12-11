// port/probe/extra: Game Controls' two views, Controller (Halo 3's own page) and Keyboard & Mouse (the PC settings
// card with the bindings, start_menu_pc_settings.cpp), and the Keyboard & Mouse view's keyboard map. PC-only game
// code; the console build has no such unit.
//
// start_menu_pc_settings.cpp, on the main thread once per UI update (controls_map_update, from port_ui_mouse_tick),
// finds Game Controls on top of the Start Menu and publishes what the views show: where the page's title is (the
// header's view switch and the map are placed from it, so they move and fade with the page), the bindings, the row in
// focus's hint and a capture in progress. guide_ingame_ui.cpp draws them over the frame (guide_ingame_ui_render, before the
// Guide) with the Guide's own drawing, and publishes where it drew the keys and the switch's arrows; the mouse
// (ui_mouse.cpp) asks controls_map_pointer about those first: hovering a key shows what it does, clicking one records
// the next key or button pressed and moves the key's actions onto it, the arrows switch the view. The bindings have
// no rows of their own: the map is how they change (an action left with no input shows as a "Not bound" chip in the
// footer, which takes the next key pressed).
#ifndef PORT_PROBE_EXTRA_CONTROLS_MAP_H
#define PORT_PROBE_EXTRA_CONTROLS_MAP_H

#include "input/kbm_bindings.h"

enum { k_controls_map_actions = 24, k_controls_map_hits = 160 };
enum e_controls_view { k_controls_view_none, k_controls_view_controller, k_controls_view_kbm };
// What a place on the map is: an input (port/sdk/input/kbm_bindings.h's port_kbm_code), the header's arrows, or an
// action no input presses (the footer's "Not bound" chips: k_controls_target_action + its port_kbm_action).
enum { k_controls_target_previous = -1, k_controls_target_next = -2, k_controls_target_action = 1000 };

// The keys gameplay keeps whatever the bindings say (port/sdk/input/kbm_context.c's fixed keys; Escape is the Pause
// binding, which cannot change either): lit on the map with what they do, never rebound.
struct controls_map_fixed
{
    int code;
    const char *label;
};
static const controls_map_fixed k_controls_map_fixed[] = {
    { k_port_key_f1, "Settings (Start Menu)" },
    { k_port_key_home, "Xbox Guide" },
    { k_port_key_grave, "Xbox Guide" },
};

struct controls_map_view
{
    int view;              // e_controls_view
    float x, y;            // the page's title text, its top left, in the frame's pixels
    float alpha;           // the title's
    int focused_action;    // the row in focus is this action's binding (-1: not a binding)
    int capture_code;      // the input the map is moving to the next key pressed (0: none)
    int capture_action;    // the action without an input that the next key pressed is for (-1: none)
    unsigned char codes[k_controls_map_actions][2];
    char hint[256];        // what the row in focus does, or what the page says now (the list's own hint is hidden)
};

struct controls_map_hit
{
    float x0, y0, x1, y1;  // the frame's pixels
    int target;
};

// The main thread, once per UI update.
void controls_map_update();
// The main thread: the mouse at (x, y) in the frame's pixels (negative: outside it); `choose`: clicked. True when it is
// on the map or the switch (the page does not see it).
bool controls_map_pointer(float x, float y, bool choose);
// The render thread: the view to draw (false: none) and the target under the mouse (0: none); then where it drew.
bool controls_map_snapshot(controls_map_view *view, int *hover);
void controls_map_set_hits(const controls_map_hit *hits, int count);

#endif
