#include <pixelux/application.hpp>
#include <stdexcept>

namespace px {
void Context::setResolution(int w, int h) {
    if (!validResolution({w,h})) throw std::invalid_argument("Unsupported canvas dimensions");
    resolution = {w,h};
}
} // namespace px
