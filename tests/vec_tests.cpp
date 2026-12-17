// porta::Vec3: arithmetic, products, length and normalisation.
#include "porta/image.hpp"
#include "porta/vec.hpp"

#include <cmath>
#include <cstdio>

namespace {

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

bool same(const porta::Vec3& a, const porta::Vec3& b) {
    const float eps = 1e-6f;
    return std::fabs(a.x - b.x) < eps && std::fabs(a.y - b.y) < eps && std::fabs(a.z - b.z) < eps;
}

} // namespace

int main() {
    std::printf("vec tests\n");

    const porta::Vec3 a{1, 2, 3};
    const porta::Vec3 b{4, -5, 6};
    check(same(porta::Vec3(), {0, 0, 0}), "a default vector is zero");
    const porta::Vec4 four;
    check(four.x == 0 && four.y == 0 && four.z == 0 && four.w == 0, "a default four-component vector is zero");

    porta::Image image;
    check(!image.valid(), "an empty image is not valid");
    image.width = 2;
    image.height = 3;
    image.rgba.assign(2 * 3 * 4, 0);
    check(image.valid(), "an image with four bytes a pixel is valid");
    image.rgba.pop_back();
    check(!image.valid(), "one whose bytes do not match its size is not");

    check(same(a + b, {5, -3, 9}) && same(a - b, {-3, 7, -3}), "sum and difference");
    check(same(a * 2.0f, {2, 4, 6}), "scaling");
    check(porta::dot(a, b) == 12.0f, "dot product");
    check(same(porta::cross({1, 0, 0}, {0, 1, 0}), {0, 0, 1}), "x cross y is z");
    check(porta::length({3, 4, 0}) == 5.0f, "length");
    check(same(porta::normalize({0, 0, 9}), {0, 0, 1}), "normalize gives unit length");
    check(same(porta::normalize({0, 0, 0}), {0, 0, 0}), "a zero vector stays zero");

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
