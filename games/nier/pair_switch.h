// A test, not in the build for others: left on the d-pad plays the one who walks along, and again the one from before. The game
// has the exchange itself, for its story (main+6043a0). Only while both walk around, outside fights. Whoever the game has
// played is played again before anything of the game's that counts on it: a save, a scene, or a step of the story that
// changes one of the two. tests/pair_switch_test.cpp runs it against a stand-in for the game.
#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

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
    bool route_a_done = false;       // by what the save being played notes
    bool hacking = false;            // the hacking game runs, or fades in or out
    bool flying = false;             // one of the two has a flight unit
    uint32_t player = 0, other = 0;  // their kinds, 0: there is none
    uint32_t doing = 0;              // the played one's action
    uint32_t mode = 0;               // the other's: 1 walks along
    float apart = 0;
    uint64_t since = ~0ull;          // frames since the last exchange
};
// Whether one of the game's states shows that the first playthrough is over in the save being played. The game's own test for its
// chapters and for quests that need another route asks for the first two (main+7ae2dc, main+62134c). The first playthrough's own state,
// Route/A, is there again in a replay of its chapters, so it says nothing against it.
constexpr bool shows_route_a_done(std::string_view state) {
    return state == "ending_A" || state == "Route/B" || state == "Route/C" || state == "Route/D";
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
