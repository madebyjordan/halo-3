#ifndef INTERFACE_CONTROLLER_SIGNIN_CACHE_H
#define INTERFACE_CONTROLLER_SIGNIN_CACHE_H

#include <stddef.h>

// TU2 (12070): one entry per controller, filled from the playlist the player last played (its hopper statistics, the
// playlist's leaderboard skill and the network configuration). TU0 (11855) kept 0x10 bytes: the campaign player class,
// the global rank and grade, and the valid flag.
struct s_controller_signin_cache_entry {
    unsigned short hopper_identifier;
    long hopper_rank_index;        // the hopper's image index: its slot in c_player_profile_interface's hopper_ranks
    long hopper_rank;
    long hopper_grade;
    long highest_skill;
    long games_completed;
    long hopper_experience;
    long player_class;             // 0..4: the spartan milestone (basic training, graduate, spartan, officer)
    bool valid;
};
extern "C" s_controller_signin_cache_entry g_controller_signin_cache[4];

typedef char s_controller_signin_cache_entry_rank_check[(offsetof(s_controller_signin_cache_entry, hopper_rank) == 8) ? 1 : -1];
typedef char s_controller_signin_cache_entry_class_check[(offsetof(s_controller_signin_cache_entry, player_class) == 0x1c) ? 1 : -1];
typedef char s_controller_signin_cache_entry_valid_check[(offsetof(s_controller_signin_cache_entry, valid) == 0x20) ? 1 : -1];
typedef char s_controller_signin_cache_entry_size_check[(sizeof(s_controller_signin_cache_entry) == 0x24) ? 1 : -1];

#endif // INTERFACE_CONTROLLER_SIGNIN_CACHE_H
