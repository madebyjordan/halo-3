#ifndef PORT_PROBE_HD_TEXT_ATLAS_H
#define PORT_PROBE_HD_TEXT_ATLAS_H

#include "port_hd_font_family.h"

struct D3DTexture;
struct s_font_header;
union real_rectangle2d;

// An HD glyph in the atlas: its size in pixels, its left edge right of the whole pixel its pen is in and its top row
// above the baseline.
struct s_port_ui_hd_glyph
{
    int width, height, bearing_x, bearing_y;
};

// HD glyphs are drawn at a pen position to a quarter of a pixel.
const int k_port_hd_pen_phases = 4;
// The game sets its Conduit strikes with open letter-spacing: Halo 3's menu lines measure about 50/1000 em per letter
// wider than the font's own advances (ODST's strikes are wider, 75/1000). HD text and key prompt legends keep that
// tracking.
const float k_port_hd_conduit_tracking = 0.05f;

// The HD font's spacing for a character of a strike, in the strike's pixels: the advance from its pen to the next pen,
// and the kerning from the previous character's.
struct s_port_hd_text_spacing
{
    float advance, kerning;
};

bool port_ui_hd_text_prepare_atlas();
// The HD font's spacing for `character` of the strike `header`, where HD text draws it. False for text drawn in the
// game's own font, which keeps the strike's own spacing.
bool port_hd_text_spacing(const s_font_header *header, unsigned long previous, unsigned long character,
    s_port_hd_text_spacing *spacing);
// PC glyphs use local coordinates within the character, independent of the bitmap cache.
void port_text_bitmap_texels(long font, unsigned long character, long index, real_rectangle2d *texels);
struct s_widget_geometry;
void port_hud_queue_character(s_widget_geometry *geometry, long font, unsigned long character,
    const real_rectangle2d *texels, const real_rectangle2d *position, float scale);
D3DTexture *port_hd_place_glyph(long font, unsigned long character, float pixels_x, float pixels_y,
    bool pixel_grid, real_rectangle2d *position, const real_rectangle2d *texels, real_rectangle2d *hd_uv);
// A glyph at ppem_x by ppem_y pixels per em, its pen `phase` quarters of a pixel right of a whole pixel.
D3DTexture *port_ui_hd_text_glyph(e_port_hd_font_family family, float ppem_x, float ppem_y, int phase,
    unsigned int codepoint, s_port_ui_hd_glyph *out_glyph, real_rectangle2d *uv);
// The size in atlas texels of `uv`, a piece of the HD glyph atlas.
void port_ui_hd_atlas_texels(const real_rectangle2d *uv, float *width, float *height);
// A keyboard and mouse prompt keycap (keycap.h) drawn whole at width x height pixels, from the HD glyph atlas.
D3DTexture *port_ui_hd_keycap_glyph(unsigned int character, unsigned int width, unsigned int height, real_rectangle2d *uv);

#endif
