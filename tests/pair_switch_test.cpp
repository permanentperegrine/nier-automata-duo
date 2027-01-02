// games/nier/pair_switch.h: when the two can be exchanged, and that whoever the game has played is back before it counts.
// The runtime and the game's own functions are stand-ins here.
//   g++ -std=c++20 -Igames/nier -Iruntime/src -Iruntime/include tests/pair_switch_test.cpp games/nier/pair_switch{,_code}.cpp
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <nx/runtime.h>

#include "gear_use.h"
#include "item_use.h"
#include "pair_switch.h"
#include "platform.h"

static int g_failed = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    g_failed += !ok;
}

static std::vector<uint8_t> g_main(0x2300000), g_b(0x17000), g_s(0x17000), g_npc(0x17000);
static uint64_t base() { return reinterpret_cast<uint64_t>(g_main.data()); }
static uint64_t at(std::vector<uint8_t>& v) { return reinterpret_cast<uint64_t>(v.data()); }
static uint64_t g_played = 0, g_along = 0;  // what the stand-in for the game has
static bool g_in_play = true, g_event = false, g_deaf = false;
static std::string g_log, g_saved;
static uint64_t g_passed = 0;  // what the last script function got
static std::map<uint64_t, nx::HleFn> g_hooked;

struct Name { uint8_t head[0x20]; uint32_t hash, pad; uint64_t text, uses; char s[40]; };
static_assert(offsetof(Name, s) == 0x38);
static Name* name(const char* s) {
    static std::map<std::string, Name*> all;
    Name*& n = all[s];
    if (!n) n = new Name{}, n->hash = uint32_t(all.size()), std::strcpy(n->s, s);
    return n;
}
static uint64_t g_entries[4][4];
static void route(const char* route, const char* ending = nullptr) {
    g_entries[2][0] = reinterpret_cast<uint64_t>(name("Route")), g_entries[2][2] = reinterpret_cast<uint64_t>(name(route));
    g_entries[3][0] = 0, g_entries[3][2] = ending ? reinterpret_cast<uint64_t>(name(ending)) : 0;
}
static void state(const char* full) {  // in place of the group's other
    g_entries[1][0] = reinterpret_cast<uint64_t>(name("Buddy")), g_entries[1][2] = reinterpret_cast<uint64_t>(name(full));
}
static std::string state() { return reinterpret_cast<Name*>(g_entries[1][2])->s; }

static void exchange() {
    if (!g_along || g_deaf) return;
    std::swap(g_played, g_along);
    nx::st<uint32_t>(g_played + 0x10b34, 1), nx::st<uint32_t>(g_along + 0x10b34, 0);
    nx::st<uint32_t>(g_played + 0x5a4, 0), nx::st<uint32_t>(g_along + 0x5a4, 9);
    nx::st<uint32_t>(g_played + 0x16458, 0), nx::st<uint32_t>(g_along + 0x16458, 1);
    state(nx::ld<uint32_t>(g_along + 0x5c8) == 0x10000 ? "Buddy/2B" : "Buddy/9S");
}

namespace nx {
std::atomic<uint64_t> g_frame{1000};
void log(const char* fmt, ...) {
    char b[600];
    va_list a;
    va_start(a, fmt), std::vsnprintf(b, sizeof b, fmt, a), va_end(a);
    g_log += std::string(b) + "\n";
}
uint64_t hook_function(uint64_t a, HleFn fn) { return g_hooked[a - base()] = fn, a | 1ull << 63; }
void call(CPU& c, uint64_t target) {
    const bool original = target >> 63;
    const uint64_t a = (target & ~(1ull << 63)) - base();
    if (!original && g_hooked.count(a)) return g_hooked[a](c);
    const uint64_t x0 = c.x[0], x1 = c.x[1], x2 = c.x[2], x3 = c.x[3];
    for (int k = 0; k < 18; k++) c.x[k] = 0xdead;  // what a call may leave there
    if (a == 0x5f5be0) c.x[0] = g_played;
    else if (a == 0x5fc430) c.x[0] = g_along;
    else if (a == 0x6043a0) exchange();
    else if (a == 0x60770) {
        Name* n = name(std::string(reinterpret_cast<const char*>(x2), x3).c_str());
        check(n->hash == uint32_t(x1), "the name is asked for with its own number");
        c.x[0] = reinterpret_cast<uint64_t>(n);
    } else if (a == 0x2c1d0) state(ld<Name*>(x1)->s);
    else if (a == 0x853484) g_saved = state() + (g_played == at(g_b) ? " 2B" : " 9S"), g_passed = x0;
    else if (a == 0x852494) state("Buddy/A2");
    else g_passed = x0;
}
}  // namespace nx
namespace nx::plat {
std::string data_root() { return "."; }
FILE* fopen_utf8(const std::string&, const char*) { return nullptr; }
}  // namespace nx::plat
namespace nier::use {
bool in_play() { return g_in_play; }
bool player_present() { return g_in_play; }
bool in_event(uint32_t (&f)[2]) { return f[0] = f[1] = 0, g_event; }
void request_sound(Sound) {}
}  // namespace nier::use

