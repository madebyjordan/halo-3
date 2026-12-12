#ifndef CACHE_CACHE_FILE_MODS_H
#define CACHE_CACHE_FILE_MODS_H

#if !defined(_XBOX) || defined(__clang__)
#include "cache/cache_file_header.h"

extern "C" int __cdecl port_config_modded_maps(void);

// An unsigned header can supply its own digest. Bound the page-rounded read and the
// six allocation ranges before scenario_tags_load hashes or protects any tag memory.
static inline bool cache_file_mod_layout_valid(const s_cache_file_header &header)
{
    const long bytes = header.total_tags_size;
    if (bytes < 0 || (bytes & 0xfff) != 0)
        return false;
    if (bytes != 0)
    {
        // tags_offset is virtual. cached_map_file_read_header adds the section's signed delta.
        const long long offset = (long long)header.map_file_offsets[2] + header.tags_offset;
        if (header.map_file_offsets[2] == -1 || offset < (long long)sizeof(header) ||
            offset + bytes > header.file_size)
            return false;
    }

    long remaining = bytes;
    for (int i = 0; i < 6; ++i)
    {
        const cache_file_allocation_range &range = header.ranges[i];
        if (range.size < 0 || range.size > remaining)
            return false;
        if (range.size && (unsigned long)range.start != header.tag_memory_base + (bytes - remaining))
            return false;
        remaining -= range.size;
    }
    return remaining == 0;
}
#endif

#endif
