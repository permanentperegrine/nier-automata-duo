// Which of the images in the grave (nvn_frames.cpp) are freed: those that no texture holds any more. Two textures over the same
// storage share one image (image_of, nvn_image.cpp), so an image can be in the grave while another texture still uses it, or more
// than once at the same time. GpuImage frees nothing by itself: an image whose last reference goes away anywhere else stays in
// the GPU's memory until the process ends.
// No dependency on the runtime: tests/image_release_test.cpp.
#pragma once

#include <memory>
#include <vector>

namespace nx::nvn {

// Gives up the references in `dead` one by one; `destroy` gets each image whose last one is among them, once.
template <typename Image, typename Destroy>
void release_images(std::vector<std::shared_ptr<Image>>& dead, Destroy destroy) {
    for (std::shared_ptr<Image>& image : dead) {
        if (image && image.use_count() == 1) destroy(*image);
        image.reset();  // before the next: it may be the same image
    }
    dead.clear();
}

}  // namespace nx::nvn
