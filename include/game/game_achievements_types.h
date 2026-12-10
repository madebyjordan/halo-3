#ifndef GAME_GAME_ACHIEVEMENTS_TYPES_H
#define GAME_GAME_ACHIEVEMENTS_TYPES_H

enum e_achievement
{
    _achievement_none = -1,

    _achievement_landfall = 0,
    _achievement_holdout,
    _achievement_the_road,
    _achievement_assault,
    _achievement_cleansing,
    _achievement_refuge,
    _achievement_last_stand,
    _achievement_the_key,
    _achievement_return,
    _achievement_campaign_complete_normal,
    _achievement_campaign_complete_heroic,
    _achievement_campaign_complete_legendary,
    _achievement_marathon_man,
    _achievement_guerilla,
    _achievement_demon,
    _achievement_cavalier,
    _achievement_askar,
    _achievement_exterminator,
    _achievement_ranger,
    _achievement_vanguard,
    _achievement_orpheus,
    _achievement_reclaimer,
    _achievement_iron,
    _achievement_black_eye,
    _achievement_tough_luck,
    _achievement_catch,
    _achievement_fog,
    _achievement_famine,
    _achievement_thunderstorm,
    _achievement_tilt,
    _achievement_mythic,
    _achievement_graduate,
    _achievement_unsc_spartan,
    _achievement_spartan_officer,
    _achievement_two_for_one,
    _achievement_mvp,
    // 36..48 named by k_online_achievement_ids (ids 0x24 0x25 0x2a 0x2b 0x2c 0x2d 0x26 0x35 0x2e 0x23 0x30 0x28 0x31)
    _achievement_triple_kill,
    _achievement_overkill,
    _achievement_killing_frenzy,
    _achievement_steppin_razor,
    _achievement_mongoose_mowdown,
    _achievement_up_close_and_personal,
    _achievement_lee_r_wilson_memorial,
    _achievement_maybe_next_time_buddy,
    _achievement_fear_the_pink_mist,
    _achievement_too_close_to_the_sun,
    _achievement_headshot_honcho,
    _achievement_we_re_in_for_some_chop,
    _achievement_used_car_salesman,

    // TU2 (12070): the map pack and Vidmaster achievements (online ids 0x3f..0x5c). Names from the title's
    // achievement table; no script name refers to them (k_achievement_name_ids holds -1).
    _achievement_vidmaster_annual,
    _achievement_double_double,
    _achievement_alas_poor_yorick,
    _achievement_came_from_behind,
    _achievement_defend_this,
    _achievement_flag_dropped,
    _achievement_road_rage,
    _achievement_look_both_ways,
    _achievement_hammer_time,
    _achievement_pull,
    _achievement_blades_of_fury,
    _achievement_ghost_patrol,
    _achievement_post_mortem,
    _achievement_get_the_horns,
    _achievement_awww_too_bad,
    _achievement_killtacular,
    _achievement_have_fun_respawning,
    _achievement_save_this_film,
    _achievement_delicious_brains,
    _achievement_zombie_repeller,
    _achievement_tank_dropper,
    _achievement_assembly_skull,
    _achievement_citadel_skull,
    _achievement_heretic_skull,
    _achievement_longshore_skull,
    _achievement_orbital_skull,
    _achievement_sandbox_skull,
    _achievement_vidmaster_brainpan,
    _achievement_vidmaster_lightswitch,
    _achievement_vidmaster_7_on_7,

    k_number_of_achievements
};

typedef char game_achievements_count_check[(k_number_of_achievements == 79) ? 1 : -1];

// String identifiers indexed by e_achievement.
extern "C" const long k_achievement_name_ids[k_number_of_achievements];

#endif // GAME_GAME_ACHIEVEMENTS_TYPES_H
