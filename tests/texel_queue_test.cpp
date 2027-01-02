// The queue of texel writes (nvn_texel_queue.h): what is left out changes nothing, and the same regions again do not pile up.
#include "nvn/nvn_texel_queue.h"

#include <cstdio>
#include <cstring>
#include <random>

using namespace nx::nvn;

namespace {

struct Write {
    uint32_t level = 0, x = 0, y = 0, z = 0, w = 0, h = 0, d = 0;
    std::vector<uint8_t> data;
};
constexpr uint32_t kSize = 24, kLayers = 4, kLevels = 2;
using Image = std::vector<uint8_t>;

Image applied(const std::vector<Write>& writes) {
    Image image(kSize * kSize * kLayers * kLevels);
    for (const Write& w : writes)
        for (uint32_t z = 0; z < w.d; z++)
            for (uint32_t y = 0; y < w.h; y++)
                std::memcpy(&image[(((w.level * kLayers + w.z + z) * kSize) + w.y + y) * kSize + w.x], &w.data[(z * w.h + y) * w.w], w.w);
    return image;
}

int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) failures++, std::printf("texel_queue: %s\n", what);
}

Write make(uint32_t level, uint32_t x, uint32_t y, uint32_t z, uint32_t w, uint32_t h, uint32_t d, uint8_t v) {
    return {level, x, y, z, w, h, d, std::vector<uint8_t>(size_t(w) * h * d, v)};
}

}  // namespace

int main() {
    std::mt19937 random(7);
    auto upto = [&](uint32_t n) { return uint32_t(random() % n); };

    // Any writes, those of several layers too: the image is the same, whenever it takes them.
    for (int round = 0; round < 200; round++) {
        std::vector<Write> all, queue;
        size_t look = kTexelQueueLook, out = 0;
        const uint32_t most = 1 + upto(kSize);
        for (int k = 0; k < 400; k++) {
            const uint32_t w = 1 + upto(most), h = 1 + upto(most), d = upto(4) ? 1 : 1 + upto(kLayers);
            Write n = make(upto(kLevels), upto(kSize - w + 1), upto(kSize - h + 1), upto(kLayers - d + 1), w, h, d, uint8_t(random()));
            all.push_back(n);
            out += texels_queue(queue, look, std::move(n)).size();
        }
        check(queue.size() + out == all.size(), "a write got lost");
        if (applied(all) != applied(queue)) { check(false, "another image"); break; }
    }

    // The same few regions for a long time, as the game's light: no more than twice the regions, or the first look.
    std::vector<Write> queue;
    size_t look = kTexelQueueLook, most = 0;
    for (int k = 0; k < 100000; k++) {
        texels_queue(queue, look, make(0, (k % 3) * 8, (k % 50) / 10, uint32_t(k) % kLayers, 8, 8, 1, uint8_t(k)));
        most = std::max(most, queue.size());
    }
    check(most <= 2 * 60, "the queue grows");

    // A newer one over a part only, and one of another level: both stay.
    queue = {make(0, 0, 0, 0, 8, 8, 1, 1), make(0, 4, 0, 0, 8, 8, 1, 2), make(1, 0, 0, 0, 24, 24, 1, 3)};
    check(texels_take_covered(queue).empty() && queue.size() == 3, "a write still seen was left out");

    if (!failures) std::printf("texel_queue: ok\n");
    return failures != 0;
}
