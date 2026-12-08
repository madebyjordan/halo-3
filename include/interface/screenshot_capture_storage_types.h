#ifndef INTERFACE_SCREENSHOT_CAPTURE_STORAGE_TYPES_H
#define INTERFACE_SCREENSHOT_CAPTURE_STORAGE_TYPES_H

#include "memory/data_types.h"
#include "multithreading/synchronized_value.h"

struct s_screenshot_capture_storage
{
    __forceinline s_screenshot_capture_storage() {}
    __forceinline ~s_screenshot_capture_storage() {}

    long *slot;
    void *buffer;
    long texture_size;
    long slot_size;
    long aligned_texture_size;
    char *scratch_buffer;
    unsigned long scratch_size;
    void *secondary_buffer;
    long secondary_size;
    unsigned long data_size;
    bool valid;
    short row;
    short column;
    unsigned short width;
    short height;
    short rows_per_block;
    // TU2 (12070): filled by the screenshot capture (main_screenshot_start_capture) and written into the screenshot
    // file as the new 'scnc' chunk (saved_film_encode_screenshot_header).
    char camera_data[0x158];
    c_synchronized_long lock;
};

#endif // INTERFACE_SCREENSHOT_CAPTURE_STORAGE_TYPES_H
