// Shared native glyph and key prompt atlas for menu, HUD and Guide draws.
// The renderer owns the GPU image. This unit packs and rasterizes misses only.
#include <xtl.h>
#include <xgraphics.h>
#include <string.h>
#include <math.h>
#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "runtime/hd_font.h"
#include "input/keycap.h"
#include "d3d/ui_atlas.h"
#include "hd_text_atlas.h"

extern "C" void port_write_error(const char *text);

namespace {

const int k_hd_atlas_width = PORT_UI_ATLAS_SIZE;
const int k_hd_atlas_height = PORT_UI_ATLAS_SIZE;
const int k_hd_atlas_entries = PORT_UI_ATLAS_ENTRIES;
const int k_hd_max_pixel_height = 192;
const int k_keycap_max_width = 1023;

static float clamp(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

struct s_hd_atlas_glyph
{
    uint64_t key;
    s_port_hd_glyph glyph;
    int x, y;
    bool missing;
};

struct s_hd_atlas
{
    IDirect3DTexture9 header;
    IDirect3DTexture9 *texture;
    int x, y, row_height;
    bool full;
    bool reported_failure;
    unsigned long failed_at; // GetTickCount of the last failed allocation; 0 when none
    s_hd_atlas_glyph entries[k_hd_atlas_entries];
};

static s_hd_atlas g_hd_atlas;

const unsigned long k_hd_atlas_retry_milliseconds = 10000;

// The HD atlas holds coverage the way the game's own glyph cache does (_bitmap_format_a4r4g4b4_font, every channel
// GPUSIGN_GAMMA): fetching degammas it, so text blends into the gamma render target as the game's own text does.
const D3DFORMAT k_hd_atlas_format = (D3DFORMAT)(D3DFMT_A8R8G8B8 | 0x1fe00);

static bool prepare_hd_atlas(s_hd_atlas &atlas)
{
    if (atlas.failed_at && GetTickCount() - atlas.failed_at < k_hd_atlas_retry_milliseconds)
        return false;
    // Existing draws still bind a texture header for dimensions, filtering and gamma.
    // There are no guest texels to allocate, lock, tile, or convert.
    if (!atlas.texture) {
        XGSetTextureHeader(k_hd_atlas_width, k_hd_atlas_height, 1, 0, k_hd_atlas_format,
            D3DPOOL_MANAGED, 0, XGHEADER_CONTIGUOUS_MIP_OFFSET, 0, &atlas.header, NULL, NULL);
        atlas.texture = &atlas.header;
    }
    const int state = port_ui_atlas_prepare(atlas.texture);
    if (state == PORT_UI_ATLAS_UNAVAILABLE) {
        atlas.failed_at = GetTickCount();
        if (!atlas.reported_failure) {
            atlas.reported_failure = true;
            port_write_error("port: font atlas unavailable, using original glyphs\n");
        }
        return false;
    }
    atlas.failed_at = 0;
    if (state == PORT_UI_ATLAS_CREATED || atlas.full) {
        atlas.x = atlas.y = atlas.row_height = 0;
        atlas.full = false;
        memset(atlas.entries, 0, sizeof(atlas.entries));
    }
    return true;
}

// The cache entry for `key`: *found says it already holds the key, otherwise it is a free entry to fill. NULL when
// the atlas is full.
static s_hd_atlas_glyph *hd_atlas_entry(s_hd_atlas &atlas, uint64_t key, bool *found)
{
    const uint32_t start = (uint32_t)((key * 0x9e3779b97f4a7c15ull) >> 40);
    s_hd_atlas_glyph *entry = NULL;
    *found = false;
    for (uint32_t i = 0; i < k_hd_atlas_entries; i++) {
        s_hd_atlas_glyph &candidate = atlas.entries[(start + i) % k_hd_atlas_entries];
        if (candidate.key == key) {
            *found = true;
            return &candidate;
        }
        if (candidate.key == 0) {
            entry = &candidate;
            break;
        }
    }
    if (!entry)
        atlas.full = true;
    return atlas.full ? NULL : entry;
}

// The render queue snapshots this linear tile before the next glyph reuses the scratch space.
static uint8_t *hd_atlas_place(s_hd_atlas &atlas, int width, int height, int *x, int *y)
{
    static uint8_t tile[(k_keycap_max_width + 2) * (k_hd_max_pixel_height + 2)];
    if (width > k_hd_atlas_width || height > k_hd_atlas_height ||
        (unsigned)(width * height) > sizeof(tile) / sizeof(tile[0]))
        return NULL;
    if (atlas.x + width > k_hd_atlas_width) {
        atlas.x = 0;
        atlas.y += atlas.row_height;
        atlas.row_height = 0;
    }
    if (atlas.y + height > k_hd_atlas_height) {
        // Keep cached entries valid until this frame finishes.
        atlas.full = true;
        return NULL;
    }
    *x = atlas.x;
    *y = atlas.y;
    atlas.x += width;
    if (height > atlas.row_height)
        atlas.row_height = height;
    return tile;
}

// A text glyph's key: its family, codepoint, size in 64ths of a pixel per em and pen phase.
static uint64_t hd_glyph_key(e_port_hd_font_family family, uint32_t ppem_x64, uint32_t ppem_y64, uint32_t phase,
    uint32_t codepoint)
{
    return (uint64_t)(family + 1) << 56 | (uint64_t)phase << 48 | (uint64_t)ppem_x64 << 32 | (uint64_t)ppem_y64 << 16 |
        codepoint;
}

static const s_hd_atlas_glyph *hd_atlas_glyph(s_hd_atlas &atlas, e_port_hd_font_family family,
    uint32_t ppem_x64, uint32_t ppem_y64, uint32_t phase, uint32_t codepoint)
{
    // Sizes up to 192 pixels per em and BMP codepoints.
    const uint64_t key = hd_glyph_key(family, ppem_x64, ppem_y64, phase, codepoint);
    bool found;
    s_hd_atlas_glyph *entry = hd_atlas_entry(atlas, key, &found);
    if (!entry || found)
        return entry && !entry->missing ? entry : NULL;

    static uint8_t coverage[4 * k_hd_max_pixel_height * k_hd_max_pixel_height];
    s_port_hd_glyph glyph;
    if (!port_hd_font_render(family, ppem_x64 / 64.0f, ppem_y64 / 64.0f, (float)phase / k_port_hd_pen_phases,
            codepoint, &glyph, coverage, sizeof(coverage))) {
        entry->key = key;
        entry->missing = true;
        return NULL;
    }
    if (glyph.width > 0 && glyph.height > 0) {
        const int width = glyph.width + 2, height = glyph.height + 2;
        int tile_x, tile_y;
        uint8_t *dest = hd_atlas_place(atlas, width, height, &tile_x, &tile_y);
        if (!dest)
            return NULL;
        memset(dest, 0, width);
        for (int y = 0; y < glyph.height; ++y) {
            uint8_t *row = dest + (y + 1) * width;
            row[0] = row[width - 1] = 0;
            memcpy(row + 1, coverage + y * glyph.width, glyph.width);
        }
        memset(dest + (height - 1) * width, 0, width);
        port_ui_atlas_write(tile_x, tile_y, width, height, 0x00ffffffu, dest);
        entry->x = tile_x + 1;
        entry->y = tile_y + 1;
    }
    entry->key = key;
    entry->glyph = glyph;
    return entry;
}

// A keyboard and mouse prompt (keycap.h) at an exact pixel size: port/tools/keycaps/generate_keycap.py's design drawn
// at the screen's resolution, a frame in the menus' blue over a faint fill of it with the key's name in capitals in
// Conduit (ODST Reloaded's keys, in Halo 3's colour).
const int k_keycap_max_legend = 16;
// Halo 3's menu blue: it shows as the menu items' (147, 175, 211) on screen, through the text's tint (measured on a
// 1280x720 frame). generate_keycap.py's COLOR is the nearest the baked fallback's 4-bit channels hold.
const float k_keycap_color[3] = { 0xa3 / 255.0f, 0xc3 / 255.0f, 0xdc / 255.0f };
const float k_keycap_cap_height = 0.5f;    // of the key's height (14 of 28)
const float k_keycap_frame = 0.025f;       // of the key's height, at least a pixel
const float k_keycap_fill_opacity = 0.2f;
const float k_conduit_cap_height = 0.849f; // of an em (halo3.otf's OS/2 cap height)

static unsigned int keycap_legend_character(char c)
{
    return (unsigned char)(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
}

// The coverage of a legend glyph whose pen is at `pen` pixels, and its left edge's whole pixel.
static bool keycap_legend_glyph(float ppem, float pen, unsigned int character, s_port_hd_glyph *glyph, int *left,
    uint8_t *coverage, uint32_t capacity)
{
    const float whole = floorf(pen);
    const int phase = (int)((pen - whole) * k_port_hd_pen_phases + 0.5f);
    if (!port_hd_font_render(PORT_HD_FONT_CONDUIT, ppem, ppem, (float)phase / k_port_hd_pen_phases, character, glyph,
            coverage, capacity))
        return false;
    *left = (int)whole + glyph->bearing_x;
    return glyph->width > 0 && glyph->height > 0;
}

static const s_hd_atlas_glyph *hd_atlas_keycap(s_hd_atlas &atlas, unsigned int character, int width, int height)
{
    const char *label = port_keycap_label(character);
    if (!label || width <= 0 || width > k_keycap_max_width || height <= 0 || height > k_hd_max_pixel_height)
        return NULL;
    // Text glyph keys keep their family, from 1, in the top byte. Every color of a key looks the same.
    const uint64_t key = 0xffull << 56 | ((uint64_t)height << 20) | ((uint64_t)width << 10) |
        ((character - k_keycap_first) % k_keycap_stride);
    bool found;
    s_hd_atlas_glyph *entry = hd_atlas_entry(atlas, key, &found);
    if (!entry || found)
        return entry;

    // The legend spaced as the menus' text is, its ink centered on the key and its cap height centered on the key.
    static uint8_t legend[k_keycap_max_width * k_hd_max_pixel_height];
    static uint8_t coverage[4 * k_hd_max_pixel_height * k_hd_max_pixel_height];
    memset(legend, 0, (size_t)width * height);
    const float cap = height * k_keycap_cap_height;
    const float ppem = cap / k_conduit_cap_height;
    float pens[k_keycap_max_legend];
    int count = 0, left = width, right = 0;
    float pen = 0.0f;
    for (const char *c = label; *c && count < k_keycap_max_legend; c++, count++) {
        const unsigned int code = keycap_legend_character(*c);
        if (count > 0)
            pen += port_hd_font_kerning(PORT_HD_FONT_CONDUIT, keycap_legend_character(c[-1]), code) * ppem;
        pens[count] = pen;
        float advance = 0.0f;
        port_hd_font_advance(PORT_HD_FONT_CONDUIT, code, &advance);
        pen += (advance + k_port_hd_conduit_tracking) * ppem;
        s_port_hd_glyph glyph;
        int x;
        if (keycap_legend_glyph(ppem, pens[count], code, &glyph, &x, coverage, sizeof(coverage))) {
            left = MIN(left, x);
            right = MAX(right, x + glyph.width);
        }
    }
    // Whole pixels, so each glyph keeps the phase it was measured at.
    const int origin = (width - (right - left)) / 2 - left;
    const int baseline = (int)((height + cap) * 0.5f + 0.5f);
    for (int i = 0; i < count && left < right; i++) {
        s_port_hd_glyph glyph;
        int x;
        if (!keycap_legend_glyph(ppem, pens[i], keycap_legend_character(label[i]), &glyph, &x, coverage, sizeof(coverage)))
            continue;
        for (int y = 0; y < glyph.height; y++) {
            const int ty = baseline - glyph.bearing_y + y;
            for (int gx = 0; gx < glyph.width && ty >= 0 && ty < height; gx++) {
                const int tx = origin + x + gx;
                if (tx >= 0 && tx < width)
                    legend[ty * width + tx] = MAX(legend[ty * width + tx], coverage[y * glyph.width + gx]);
            }
        }
    }

    int tile_x, tile_y;
    uint8_t *dest = hd_atlas_place(atlas, width + 2, height + 2, &tile_x, &tile_y);
    if (!dest)
        return NULL;
    const float frame = MAX(1.0f, height * k_keycap_frame);
    const uint32_t color = (uint32_t)(k_keycap_color[0] * 255.0f + 0.5f) << 16 |
        (uint32_t)(k_keycap_color[1] * 255.0f + 0.5f) << 8 | (uint32_t)(k_keycap_color[2] * 255.0f + 0.5f);
    for (int y = 0; y < height + 2; y++)
        for (int x = 0; x < width + 2; x++) {
            float alpha = 0.0f;
            if (x > 0 && x <= width && y > 0 && y <= height) {
                // The share of the texel inside the frame, then the frame over the fill under the legend.
                const float fill_x = MIN(x - frame, width - frame - (x - 1));
                const float fill_y = MIN(y - frame, height - frame - (y - 1));
                const float fill = clamp(fill_x, 0.0f, 1.0f) * clamp(fill_y, 0.0f, 1.0f);
                const float ink = legend[(y - 1) * width + x - 1] / 255.0f;
                alpha = ink + (1.0f - ink) * (1.0f - fill + fill * k_keycap_fill_opacity);
            }
            // The transparent border keeps the key's color, so filtering never darkens its edge.
            dest[y * (width + 2) + x] = (uint8_t)(alpha * 255.0f + 0.5f);
        }
    port_ui_atlas_write(tile_x, tile_y, width + 2, height + 2, color, dest);
    entry->key = key;
    entry->x = tile_x + 1;
    entry->y = tile_y + 1;
    entry->glyph.width = width;
    entry->glyph.height = height;
    return entry;
}

} // namespace

bool port_ui_hd_text_prepare_atlas()
{
    return port_hd_font_available() && prepare_hd_atlas(g_hd_atlas);
}

D3DTexture *port_ui_hd_text_glyph(e_port_hd_font_family family, float ppem_x, float ppem_y, int phase,
    unsigned int codepoint, s_port_ui_hd_glyph *out_glyph, real_rectangle2d *uv)
{
    const uint32_t ppem_x64 = (uint32_t)(ppem_x * 64.0f + 0.5f), ppem_y64 = (uint32_t)(ppem_y * 64.0f + 0.5f);
    if (!g_hd_atlas.texture || !ppem_x64 || !ppem_y64 || ppem_x64 > k_hd_max_pixel_height * 64 ||
        ppem_y64 > k_hd_max_pixel_height * 64 || codepoint > 0xffffu || phase < 0 || phase >= k_port_hd_pen_phases)
        return NULL;
    const s_hd_atlas_glyph *entry = hd_atlas_glyph(g_hd_atlas, family, ppem_x64, ppem_y64, (uint32_t)phase,
        codepoint);
    if (!entry || !entry->glyph.width || !entry->glyph.height)
        return NULL;

    out_glyph->width = entry->glyph.width;
    out_glyph->height = entry->glyph.height;
    out_glyph->bearing_x = entry->glyph.bearing_x;
    out_glyph->bearing_y = entry->glyph.bearing_y;
    uv->x0 = (float)entry->x / k_hd_atlas_width;
    uv->x1 = (float)(entry->x + entry->glyph.width) / k_hd_atlas_width;
    uv->y0 = (float)entry->y / k_hd_atlas_height;
    uv->y1 = (float)(entry->y + entry->glyph.height) / k_hd_atlas_height;
    return g_hd_atlas.texture;
}

void port_ui_hd_atlas_texels(const real_rectangle2d *uv, float *width, float *height)
{
    *width = (uv->x1 - uv->x0) * k_hd_atlas_width;
    *height = (uv->y1 - uv->y0) * k_hd_atlas_height;
}

D3DTexture *port_ui_hd_keycap_glyph(unsigned int character, unsigned int width, unsigned int height, real_rectangle2d *uv)
{
    if (!g_hd_atlas.texture)
        return NULL;
    const s_hd_atlas_glyph *entry = hd_atlas_keycap(g_hd_atlas, character, (int)width, (int)height);
    if (!entry)
        return NULL;
    uv->x0 = (float)entry->x / k_hd_atlas_width;
    uv->x1 = (float)(entry->x + entry->glyph.width) / k_hd_atlas_width;
    uv->y0 = (float)entry->y / k_hd_atlas_height;
    uv->y1 = (float)(entry->y + entry->glyph.height) / k_hd_atlas_height;
    return g_hd_atlas.texture;
}