using namespace nier::pair;

static nx::CPU g_cpu{};
static void frame(bool press = false) {
    nx::g_frame += 1;
    if (press) request();
    tick(g_cpu);
}
static void wait() { nx::g_frame += 100; }
static void game(uint64_t a, uint64_t x0 = 0) { g_cpu.x[0] = x0, nx::call(g_cpu, base() + a); }
static bool swapped(bool nine_s_first) { return g_played == (nine_s_first ? at(g_b) : at(g_s)); }

static void begin(bool nine_s_first, const char* s) {
    g_played = at(nine_s_first ? g_b : g_s), g_along = at(nine_s_first ? g_s : g_b);
    g_deaf = false, exchange(), state(s);
}

int main() {
    Seen s;
    s.in_play = s.known_state = s.linked = true, s.own = k9S, s.player = k9S, s.other = k2B, s.mode = 1, s.doing = 2, s.apart = 3;
    check(!refusal(s), "two who walk around can be exchanged");
    const auto not_with = [&](auto change) { Seen t = s; change(t); return refusal(t) != nullptr; };
    check(not_with([](Seen& t) { t.in_play = false; }) && not_with([](Seen& t) { t.fight = true; }) && not_with([](Seen& t) { t.broken = true; }) &&
          not_with([](Seen& t) { t.other = 0; }) && not_with([](Seen& t) { t.player = 0x10010; }) && not_with([](Seen& t) { t.other = 0x10203; }) && not_with([](Seen& t) { t.player = k2B, t.other = k9S; }) &&
          not_with([](Seen& t) { t.mode = 4; }) && not_with([](Seen& t) { t.linked = false; }) && not_with([](Seen& t) { t.known_state = false; }) &&
          not_with([](Seen& t) { t.doing = 0x84; }) && not_with([](Seen& t) { t.apart = 31; }) && not_with([](Seen& t) { t.apart = 0.0f / 0.0f; }) &&
          not_with([](Seen& t) { t.since = 3; }) && not_with([](Seen& t) { t.hacking = true; }) && not_with([](Seen& t) { t.own = 0; }) && not_with([](Seen& t) { t.flying = true; }) &&
          not_with([](Seen& t) { t.other = 0x10100; }) && not_with([](Seen& t) { t.player = 0x10100; }), "not when anything of that is missing");
    check(!code_known([](uint64_t) { return 0u; }), "other code is not touched");

    nx::st<uint64_t>(base() + 0x12d5c98 + 0x98, reinterpret_cast<uint64_t>(g_entries)), nx::st<uint64_t>(base() + 0x12d5c98 + 0xa0, 4);
    nx::st<int32_t>(base() + 0x1682348, -1);
    nx::st<uint32_t>(at(g_b) + 0x5c8, 0x10000), nx::st<uint32_t>(at(g_s) + 0x5c8, 0x10200);
    install(base(), nullptr);  // no code: taken as known
    check(ready(), "it is there");

    begin(true, "Buddy/2B"), wait(), frame(true);
    check(!swapped(true), "not when the game notes no route");
    for (const char* other : {"Route/C", "Route/D"}) {
        route(other, "ending_A"), wait(), frame(true);
        check(!swapped(true), "nor in a later route");
    }
    route("Route/A", "ending_A"), wait(), frame(true);
    check(!swapped(true), "nor in route A when the story has 9S played");
    route("Route/B", "ending_A"), wait(), frame(true);
    check(swapped(true), "but in route B");
    route("Route/A"), wait(), frame(true);
    check(!swapped(true), "the way back does not ask for it");
    route("Route/B", "ending_A"), begin(false, "Buddy/9S"), wait(), frame(true);
    check(!swapped(false), "nor in route B when the story has 2B played");
    for (const char* ending : {"", "ending_B"}) {
        route("Route/A", *ending ? ending : nullptr), wait(), frame(true);
        check(!swapped(false), "nor in route A before its end");
    }

    for (const bool nine : {false, true}) {
        route(nine ? "Route/B" : "Route/A", "ending_A");
        const char* own = nine ? "Buddy/Auto" : "Buddy/9S";
        std::printf("-- the game has %s played, its state is %s\n", nine ? "9S" : "2B", own);
        begin(nine, own), wait();
        frame();
        check(!swapped(nine), "nothing happens by itself");
        frame(true);
        check(swapped(nine), "the button exchanges them");
        frame(), frame();
        check(swapped(nine), "and it stays so");
        wait(), frame(true);
        check(!swapped(nine) && state() == own, "the button again: back, with the game's own state");

        wait(), frame(true);
        game(0x853484, 77);
        check(!swapped(nine) && g_saved == std::string(own) + (nine ? " 9S" : " 2B") && g_passed == 77, "a save has the game's own two and state");

        for (const uint64_t a : {0x88b590, 0x88e900, 0xd5df4, 0x21e31c, 0x21b5bc, 0x21c9c0, 0x21c590, 0x21c5c4, 0x21c6ec, 0x21c9ac, 0x21d47c, 0x21bee8, 0x21bd7c, 0x21b764, 0x22097c}) {
            wait(), frame(true);
            const bool was = swapped(nine);
            game(a, 5);
            if (!was || swapped(nine) || state() != own || g_passed != 5) check(false, "a scene or step of the story"), std::printf("     %llx\n", (unsigned long long)a);
        }
        wait(), frame(true);
        const uint64_t first = at(nine ? g_s : g_b), second = at(nine ? g_b : g_s);
        game(0x21cefc, second);
        check(!swapped(nine) && g_passed == first, "changePlayer gets the one the game has played");
        wait(), frame(true), game(0x21b4dc, first);
        check(!swapped(nine) && g_passed == second, "setNpcFromBuddy gets the one who walks along");
        wait(), frame(true), game(0x21d6dc, at(g_npc));
        check(!swapped(nine) && g_passed == at(g_npc), "another is left as it is");

        wait(), frame(true), game(0x21c9ac, second);
        check(!swapped(nine) && g_passed == first, "a flight unit for the one played is for the one the game has played");
        wait(), frame(true), game(0x21b5bc, first);
        check(!swapped(nine) && g_passed == second, "and one for the other for the one who walks along");
        wait(), frame(true), game(0x21bee8, at(g_b));
        check(!swapped(nine) && g_passed == at(g_s), "a story step that is for 9S gets 9S");

        nx::st<uint32_t>(base() + 0x16ad048, 1), wait(), frame(true);
        check(!swapped(nine), "no exchange in the hacking game");
        nx::st<uint32_t>(base() + 0x16ad048, 0), wait(), frame(true), wait();
        nx::st<uint32_t>(base() + 0x16ad048, 1), g_event = true, frame(), g_event = false, frame(true);
        if (nine) check(!swapped(nine) && state() == own, "it starts while 2B is played in 9S's place: back");
        else check(swapped(nine), "9S hacks in 2B's place: 9S stays until it is over, whatever is pressed");
        nx::st<uint32_t>(base() + 0x16ad048, 0), wait(), frame(true);
        check(swapped(nine) == nine, "after it the button works again");
        if (nine) wait(), frame(true);

        nx::st<uint32_t>(second + 0x15b34, 7), wait(), frame(true);
        check(!swapped(nine), "no exchange when one of them has a flight unit");
        nx::st<uint32_t>(second + 0x15b34, 0), wait(), frame(true), nx::st<uint32_t>(second + 0x15b30, 1), wait(), frame(true);
        check(swapped(nine), "nor the way back in flight");
        nx::st<uint32_t>(second + 0x15b30, 0), wait(), frame(true);
        check(!swapped(nine), "but after it");

        const uint64_t along = g_along;
        g_along = 0, wait(), frame(true);
        check(g_played == first, "nothing happens when nobody walks along");
        g_along = along;

        std::vector<uint8_t> action(0x50);
        wait(), frame(true), game(0xbd524, at(action));
        check(swapped(nine), "the story's exchange that is not due changes nothing");
        action[0x48] = 1, game(0xbd524, at(action));
        check(!swapped(nine) && state() == own, "one that is due comes after the way back");

        wait(), frame(true), g_event = true, frame(), g_event = false;
        check(!swapped(nine) && state() == own, "an event of the game's: back");

        wait(), frame(true), game(0x852494);
        check(!swapped(nine) && state() == "Buddy/A2", "a load: back first, then the save's state");
        begin(nine, own), wait(), frame(true), g_played = g_along = 0, game(0x852494), game(0x602b30);
        check(state() == "Buddy/A2", "a load after a defeat, when nobody is there any more: the save's state counts");
        begin(nine, own), wait(), frame(true), game(0x602b30);
        check(state() == own, "the play starts anew without a load: the game's own state");

        begin(nine, own), wait(), frame();
        nx::st<int32_t>(base() + 0x1682348, 0), frame(true), nx::st<int32_t>(base() + 0x1682348, -1);
        check(!swapped(nine), "not in a fight");
        frame();
        check(!swapped(nine), "nor when it ends, without another press");
    }
    begin(true, "Buddy/2B"), wait(), frame(true);
    g_along = 0;
    game(0x853484);
    check(g_saved.substr(0, 8) == "Buddy/2B", "the one from before is gone: the save has the game's state all the same");
    begin(true, "Buddy/2B"), wait(), frame(true);
    check(!swapped(true), "and it is off from then on");
    if (g_failed) std::printf("%s", g_log.c_str());
    return g_failed != 0;
}
