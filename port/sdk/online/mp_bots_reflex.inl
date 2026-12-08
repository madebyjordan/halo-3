// Reaction times and ping. (Part of mp_bots.cpp, which includes this file. It is not compiled on its own.)
//
// Nobody does anything the instant it becomes possible. Something happens, the eye takes it in, the hand answers a
// moment later, and that moment is not the same twice: most answers come at about a person's usual speed, a few
// quicker, and now and then one is much slower (they were looking at the tracker, or thinking about the flag). And
// every player in an online match plays a little behind the host: what they see is a few hundredths of a second
// old and their button press takes as long again to arrive. Bots run on the host and had neither: a fixed reaction
// to a new face (the same every time for every bot of a tier) and nothing at all between a button prompt showing and
// the press, so a bot took a weapon, climbed into a seat or boarded someone's vehicle on the very tick the game
// allowed it, which no player can do.
//
// Here each bot has:
//   its own speed   a usual reaction time that belongs to its name (the same person every match), set around the
//                   middle of what people measure: about 270 ms on Human Benchmark's click test, which counts a
//                   screen's and a mouse's delay too; better players a little quicker, nobody quicker than people.
//   variation       each reaction drawn afresh around that: spread like people's (skewed, with a long slow tail).
//   a ping          a round trip drawn for the match from what online players have (about 30 to 120 ms), added to
//                   every reaction (it sees the thing late by half and its press arrives late by half) and to how
//                   old its read of a moving target is.
//
// What waits on it: turning on someone newly seen, turning toward a hit from someone unseen, getting away from a
// grenade, a melee on someone come close, every press of the action button for a prompt (a weapon or equipment to
// take, the flag, the bomb or the ball, a seat, a vehicle to board or turn over), and reloading or changing weapon
// when the gun runs dry. `--ab 4194304` turns it off for odd-numbered bots (then every figure is what it was).

static const int k_bot_ab_reflex = 4194304; // (listed with the other experiments above)

enum e_bot_react {
    _bot_react_sight = 0, // someone new in view
    _bot_react_hurt,      // hit from out of view: the red wedge on the screen
    _bot_react_hazard,    // a grenade landing close
    _bot_react_melee,     // someone inside arm's reach (already closing on them: half expected)
    _bot_react_prompt,    // the action prompt for something it came for
    _bot_react_board,     // the prompt to board someone's vehicle going past
    _bot_react_empty,     // the gun has run dry
    k_bot_react_kinds
};

// Each kind as a share of the bot's usual time, and what is added for reading it (a prompt has to be read).
static const float k_bot_react_scale[k_bot_react_kinds] = { 1.00f, 1.00f, 1.00f, 0.55f, 1.00f, 1.15f, 0.80f };
static const float k_bot_react_add_ms[k_bot_react_kinds] = { 0.0f, 0.0f, 0.0f, 0.0f, 100.0f, 120.0f, 0.0f };

// A bot's usual time by tier, before its own difference (weakest first).
static const float k_bot_react_tier_ms[4] = { 275.0f, 262.0f, 250.0f, 238.0f };

static bool bot_reflex_on(long abs)
{
    return !bot_ab_off(abs, k_bot_ab_reflex);
}

// Its own reaction time, spread and ping: worked out with its character (bot_char_ensure).
static void bot_reflex_init(s_bot_character &c)
{
    // (Up to 40 ms either side of its tier by name, mostly less; a little quicker for an able one.)
    c.react_offset_ms = 40.0f * bot_char_spread(c.seed, 20) - 12.0f * c.ability;
    c.react_sigma = 0.15f + 0.10f * bot_char_hash(c.seed, 21);
    // (A round trip for this match: 30 to 120 ms, most of them under 70.)
    float u = bot_rand_float();
    c.ping_ms = 30.0f + 90.0f * u * u;
}

static float bot_reflex_usual_ms(const s_bot_character &c, int tier)
{
    if (tier < 0) tier = 0;
    if (tier > 3) tier = 3;
    float ms = k_bot_react_tier_ms[tier] + c.react_offset_ms;
    return ms < 195.0f ? 195.0f : (ms > 330.0f ? 330.0f : ms);
}

// How many ticks this reaction takes. `old_ticks` is what it was before (and still is with the experiment off).
static long bot_react_ticks(long abs, int tier, int kind, long old_ticks, long now_tick)
{
    if (!bot_reflex_on(abs) || kind < 0 || kind >= k_bot_react_kinds)
        return old_ticks;
    const s_bot_character &c = g_char[abs & 15];
    float usual = bot_reflex_usual_ms(c, tier);
    float sigma = c.set ? c.react_sigma : 0.2f;
    // Skewed like people's: a log-normal around its usual time (a sum of four draws stands in for the bell)...
    float n = (bot_rand_float() + bot_rand_float() + bot_rand_float() + bot_rand_float() - 2.0f) * 1.7320508f;
    float ms = usual * expf(sigma * n);
    if (ms < usual * 0.70f) ms = usual * 0.70f;
    if (ms > usual * 2.2f) ms = usual * 2.2f;
    // ... and the odd one well behind, its mind on something else.
    if (bot_rand_float() < 0.06f)
        ms += 120.0f + 260.0f * bot_rand_float();
    ms = ms * k_bot_react_scale[kind] + k_bot_react_add_ms[kind];
    ms += c.set ? c.ping_ms : 60.0f;
    long ticks = (long)(ms * 0.03f + 0.5f); // 30 ticks a second
    if (ticks < 1)
        ticks = 1;
    // (Simulation log: a reaction. a: what to, b: how long, in ticks.)
    tele_event(now_tick, abs, "react", kind, ticks);
    return ticks;
}

// Ticks the ping adds to how old its read of a moving target is (half the round trip).
static int bot_reflex_lag_ticks(long abs)
{
    if (!bot_reflex_on(abs))
        return 0;
    const s_bot_character &c = g_char[abs & 15];
    return c.set ? (int)(c.ping_ms * 0.5f * 0.03f + 0.5f) : 1;
}

// The action prompt: true once what is in reach now has been in reach for a reaction time. Called every tick
// with what the game says is in reach (`key` NONE: nothing). A prompt that drops out for a moment (a step back and
// forth at the edge of reach) is the same prompt; one gone for a third of a second is new when it comes back.
static bool bot_prompt_ready(long abs, int tier, s_bot_prompt &p, long key, int kind, long now_tick)
{
    if (!bot_reflex_on(abs))
        return true;
    if (key == NONE)
        return false;
    if (key != p.key || now_tick - p.seen_tick > 10) {
        p.key = key;
        p.ready_tick = now_tick + bot_react_ticks(abs, tier, kind, 0, now_tick);
    }
    p.seen_tick = now_tick;
    return now_tick >= p.ready_tick;
}
