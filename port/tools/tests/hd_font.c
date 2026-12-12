// Standalone C23 test. Use the embedded faces to compare cached spacing with
// direct font queries, including after other pairs have reused cache slots.
#include "../../sdk/runtime/hd_font.c"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main(void)
{
    CHECK(port_hd_font_available());
    const char *sample = "AVATAR To Wa Yo fi 0123";
    for (int pass = 0; pass < 2; ++pass) {
        for (unsigned i = 0; i < PORT_HD_FONT_FAMILY_COUNT; ++i) {
            const e_port_hd_font_family family = (e_port_hd_font_family)i;
            float units;
            const stbtt_fontinfo *face = face_of(family, &units);
            CHECK(face);
            for (const char *p = sample; *p; ++p) {
                const float size = pass ? 37.0f : 16.0f;
                float advance, expected;
                s_port_hd_glyph metrics, bitmap;
                uint8_t pixels[128 * 128];
                CHECK(port_hd_font_measure(family, *p, size, &metrics, &advance));
                CHECK(port_hd_font_advance(family, *p, &expected) && advance == expected);
                CHECK(port_hd_font_render(family, size, size, 0, *p, &bitmap, pixels, sizeof(pixels)));
                CHECK(metrics.width == bitmap.width && metrics.height == bitmap.height);
                CHECK(metrics.bearing_x == bitmap.bearing_x && metrics.bearing_y == bitmap.bearing_y);
                if (p[1]) {
                    const float kern = stbtt_GetCodepointKernAdvance(face, *p, p[1]) * units;
                    CHECK(port_hd_font_kerning(family, *p, p[1]) == kern);
                    CHECK(port_hd_font_kerning(family, *p, p[1]) == kern);
                }
            }
            float advance;
            s_port_hd_glyph missing;
            CHECK(!port_hd_font_measure(family, 0xffff, 32, &missing, &advance));
            CHECK(!port_hd_font_measure(family, 'A', 0, &missing, &advance));
        }
    }
    return 0;
}
