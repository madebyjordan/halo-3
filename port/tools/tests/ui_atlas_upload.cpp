// Standalone CPU test. No game files or graphics device required.
#include "../../sdk/d3d/ui_atlas_upload.h"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main()
{
    static s_ui_atlas_upload upload = {};
    uint8_t masks[16];
    upload.masks = masks;
    uint8_t text[] = {0, 255, 128, 1};
    const uint8_t key[] = {0, 127, 255};
    CHECK(!upload.append(PORT_UI_ATLAS_SIZE - 1, 0, 2, 2, 0, text));
    CHECK(upload.append(0, 0, 2, 2, 0xffffff, text));
    text[1] = 0; // the caller immediately reuses its scratch buffer
    CHECK(upload.append(2, 0, 3, 1, 0xa3c3dc, key));
    CHECK(upload.append(0, 2, 3, 1, 0xffffff, key));
    CHECK(upload.used == 10);

    uint32_t width, height;
    const uint32_t end = upload.shelf_end(width, height);
    CHECK(end == 2 && width == 5 && height == 2);
    const uint32_t pitches[] = {5u, 64u};
    for (uint32_t pitch : pitches) {
        uint32_t pixels[128];
        for (auto &pixel : pixels)
            pixel = 0xdeadbeef;
        upload.expand(pixels, pitch, height, end);
        CHECK(pixels[0] == 0x00ffffff && pixels[1] == 0xffffffff);
        CHECK(pixels[2] == 0x00a3c3dc && pixels[3] == 0x7fa3c3dc && pixels[4] == 0xffa3c3dc);
        CHECK(pixels[pitch] == 0x80ffffff && pixels[pitch + 1] == 0x01ffffff);
        CHECK(!pixels[pitch + 2] && !pixels[pitch + 3] && !pixels[pitch + 4]);
        CHECK(pixels[pitch + 5] == 0xdeadbeef);
        if (pitch > width)
            CHECK(pixels[width] == 0xdeadbeef);
    }
    upload.first = end;
    CHECK(upload.shelf_end(width, height) == 3 && width == 3 && height == 1);
    uint32_t second[3];
    upload.expand(second, 3, height, 3);
    CHECK(second[1] == 0x7fffffff);
    CHECK(upload.append(0, 0, 3, 1, 0xffffff, key));
    CHECK(!upload.first && upload.count == 1 && upload.used == 3);
    upload.used = upload.capacity - 1;
    CHECK(!upload.append(3, 0, 3, 1, 0, key));
    upload.reset();
    CHECK(!upload.first && !upload.count && !upload.used);
    return 0;
}
