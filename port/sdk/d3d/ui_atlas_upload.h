#ifndef PORT_UI_ATLAS_UPLOAD_H
#define PORT_UI_ATLAS_UPLOAD_H

#include "ui_atlas.h"
#include <stdint.h>

// The GPU retains completed shelves. Keep only pending masks, in draw order.
// A generation can contain at most one tile per cache entry and one byte per texel.
struct s_ui_atlas_upload {
    struct tile {
        uint16_t x, y, width, height;
        uint32_t rgb, offset;
    } tiles[PORT_UI_ATLAS_ENTRIES];
    static constexpr uint32_t capacity = PORT_UI_ATLAS_SIZE * PORT_UI_ATLAS_SIZE;
    uint8_t *masks;
    uint32_t first, count, used;

    void reset() { first = count = used = 0; }

    bool append(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t rgb, const uint8_t *src)
    {
        if (!masks || !src || !w || !h || x >= PORT_UI_ATLAS_SIZE || y >= PORT_UI_ATLAS_SIZE ||
            w > PORT_UI_ATLAS_SIZE - x || h > PORT_UI_ATLAS_SIZE - y)
            return false;
        // Earlier draws have flushed their copies before the packing cursor wraps.
        if (!x && !y)
            reset();
        if (count == PORT_UI_ATLAS_ENTRIES || w * h > capacity - used)
            return false;
        tiles[count++] = {(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h, rgb & 0xffffffu, used};
        __builtin_memcpy(masks + used, src, w * h);
        used += w * h;
        return true;
    }

    // Merge neighbouring tiles, even when key prompts and text have different colours.
    uint32_t shelf_end(uint32_t &width, uint32_t &height) const
    {
        const tile &start = tiles[first];
        width = start.width;
        height = start.height;
        uint32_t end = first + 1;
        while (end < count && tiles[end].y == start.y && tiles[end].x == start.x + width) {
            width += tiles[end].width;
            if (tiles[end].height > height)
                height = tiles[end].height;
            ++end;
        }
        return end;
    }

    // Expand straight into the mapped upload ring. Never read back write-combined memory.
    void expand(uint32_t *dst, uint32_t pitch, uint32_t height, uint32_t end) const
    {
        for (uint32_t y = 0; y < height; ++y) {
            uint32_t *row = dst + y * pitch;
            for (uint32_t i = first; i < end; ++i) {
                const tile &t = tiles[i];
                if (y < t.height) {
                    const uint8_t *src = masks + t.offset + y * t.width;
                    for (uint32_t x = 0; x < t.width; ++x)
                        row[x] = t.rgb | ((uint32_t)src[x] << 24);
                } else {
                    __builtin_memset(row, 0, t.width * sizeof(*row));
                }
                row += t.width;
            }
        }
    }
};

#endif
