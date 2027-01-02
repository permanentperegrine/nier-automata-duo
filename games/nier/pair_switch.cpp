#include "pair_switch.h"

#if !defined(NX_PUBLIC)

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include <nx/runtime.h>

#include "gear_use.h"
#include "item_use.h"
#include "platform.h"

namespace nier::pair {

namespace {

using namespace nx;

// The game's functions.
constexpr uint64_t kExchange = 0x6043a0, kPlayer = 0x5f5be0, kOther = 0x5fc430, kAddState = 0x2c1d0, kName = 0x60770;
// The game's data: its states, such as Buddy/9S, in a list of entries; the names they are made of; whether there is a fight
// (0: there is, 1: it was just won, -1: there is none);
// the state of the hacking game (0: there is none).
constexpr uint64_t kStates = 0x12d5c98, kNames = 0x12cd0e0, kFight = 0x1682348, kHacking = 0x16ad048;
constexpr uint32_t kEntries = 0x98, kCount = 0xa0, kEntry = 0x20;    // in the list
constexpr uint32_t kGroup = 0, kFull = 0x10;                         // in an entry: names
constexpr uint32_t kHash = 0x20, kText = 0x38;                       // in a name
// In a character's object.
constexpr uint32_t kAt = 0x50, kFlags = 0x5a4, kKind = 0x5c8, kDoing = 0x684, kPlayed = 0x10b34, kFlies = 0x15b30, kUnit = 0x15b34, kMode = 0x16458;
constexpr uint32_t kWalksAlong = 1;  // a flag

enum class Fix { kNone, kPlayer, kOther, kRole, k2B, k9S };  // whom a script means after the two are back; kRole: as before, the one played or the one along
constexpr int kLoad = 1, kAction = 19, kStart = 20;  // in the list of them
struct Hook {
    uint64_t at;
    const char* what;
    Fix fix;
    HleFn fn;
    uint64_t original;
};

uint64_t g_base = 0;
bool g_broken = false;
std::thread::id g_thread;  // the game's, which alone may exchange them
std::atomic<bool> g_wanted{false};
std::atomic<bool> g_away{false};  // the other one is played
bool g_within = false;            // in the exchange
char g_state[64] = "";            // the game's own state before, such as Buddy/9S or Buddy/Auto
uint32_t g_state_hash = 0;
uint64_t g_first = 0, g_second = 0;  // who the game has played, and the one played now
uint64_t g_at = 0;                   // the frame of the last exchange, 0: none
uint32_t g_times = 0;

uint64_t run(CPU& c, uint64_t at, uint64_t a = 0, uint64_t b = 0, uint64_t d = 0, uint64_t e = 0) {
    c.x[0] = a, c.x[1] = b, c.x[2] = d, c.x[3] = e;
    call(c, g_base + at);
    return c.x[0];
}

// Runs something of the game's in the middle of something else of its.
struct Aside {
    CPU& c;
    const CPU was;
    explicit Aside(CPU& cpu) : c(cpu), was(cpu) {}
    ~Aside() { c = was; }
};

const char* name_of(uint32_t kind) {
    return who(kind) == k2B ? "2B" : who(kind) == k9S ? "9S" : "another";
}

// For the menu beside the game.
void tell(const char* what) {
    if (FILE* f = plat::fopen_utf8(plat::data_root() + "/switch_state.txt", "wb")) std::fprintf(f, "%s\n", what), std::fclose(f);
}

// Goes through the game's states until `found` says so, which gets the names of the group and of the whole; 0: there is none.
template <class Found>
uint64_t find_state(const Found& found) {
    const uint64_t list = g_base + kStates, entries = ld<uint64_t>(list + kEntries), n = ld<uint64_t>(list + kCount);
    if (!entries || n > 4096) return 0;
    for (uint64_t k = 0; k < n; k++) {
        const uint64_t group = ld<uint64_t>(entries + k * kEntry + kGroup), full = ld<uint64_t>(entries + k * kEntry + kFull);
        if (full && found(group ? reinterpret_cast<const char*>(group + kText) : "", reinterpret_cast<const char*>(full + kText))) return full;
    }
    return 0;
}
// The state of the group Buddy, as the name of it in the game.
uint64_t buddy_state() {
    return find_state([](const char* group, const char*) { return !std::strcmp(group, "Buddy"); });
}
// For the log: how far the story is.
std::string route() {
    std::string all;
    find_state([&](const char*, const char* full) {
        if (!std::strncmp(full, "Route/", 6) || !std::strncmp(full, "ending_", 7)) all += std::string(all.empty() ? "" : " ") + full;
        return false;
    });
    return all.empty() ? "no route" : all;
}
const char* text(uint64_t name) { return name ? reinterpret_cast<const char*>(name + kText) : "none"; }

// Puts the game's own state back. The name keeps the use that is counted here, so that it is never let go of.
void restore_state(CPU& c) {
    if (!g_state[0]) return;
    if (const uint64_t now = buddy_state(); now && ld<uint32_t>(now + kHash) == g_state_hash) return;
    static uint64_t name;
    name = run(c, kName, g_base + kNames, g_state_hash, reinterpret_cast<uint64_t>(g_state), std::strlen(g_state));
    if (name) run(c, kAddState, g_base + kStates, reinterpret_cast<uint64_t>(&name));
    log("pair: the state is %s again", text(buddy_state()));
}

bool has_unit(uint64_t one) { return ld<uint32_t>(one + kFlies) || ld<uint32_t>(one + kUnit); }

Seen look(CPU& c, uint64_t& player, uint64_t& other) {
    Seen s;
    player = run(c, kPlayer), other = run(c, kOther);
    s.in_play = use::in_play() && use::player_present();
    s.fight = ld<int32_t>(g_base + kFight) == 0;
    s.broken = g_broken;
    s.hacking = ld<uint32_t>(g_base + kHacking) != 0;
    s.flying = (player && has_unit(player)) || (other && has_unit(other));
    const uint64_t state = buddy_state();
    s.known_state = state && std::strlen(text(state)) < sizeof g_state;
    const auto on = [](const char* which) { return find_state([&](const char*, const char* full) { return !std::strcmp(full, which); }) != 0; };
    s.own = own_of(on("Route/A"), on("ending_A"), on("Route/B"));
    if (g_at) s.since = g_frame.load(std::memory_order_relaxed) - g_at;
    if (player) s.player = ld<uint32_t>(player + kKind), s.doing = ld<uint32_t>(player + kDoing);
    if (player && other) {
        s.other = ld<uint32_t>(other + kKind), s.mode = ld<uint32_t>(other + kMode);
        s.linked = ld<uint32_t>(other + kFlags) & kWalksAlong;
        float sum = 0;
        for (uint32_t k = 0; k < 12; k += 4) sum += std::pow(ld<float>(player + kAt + k) - ld<float>(other + kAt + k), 2.0f);
        s.apart = std::sqrt(sum);
    }
    return s;
}

void describe(const char* when, const Seen& s) {
    const uint64_t state = buddy_state();
    log("pair: %s: %s (%x, doing %x) with %s (%x, mode %u, %s, %.1f away), %s, fight %d%s%s, %s", when, name_of(s.player), s.player, s.doing, name_of(s.other),
        s.other, s.mode, s.linked ? "linked" : "not linked", double(s.apart), text(state), ld<int32_t>(g_base + kFight), s.hacking ? ", hacking" : "", s.flying ? ", a flight unit" : "", route().c_str());
}

// The game's exchange, and whether it did what it does. `player` and `other` are those from before.
bool exchange(CPU& c, uint64_t player, uint64_t other) {
    g_within = true;
    run(c, kExchange);
    g_within = false;
    g_at = g_frame.load(std::memory_order_relaxed);
    return run(c, kPlayer) == other && run(c, kOther) == player && ld<uint32_t>(other + kPlayed) == 1 && ld<uint32_t>(player + kPlayed) == 0;
}

// Before something of the game's that counts on who is played. The state is put back in any case, so that a save is right.
// `all_ends`: the game is about to make the two anew, such as after a defeat; then one of them may be gone.
void back(CPU& c, const char* why, bool all_ends = false) {
    if (!g_away || g_within) return;
    Aside aside(c);
    if (std::this_thread::get_id() != g_thread) {  // not seen so far; an exchange here could meet the play at work
        log("pair: %s on another thread: only the state is put back", why);
        return restore_state(c);
    }
    g_away = false;
    uint64_t player, other;
    const Seen s = look(c, player, other);
    describe(why, s);
    if (player == g_first && player) log("pair: the game has changed back already");
    else if (player == g_second && other == g_first && player && other) {
        if (!exchange(c, player, other)) g_broken = true, log("pair: THE WAY BACK DID NOT WORK");
    } else g_broken = !all_ends, log("pair: the two are no longer there as they were (%llx %llx, now %llx %llx)", (unsigned long long)g_first,
                                (unsigned long long)g_second, (unsigned long long)player, (unsigned long long)other);
    restore_state(c);
    describe("back", look(c, player, other));
    tell(g_broken ? "stopped after a problem. Close the game without saving, then export the logs." : "switched back by itself.");
}

Hook& hook(int n);

uint64_t meant(Fix fix, uint64_t given) {
    const auto is = [&](uint32_t which) { return who(ld<uint32_t>(g_first + kKind)) == which ? g_first : g_second; };
    switch (fix) {
        case Fix::kPlayer: return g_first;
        case Fix::kOther: return g_second;
        case Fix::kRole: return given == g_second ? g_first : g_second;
        case Fix::k2B: return is(k2B);
        case Fix::k9S: return is(k9S);
        default: return given;
    }
}

template <int N>
void before(CPU& c) {
    Hook& h = hook(N);
    if (g_away && !g_within) {
        back(c, h.what, N == kLoad);
        if (h.fix != Fix::kNone && (c.x[0] == g_first || c.x[0] == g_second) && !g_away)
            c.x[0] = meant(h.fix, c.x[0]);
    }
    call(c, h.original);
}

// The same as an action: it is called in each frame, and exchanges them only when this is set.
void action_hook(CPU& c);
void start_hook(CPU& c);

Hook g_hooks[] = {
    {0x853484, "a save", Fix::kNone, before<0>, 0},
    {0x852494, "a load", Fix::kNone, before<1>, 0},
    {0x88b590, "a scene", Fix::kNone, before<2>, 0},
    {0x88e900, "a scene that is made", Fix::kNone, before<3>, 0},
    {0xd5df4, "the arena", Fix::kNone, before<4>, 0},
    {0x21cefc, "changePlayer", Fix::kPlayer, before<5>, 0},
    {0x21d088, "changePlayerFinal", Fix::kPlayer, before<6>, 0},
    {0x21d184, "changePlayerFinalA2", Fix::kPlayer, before<7>, 0},
    {0x21d6dc, "setPlayerFromNPC", Fix::kOther, before<8>, 0},
    {0x21b38c, "setBuddyFromNpc", Fix::kOther, before<9>, 0},
    {0x21b4dc, "setNpcFromBuddy", Fix::kOther, before<10>, 0},
    {0x21e31c, "destroyBuddy", Fix::kNone, before<11>, 0},
    {0x21b5bc, "setBuddyFlightUnit", Fix::kRole, before<12>, 0},
    {0x21c9c0, "startPhaseEventFlightUnit", Fix::kRole, before<13>, 0},
    {0x21d47c, "setHackingLocation", Fix::k9S, before<14>, 0},
    {0x21bee8, "start9SEveHacking", Fix::k9S, before<15>, 0},
    {0x21bd7c, "set9sBreak", Fix::k9S, before<16>, 0},
    {0x21b764, "set2BBreak", Fix::k2B, before<17>, 0},
    {0x22097c, "setBattleWait", Fix::kNone, before<18>, 0},
    {0xbd524, "the exchange of the story", Fix::kNone, action_hook, 0},
    {0x602b30, "the start of the play", Fix::kNone, start_hook, 0},
    {0x21c590, "a flight unit", Fix::kRole, before<21>, 0},
    {0x21c5c4, "a flight unit (2)", Fix::kRole, before<22>, 0},
    {0x21c6ec, "a flight unit (3)", Fix::kRole, before<23>, 0},
    {0x21c9ac, "startPhaseEventFlightUnitNoWep", Fix::kRole, before<24>, 0},
};
Hook& hook(int n) { return g_hooks[n]; }

void action_hook(CPU& c) {
    if (g_away && !g_within && ld<uint8_t>(c.x[0] + 0x48)) back(c, g_hooks[kAction].what);
    call(c, g_hooks[kAction].original);
}

// The game makes the two anew, from its states. After a load they are the save's (main+852494, above); otherwise still ours.
void start_hook(CPU& c) {
    if (g_away) {
        Aside aside(c);
        log("pair: the play starts anew with the other one played: %s", text(buddy_state()));
        restore_state(c);
        g_away = false;
    }
    g_first = g_second = 0;
    call(c, g_hooks[kStart].original);
}

void go(CPU& c) {
    uint64_t player, other;
    const Seen s = look(c, player, other);
    const char* no = refusal(s);
    describe(no ? no : "the button", s);
    if (no) return tell((std::string("the last press did nothing: ") + no + ".").c_str());
    const uint64_t state = buddy_state();
    std::snprintf(g_state, sizeof g_state, "%s", text(state));
    g_state_hash = ld<uint32_t>(state + kHash);
    g_first = player, g_second = other;
    g_away = true;
    if (!exchange(c, player, other)) {
        g_broken = true;
        uint64_t p, o;
        describe("THE EXCHANGE DID NOT WORK", look(c, p, o));
        if (p == player) g_away = false, restore_state(c);
        use::request_sound(use::kMove);
        return tell("stopped after a problem. Close the game without saving, then export the logs.");
    }
    g_times++;
    describe("exchanged", look(c, player, other));
    use::request_sound(use::kConfirm);
    char said[96];
    std::snprintf(said, sizeof said, "you play the other one now (switched %u times).", g_times);
    tell(said);
}

}  // namespace

void install(uint64_t base, const std::function<uint32_t(uint64_t)>& word) {
    if (word && !code_known(word)) return log("pair: the game's code is not as expected: no switching");
    for (Hook& h : g_hooks)
        if (!(h.original = hook_function(base + h.at, h.fn))) return log("pair: %s cannot be watched: no switching", h.what);
    g_base = base;
    tell("ready.");
    log("pair: left on the d-pad plays the one who walks along");
}

bool ready() { return g_base != 0; }
void request() { if (g_base) g_wanted = true; }

void tick(CPU& c) {
    if (!g_base) return;
    g_thread = std::this_thread::get_id();
    if (g_away) {
        uint32_t flags[2];
        const bool hacking = ld<uint32_t>(g_base + kHacking) != 0;
        const bool nine_s = who(ld<uint32_t>(g_second + kKind)) == k9S;
        // 9S can hack while 2B is the story's; then nothing is changed until that is over.
        if (hacking && !nine_s) back(c, "hacking that is not for 2B");
        else if (!hacking && use::in_event(flags)) back(c, "an event");
        else {
            Aside aside(c);
            const uint64_t player = run(c, kPlayer), other = run(c, kOther);
            if (player && (player != g_second || other != g_first)) back(c, "one of the two is gone");
        }
    }
    if (!g_wanted.exchange(false)) return;
    Aside aside(c);
    if (g_away) {
        uint64_t player, other;
        const Seen s = look(c, player, other);
        const char* no = refusal_back(s);
        if (!no) return back(c, "the button");
        describe(no, s);
        return tell((std::string("the last press did nothing: ") + no + ".").c_str());
    }
    go(c);
}

}  // namespace nier::pair

#endif
