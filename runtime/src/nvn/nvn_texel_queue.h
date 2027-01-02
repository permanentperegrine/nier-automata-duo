// The queue of nvnTextureWriteTexels data a texture's GPU image has not taken yet (nvn.h, Texture::writes). It is emptied when
// something samples the texture, and that can be never: NieR updates its indirect light's maps about a hundred times a second
// also where nothing on the screen uses them, each time the same few regions. Kept whole, the queue grew by 1.3 GB a minute,
// until the system had no mappings left for the next write (early in route B), or went to the GPU all at once (1.5 GB in one
// frame). So now and then the writes that a newer one covers entirely are left out: what the image ends up with is the same.
// No dependency on the runtime: tests/texel_queue_test.cpp.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace nx::nvn {

constexpr size_t kTexelQueueLook = 64;  // writes queued before the first look

// Write: level, x, y, z, w, h, d (texels; z and d: layers or slices). Whether `over` leaves nothing of `under`.
template <typename Write>
bool texels_cover(const Write& over, const Write& under) {
    auto within = [](uint64_t a, uint64_t n, uint64_t b, uint64_t m) { return a <= b && b + m <= a + n; };
    return over.level == under.level && within(over.x, over.w, under.x, under.w) && within(over.y, over.h, under.y, under.h) &&
           within(over.z, over.d, under.z, under.d);
}

// Takes the covered writes out of `queue`, the others stay in their order, and gives them back: freeing them takes a while, which
// the caller does without its lock. Writes of different `z` or `d` are not compared: none of the game's are of several layers.
template <typename Write>
std::vector<Write> texels_take_covered(std::vector<Write>& queue) {
    std::map<std::tuple<uint32_t, uint32_t, uint32_t>, std::vector<size_t>> kept;  // by level, z and d
    std::vector<char> covered(queue.size(), 0);
    for (size_t k = queue.size(); k-- > 0;) {  // the newest first
        auto& same = kept[{queue[k].level, queue[k].z, queue[k].d}];
        covered[k] = std::any_of(same.begin(), same.end(), [&](size_t newer) { return texels_cover(queue[newer], queue[k]); });
        if (!covered[k]) same.push_back(k);
    }
    std::vector<Write> out;
    size_t to = 0;
    for (size_t k = 0; k < queue.size(); k++) {
        if (covered[k]) {
            out.push_back(std::move(queue[k]));
        } else {
            if (to != k) queue[to] = std::move(queue[k]);
            to++;
        }
    }
    queue.resize(to);
    return out;
}

// Adds a write. `look` (kTexelQueueLook at first, kept with the queue) is the length at which the queue is looked through: twice
// what stayed the last time, so that a write costs about the same however many wait. Gives back what was left out.
template <typename Write>
std::vector<Write> texels_queue(std::vector<Write>& queue, size_t& look, Write&& w) {
    queue.push_back(std::move(w));
    if (queue.size() < look) return {};
    std::vector<Write> out = texels_take_covered(queue);
    look = std::max(kTexelQueueLook, queue.size() * 2);
    return out;
}

}  // namespace nx::nvn
