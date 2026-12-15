//
// Tests for the Rectangle helpers in the gfx module.
//
#include <catch_amalgamated.hpp>

#include <SGL/Geometry.hpp>

using namespace SGL;

TEST_CASE("Rectangle geometry helpers", "[gfx][geometry]")
{
    const Rectangle rect{10.0f, 20.0f, 30.0f, 40.0f};
    CHECK(rect.getLeft() == Catch::Approx(10.0f));
    CHECK(rect.getTop() == Catch::Approx(20.0f));
    CHECK(rect.getRight() == Catch::Approx(40.0f));
    CHECK(rect.getBottom() == Catch::Approx(60.0f));
    CHECK(rect.getCenter() == vec2{25.0f, 40.0f});
    CHECK_FALSE(rect.isEmpty());
    CHECK(rect.contains(vec2{25.0f, 40.0f}));
    CHECK_FALSE(rect.contains(vec2{0.0f, 0.0f}));

    const Rectangle other{30.0f, 40.0f, 30.0f, 40.0f};
    CHECK(rect.overlaps(other));
    CHECK(rect.overlapArea(other) == Catch::Approx(200.0f));
    CHECK(rect.intersection(other) == Rectangle{30.0f, 40.0f, 10.0f, 20.0f});
    CHECK(rect.united(other) == Rectangle{10.0f, 20.0f, 50.0f, 60.0f});

    CHECK(RectangleFromCorners(vec2{5.0f, 7.0f}, vec2{1.0f, 2.0f}) ==
          Rectangle{1.0f, 2.0f, 4.0f, 5.0f});
    CHECK(RectangleFromSize(vec2{3.0f, 4.0f}, vec2{5.0f, 6.0f}) ==
          Rectangle{3.0f, 4.0f, 5.0f, 6.0f});
    CHECK(Rectangle{}.isEmpty());
}
