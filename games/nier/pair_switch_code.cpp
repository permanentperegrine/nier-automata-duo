#include <algorithm>
#include <iterator>

#include "pair_switch.h"

namespace nier::pair {

const char* refusal_back(const Seen& s) {
    if (s.hacking) return "hacking";
    if (s.flying || (s.doing >= kFlight && s.doing < kFlightEnd)) return "a flight unit";
    return nullptr;
}

const char* refusal(const Seen& s) {
    if (s.broken) return "something was not as expected before: off until the game is started again";
    if (!s.in_play) return "not in play";
    if (!s.own) return "only in route B, or in route A once it is finished";
    if (!s.player || !s.other) return "nobody walks along";
    if (!who(s.player) || !who(s.other) || who(s.player) == who(s.other)) return "only 2B and 9S can be exchanged";
    if (who(s.player) != s.own) return "the story has you play the other one here";
    if (const char* no = refusal_back(s)) return no;
    if (s.fight) return "a fight";
    if (!s.linked || s.mode != 1) return "the other one does not simply walk along";
    if (!s.known_state) return "the game has no note of who walks along";
    if (s.doing >= kOnFoot) return "the one played is busy";
    if (!(s.apart <= kFar)) return "the other one is too far away";
    if (s.since < kPauseBetween) return "too soon after the last time";
    return nullptr;
}

#if !defined(NX_PUBLIC)
bool code_known(const std::function<uint32_t(uint64_t)>& word) {
    struct Place { uint64_t from, to, hash; };  // FNV-1a over its instructions
    static constexpr Place kPlaces[] = {
        {0x6043a0, 0x6043dc, 0xe773c3188da37643ull},  // the exchange with the one who walks along
        {0x604150, 0x6043a0, 0x3cfeb842860204b1ull},  // which is this, with any other
        {0x5fc430, 0x5fc4d4, 0x97d5fd7e12b4402ull},  // who walks along
        {0x5f5be0, 0x5f5c78, 0x8f65e05a8897b7b9ull},  // who is played
        {0x2c1d0, 0x2c2bc, 0x7c327181a406d735ull},  // adds a state, in place of the others of its group
        {0x60770, 0x608ac, 0x7dc4199e3e74ae67ull},  // finds or makes a name
        {0x58c664, 0x58c69c, 0x8024dadd12d803ceull},  // how the game calls those two
        {0x853484, 0x8534bc, 0xd47563ae486def8eull},  // writes a save's data
        {0x852494, 0x8524e0, 0x67068494aa7c8927ull},  // reads it
        {0x88b590, 0x88b5ec, 0xa9de0b6e765b5bfdull},  // plays a scene
        {0x88e900, 0x88e92c, 0x45ceaddc58de24c0ull},  // makes one
        {0x602b30, 0x602b60, 0x64b1d4fbbaab70dcull},  // makes the two when the play starts
        {0xbd524, 0xbd688, 0x2a7325d69eda7313ull},  // the exchange as an action of the story
        {0xd5df4, 0xd5e24, 0x895ae1dae53ec4f3ull},  // the arena
        {0x21cefc, 0x21d088, 0x50440c066c64ac6eull},  // the functions for the story's scripts, as in kScript
        {0x21d088, 0x21d184, 0x9d1977f88406e80bull},
        {0x21d184, 0x21d254, 0x8c65b006aed5fc30ull},
        {0x21d6dc, 0x21d7a4, 0x4f65205bef75fdacull},
        {0x21b38c, 0x21b4dc, 0x8f0ecc124e87f1a1ull},
        {0x21b4dc, 0x21b5bc, 0xe65e9535fe65f2c4ull},
        {0x21e31c, 0x21e5c8, 0x37d9b23b354b32f6ull},
        {0x21b5bc, 0x21b65c, 0x6368859620f6f863ull},
        {0x21c9c0, 0x21ca64, 0xe3d847c81f6e92e6ull},
        {0x21d47c, 0x21d5c0, 0x3eb52f1e73f50a11ull},
        {0x21bee8, 0x21bf54, 0xa8852f38b16e0e3eull},
        {0x21bd7c, 0x21bea4, 0xd000ccf3e73e13a8ull},
        {0x21b764, 0x21b8a8, 0x830898381a9b7995ull},
        {0x21c590, 0x21c5b4, 0xe4ae70ad428992efull},  // for the scripts: into a flight unit
        {0x21c5c4, 0x21c5e8, 0xf6144cb5c9905952ull},
        {0x21c6ec, 0x21c72c, 0x55cf8f320e8785a2ull},
        {0x21c9ac, 0x21c9c0, 0xb7b83ee0cb3bec46ull},
        {0x224694, 0x2246bc, 0xb96491eef5630a88ull},  // getting into one, and where it is noted
        {0x2a8fe4, 0x2a8ffc, 0x653e85a4798f52a7ull},  // leaving it
        {0x638ff0, 0x639000, 0x7752cd6040364bcbull},  // the state of the hacking game
        {0x22097c, 0x220a60, 0xcb6b76493976c3a1ull},
    };
    return std::ranges::all_of(kPlaces, [&](const Place& p) {
        uint64_t h = 0xcbf29ce484222325ull;
        for (uint64_t at = p.from; at < p.to; at += 4) h = (h ^ word(at)) * 0x100000001b3ull;
        return h == p.hash;
    });
}
#endif

}  // namespace nier::pair
