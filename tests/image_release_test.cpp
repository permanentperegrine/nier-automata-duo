// Images in the grave (nvn_image_release.h): each is freed once, with the last texture that used it, and none is forgotten.
#include "nvn/nvn_image_release.h"

#include <cstdio>

using namespace nx::nvn;

namespace {

struct Image {
    int freed = 0;
};
int failures = 0, frees = 0;
void check(bool ok, const char* what) {
    if (!ok) failures++, std::printf("image_release: %s\n", what);
}
void release(std::vector<std::shared_ptr<Image>>& dead) {
    release_images(dead, [](Image& i) { i.freed++, frees++; });
}

}  // namespace

int main() {
    std::vector<std::shared_ptr<Image>> dead;
    dead.push_back(std::make_shared<Image>()), dead.push_back(nullptr);
    release(dead);
    check(frees == 1 && dead.empty(), "an image of one texture is freed");

    // Two textures shared it and went away in the same round: neither was freed before.
    frees = 0;
    auto shared = std::make_shared<Image>();
    std::weak_ptr<Image> watch = shared;
    dead.push_back(shared), dead.push_back(std::move(shared));
    release(dead);
    check(frees == 1 && watch.expired(), "an image that is there twice is freed once");

    // One of two textures is still there: freed with that one, later.
    frees = 0;
    auto living = std::make_shared<Image>();
    dead.push_back(living);
    release(dead);
    check(frees == 0 && living.use_count() == 1, "an image still in use stays");
    dead.push_back(std::move(living));
    release(dead);
    check(frees == 1, "and is freed with the last texture");
    return failures != 0;
}
