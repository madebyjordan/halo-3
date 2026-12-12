#ifndef PORT_UI_ATLAS_H
#define PORT_UI_ATLAS_H

#include "../runtime/port_abi.h"

enum { PORT_UI_ATLAS_SIZE = 2048, PORT_UI_ATLAS_ENTRIES = 8192 };
enum { PORT_UI_ATLAS_UNAVAILABLE, PORT_UI_ATLAS_CREATED, PORT_UI_ATLAS_READY };

#ifdef __cplusplus
extern "C" {
#endif

// The game uses a texture header for draw state only. The renderer owns the pixels.
// A newly created image invalidates the caller's cached glyph positions.
int PORT_MS_ABI port_ui_atlas_prepare(const void *key);
// One RGB colour and a tightly packed coverage mask, including the transparent border.
// Tiles arrive left to right on shelves. A tile at (0,0) starts a new atlas generation.
void PORT_MS_ABI port_ui_atlas_write(unsigned x, unsigned y, unsigned width, unsigned height,
                                     unsigned rgb, const unsigned char *coverage);

#ifdef __cplusplus
}
#endif
#endif
