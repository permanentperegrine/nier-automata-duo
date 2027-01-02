// A test, not in the build for others: left on the d-pad plays the one who walks along, and again the one from before. The game
// has the exchange itself, for its story (main+6043a0). Only in route B and in replays of route A, while both walk around, outside fights. Whoever the game has
// played is played again before anything of the game's that counts on it: a save, a scene, or a step of the story that
// changes one of the two. tests/pair_switch_test.cpp runs it against a stand-in for the game.
#pragma once

#include <cstdint>
#include <functional>

namespace nx {
struct CPU;
}

namespace nier::pair {

constexpr uint32_t k2B = 0x10000, k9S = 0x10200;
// Which of the two an object's kind is; 0: another.
constexpr uint32_t who(uint32_t kind) {
    return kind == k2B ? k2B : kind == k9S || kind == 0x10203 ? k9S : 0;
}

struct Seen {
    bool in_play = false, fight = false, broken = false, known_state = false, linked = false;
    uint32_t own = 0;                // whom the playthrough has you play, where the two can be exchanged; otherwise 0
    bool hacking = false;            // the hacking game runs, or fades in or out
    bool flying = false;             // one of the two has a flight unit
    uint32_t player = 0, other = 0;  // their kinds, 0: there is none
    uint32_t doing = 0;              // the played one's action
    uint32_t mode = 0;               // the other's: 1 walks along
    float apart = 0;
    uint64_t since = ~0ull;          // frames since the last exchange
};
// The playthroughs where they can be exchanged, by the game's states for it: the second, and the first once it is finished (then
// the state ending_A stays, also in a replay of its chapters). The quests meant for 9S ask for the state Route/B in their scripts, not
// for who is played, so they do not start in the first. Hacking doors and chests do not ask, hence not before it is finished.
constexpr uint32_t own_of(bool route_a, bool ending_a, bool route_b) {
    return route_b ? k9S : route_a && ending_a ? k2B : 0;
}
constexpr uint32_t kOnFoot = 0x10;   // actions below: standing, walking, running and the like
constexpr uint32_t kFlight = 0x70, kFlightEnd = 0xa0;  // those with a flight unit, or beside one
constexpr float kFar = 30;
constexpr uint64_t kPauseBetween = 45;
// Why the two cannot be exchanged now; null: they can.
const char* refusal(const Seen& s);
const char* refusal_back(const Seen& s);  // the same for the way back with the button

#if !defined(NX_PUBLIC)
bool code_known(const std::function<uint32_t(uint64_t)>& word);
void install(uint64_t base, const std::function<uint32_t(uint64_t)>& word);  // once, before the game starts
bool ready();
void request();  // from any thread
void tick(nx::CPU& c);  // on the game's thread, in each frame of play
#endif

}  // namespace nier::pair
