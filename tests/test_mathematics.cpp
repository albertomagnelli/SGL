//
// Tests for the integrated SGL mathematics helpers.
//
#include <catch_amalgamated.hpp>

#include <SGL/Mathematics.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace SGL;

namespace
{
    constexpr f32 kTolerance = 1e-4f;

    void checkVec(const glm::vec3& actual, const glm::vec3& expected)
    {
        CHECK(actual.x == Catch::Approx(expected.x).margin(kTolerance));
        CHECK(actual.y == Catch::Approx(expected.y).margin(kTolerance));
        CHECK(actual.z == Catch::Approx(expected.z).margin(kTolerance));
    }
}

TEST_CASE("Scalar helpers handle normal and degenerate input", "[math]")
{
    CHECK(min(3, 5) == 3);
    CHECK(max(3, 5) == 5);
    CHECK(clamp(5, 0, 3) == 3);
    CHECK(clamp(-1, 0, 3) == 0);
    CHECK(lerp(0.0, 10.0, 0.25) == Catch::Approx(2.5));
    CHECK(euclideanModulo(-1, 3) == 2);
    CHECK(euclideanModulo(1, 0) == 1);
    CHECK(pingpong(3, 2) == 1);
    CHECK(pingpong(0, 2) == 0);
    CHECK(smoothstep(5.0, 0.0, 10.0) == Catch::Approx(0.5));
    CHECK(smoothstep(-1.0, 0.0, 10.0) == 0.0);
    CHECK(smoothstep(11.0, 0.0, 10.0) == 1.0);
    CHECK(ld(8u) == 3);
    CHECK(ld(8.0) == Catch::Approx(3.0));
    CHECK(round2(-1.6) == -2);
    CHECK(round2(1.6) == 2);
    CHECK(floor2(-1.2) == -2);
    CHECK(fract(-1.25) == Catch::Approx(0.75));
    CHECK(map(5.0, 0.0, 10.0, 0.0, 100.0) == Catch::Approx(50.0));
    CHECK(norm(5.0, 0.0, 10.0) == Catch::Approx(0.5));
    CHECK(lerpRange(0.5, 0.0, 10.0) == Catch::Approx(5.0));
    CHECK(sgn(-3) == -1);
    CHECK(sgn(0) == 0);
    CHECK(sgn(3) == 1);
    CHECK(ggT(12, 8) == 4);
    CHECK(ggT(0, 5) == 5);
    CHECK(ggT(5, 0) == 5);
    CHECK(ggT(0, 0) == 0);
    CHECK(kgV(4, 6) == 12);
    CHECK(kgV(0, 5) == 0);
    CHECK(radian2Degree(kPi) == Catch::Approx(180.0).margin(1e-9));
    CHECK(degree2Radian(180.0) == Catch::Approx(kPi).margin(1e-9));
}

TEST_CASE("Exceptions carry their messages", "[math]")
{
    const IllegalArgumentException illegal("bad value", "42");
    CHECK(illegal.getMessage() == "bad value");
    CHECK(illegal.getIllegalArgument() == "42");

    const IndexOutOfBoundsException bounds("outside", 0, 9, 12);
    CHECK(bounds.getExpectedMin() == 0);
    CHECK(bounds.getExpectedMax() == 9);
    CHECK(bounds.getFoundIndex() == 12);

    const InvalidOperationException operation("not allowed");
    CHECK(operation.getMessage() == "not allowed");
}

TEST_CASE("Centroids and spheres", "[math]")
{
    const std::vector<glm::vec3> points{glm::vec3{0.0f}, glm::vec3{2.0f}, glm::vec3{4.0f}};
    checkVec(centroid(points), glm::vec3{2.0f});
    checkVec(centroid(std::vector<glm::vec3>{}), glm::vec3{0.0f});
    checkVec(centroid(glm::vec3{0.0f}, glm::vec3{3.0f}, glm::vec3{6.0f}), glm::vec3{3.0f});

    const auto [center, radius] = sphereFrom(glm::vec3{1.0f, 0.0f, 0.0f},
                                              glm::vec3{0.0f, 1.0f, 0.0f},
                                              glm::vec3{-1.0f, 0.0f, 0.0f});
    checkVec(center, glm::vec3{0.0f});
    CHECK(radius == Catch::Approx(1.0f).margin(kTolerance));

    const auto [degenerateCenter, degenerateRadius] =
        sphereFrom(glm::vec3{0.0f}, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{2.0f, 0.0f, 0.0f});
    checkVec(degenerateCenter, glm::vec3{0.0f});
    CHECK(degenerateRadius == 0.0f);

    const auto [sphereCenter4, sphereRadius4] =
        sphereFrom(glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{-1.0f, 0.0f, 0.0f},
                   glm::vec3{0.0f, 1.0f, 0.0f}, glm::vec3{0.0f, 0.0f, 1.0f});
    CHECK(sphereRadius4 > 0.0f);
    CHECK(std::isfinite(sphereCenter4.x));
}

TEST_CASE("Interpolation and curves", "[math]")
{
    CHECK(linearInterpolate(0.0, 10.0, 0.25) == Catch::Approx(2.5));
    CHECK(cosineInterpolate(0.0, 10.0, 0.0) == Catch::Approx(0.0));
    CHECK(cosineInterpolate(0.0, 10.0, 1.0) == Catch::Approx(10.0));
    CHECK(cubicInterpolate(0.0, 1.0, 2.0, 3.0, 0.0) == Catch::Approx(1.0));
    CHECK(cubicInterpolate(0.0, 1.0, 2.0, 3.0, 1.0) == Catch::Approx(2.0));
    CHECK(hermiteInterpolate(0.0, 1.0, 2.0, 3.0, 0.0, 0.0, 0.0) == Catch::Approx(1.0));
    CHECK(hermiteInterpolate(0.0, 1.0, 2.0, 3.0, 1.0, 0.0, 0.0) == Catch::Approx(2.0));

    glm::vec2 result2{};
    const glm::vec2 p0{0.0f, 0.0f}, p1{2.0f, 2.0f}, p2{4.0f, 0.0f};
    quadraticBezier(p0, p1, p2, 0.0f, result2);
    checkVec(glm::vec3(result2, 0.0f), glm::vec3{0.0f, 0.0f, 0.0f});
    quadraticBezier2(p0, p1, p2, 0.5f, result2);
    CHECK(result2.x == Catch::Approx(p1.x).margin(kTolerance));
    CHECK(result2.y == Catch::Approx(p1.y).margin(kTolerance));
    cubicBezier(p0, p1, p2, glm::vec2{6.0f, 2.0f}, 1.0f, result2);
    CHECK(result2.x == Catch::Approx(6.0f).margin(kTolerance));

    glm::vec3 result3{};
    quadraticBezier(glm::vec3{0.0f}, glm::vec3{2.0f}, glm::vec3{4.0f}, 0.0f, result3);
    checkVec(result3, glm::vec3{0.0f});
    cubicBezier(glm::vec3{0.0f}, glm::vec3{2.0f}, glm::vec3{4.0f}, glm::vec3{6.0f}, 1.0f, result3);
    checkVec(result3, glm::vec3{6.0f});

    glm::quat slerpResult{};
    quatSlerp(glm::quat{1.0f, 0.0f, 0.0f, 0.0f},
              glm::quat{1.0f, 0.0f, 0.0f, 0.0f}, 0.5f, slerpResult);
    CHECK(slerpResult.w == Catch::Approx(1.0f).margin(kTolerance));
}

TEST_CASE("Ray, plane and box intersections", "[math]")
{
    glm::vec3 hit{};
    CHECK(rayIntersectsPlane(glm::vec3{0.0f, 0.0f, 5.0f}, glm::vec3{0.0f, 0.0f, -1.0f},
                             glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f}, hit));
    checkVec(hit, glm::vec3{0.0f});
    CHECK_FALSE(rayIntersectsPlane(glm::vec3{0.0f}, glm::vec3{1.0f, 0.0f, 0.0f},
                                   glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f}, hit));
    CHECK_FALSE(rayIntersectsPlane(glm::vec3{0.0f, 0.0f, -5.0f}, glm::vec3{0.0f, 0.0f, -1.0f},
                                   glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f}, hit));

    glm::vec3 nearPoint{}, farPoint{};
    CHECK(rayIntersectsSphere(glm::vec3{0.0f, 0.0f, 5.0f}, glm::vec3{0.0f, 0.0f, -2.0f},
                              glm::vec3{0.0f}, 1.0f, nearPoint, farPoint));
    checkVec(nearPoint, glm::vec3{0.0f, 0.0f, 1.0f});
    checkVec(farPoint, glm::vec3{0.0f, 0.0f, -1.0f});
    CHECK_FALSE(rayIntersectsSphere(glm::vec3{0.0f, 0.0f, 5.0f}, glm::vec3{0.0f, 0.0f, 1.0f},
                                    glm::vec3{0.0f}, 1.0f, nearPoint, farPoint));

    CHECK(rayIntersectsTriangle(glm::vec3{0.25f, 0.25f, 5.0f}, glm::vec3{0.0f, 0.0f, -1.0f},
                                glm::vec3{0.0f, 0.0f, 0.0f}, glm::vec3{1.0f, 0.0f, 0.0f},
                                glm::vec3{0.0f, 1.0f, 0.0f}, hit));
    CHECK_FALSE(rayIntersectsTriangle(glm::vec3{5.0f, 5.0f, 5.0f}, glm::vec3{0.0f, 0.0f, -1.0f},
                                      glm::vec3{0.0f, 0.0f, 0.0f}, glm::vec3{1.0f, 0.0f, 0.0f},
                                      glm::vec3{0.0f, 1.0f, 0.0f}, hit));

    float distance = 0.0f;
    CHECK(rayIntersectsBoundingBox(glm::vec3{0.0f, 0.0f, 5.0f}, glm::vec3{0.0f, 0.0f, -1.0f},
                                   glm::vec3{-1.0f}, glm::vec3{1.0f}, glm::mat4{1.0f}, distance));
    CHECK(distance == Catch::Approx(4.0f).margin(kTolerance));
    CHECK_FALSE(rayIntersectsBoundingBox(glm::vec3{5.0f, 5.0f, 5.0f}, glm::vec3{0.0f, 0.0f, -1.0f},
                                         glm::vec3{-1.0f}, glm::vec3{1.0f}, glm::mat4{1.0f}, distance));
}

TEST_CASE("Segment, plane and distance helpers", "[math]")
{
    glm::vec3 closestOut{};
    const auto [distance, closest] = distancePointLine(glm::vec3{0.0f, 1.0f, 0.0f},
                                                       glm::vec3{0.0f}, glm::vec3{2.0f, 0.0f, 0.0f},
                                                       closestOut);
    CHECK(distance == Catch::Approx(1.0f).margin(kTolerance));
    checkVec(closest, glm::vec3{0.0f});

    glm::vec3 degenerateOut{};
    const auto degenerate = distancePointLine(glm::vec3{1.0f}, glm::vec3{0.0f}, glm::vec3{0.0f},
                                              degenerateOut);
    CHECK(std::get<0>(degenerate) == Catch::Approx(std::sqrt(3.0f)).margin(kTolerance));

    glm::vec3 hit{};
    CHECK(lineFacet(glm::vec3{0.25f, 0.25f, 5.0f}, glm::vec3{0.25f, 0.25f, -1.0f},
                    glm::vec3{0.0f}, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.0f, 1.0f, 0.0f}, &hit));
    CHECK_FALSE(lineFacet(glm::vec3{5.0f, 5.0f, 5.0f}, glm::vec3{5.0f, 5.0f, -1.0f},
                          glm::vec3{0.0f}, glm::vec3{1.0f, 0.0f, 0.0f}, glm::vec3{0.0f, 1.0f, 0.0f}, &hit));

    const glm::vec4 plane = makePlane(glm::vec3{0.0f, 0.0f, 2.0f},
                                      glm::vec3{1.0f, 0.0f, 2.0f},
                                      glm::vec3{0.0f, 1.0f, 2.0f});
    CHECK(std::abs(plane.z) == Catch::Approx(1.0f).margin(kTolerance));
    CHECK(intersectPlaneLineSegment(plane, glm::vec3{0.0f, 0.0f, 0.0f},
                                    glm::vec3{0.0f, 0.0f, 4.0f}, hit));
    CHECK_FALSE(intersectPlaneLineSegment(plane, glm::vec3{0.0f, 0.0f, 0.0f},
                                          glm::vec3{0.0f, 0.0f, 1.0f}, hit));
    CHECK(intersectPlaneRay(plane, glm::vec3{0.0f}, glm::vec3{0.0f, 0.0f, 1.0f}, hit));
    CHECK_FALSE(intersectPlaneRay(plane, glm::vec3{0.0f}, glm::vec3{0.0f, 0.0f, -1.0f}, hit));
    const glm::vec4 planeEquation =
        planeFromNormalAndPoint(glm::vec3{0.0f, 0.0f, 1.0f}, glm::vec3{0.0f, 0.0f, 2.0f});
    CHECK(planeEquation.w == Catch::Approx(-2.0f).margin(kTolerance));
}

TEST_CASE("Transforms, circles and physical helpers", "[math]")
{
    const glm::mat4 rotation = rotate(glm::vec3{0.0f}, glm::vec3{0.0f, 0.0f, 1.0f}, 90.0f);
    checkVec(glm::vec3(rotation * glm::vec4{1.0f, 0.0f, 0.0f, 1.0f}),
             glm::vec3{0.0f, 1.0f, 0.0f});

    const glm::mat4 reflection = reflect(glm::vec3{0.0f}, glm::vec3{1.0f, 0.0f, 0.0f},
                                         glm::vec3{0.0f, 1.0f, 0.0f});
    checkVec(glm::vec3(reflection * glm::vec4{0.0f, 0.0f, 1.0f, 1.0f}),
             glm::vec3{0.0f, 0.0f, -1.0f});

    const auto [circumCenter, circumRadius] =
        circumCircle(glm::vec2{0.0f}, glm::vec2{2.0f, 0.0f}, glm::vec2{0.0f, 2.0f});
    CHECK(circumCenter.x == Catch::Approx(1.0f).margin(kTolerance));
    CHECK(circumCenter.y == Catch::Approx(1.0f).margin(kTolerance));
    CHECK(circumRadius == Catch::Approx(std::sqrt(2.0)).margin(kTolerance));

    const auto [innerCenter, innerRadius] =
        innerCircle(glm::vec2{0.0f}, glm::vec2{2.0f, 0.0f}, glm::vec2{0.0f, 2.0f});
    CHECK(innerCenter.x == Catch::Approx(innerRadius).margin(kTolerance));
    CHECK(innerCenter.y == Catch::Approx(innerRadius).margin(kTolerance));
    CHECK(innerRadius > 0.0f);

    const auto projection = glm::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f);
    const glm::mat4 view{1.0f};
    glm::vec2 mouse{0.0f, 0.0f};
    const glm::vec3 ray = calcPickRay(800.0f, 600.0f, mouse,
                                      const_cast<glm::mat4&>(projection),
                                      const_cast<glm::mat4&>(view));
    CHECK(ray.z < 0.0f);
    CHECK(std::isfinite(ray.x));

    CHECK(std::isfinite(phillips(glm::vec2{0.1f, 0.1f}, glm::vec2{1.0f, 0.0f}, 10.0f, 0.01f)));
    CHECK(phillips(glm::vec2{0.0f}, glm::vec2{1.0f, 0.0f}, 10.0f, 0.01f) == 0.0f);
    CHECK(fresnel(0.0f, 1.0f, 1.33f) == Catch::Approx(0.0204).margin(0.001));
    CHECK(fresnel(glm::radians(89.0f), 1.33f, 1.0f) == 1.0f);
}

TEST_CASE("UUIDs and complex numbers", "[math]")
{
    const UUID first = generateUUID();
    const UUID second = generateUUID();
    CHECK(first.size() == 36);
    CHECK(second.size() == 36);
    CHECK(first != second);
    CHECK(first[8] == '-');
    CHECK(first[13] == '-');
    CHECK(first[14] == '4');
    CHECK(first[18] == '-');
    CHECK(std::string("89ab").find(first[19]) != std::string::npos);
    CHECK(first[23] == '-');

    const DComplex a{2.0, 3.0};
    const DComplex b{1.0, -1.0};
    CHECK((a + b).real == 3.0);
    CHECK((a + b).imag == 2.0);
    CHECK((a - b).real == 1.0);
    CHECK((a * b).real == 5.0);
    CHECK((a * b).imag == 1.0);
    CHECK((a / b).real == Catch::Approx(-0.5).margin(1e-9));
    CHECK(a.abs() == Catch::Approx(std::sqrt(13.0)).margin(1e-9));
    CHECK(a.arg() == Catch::Approx(std::atan2(3.0, 2.0)).margin(1e-9));
    CHECK(a.conj().imag == -3.0);
    CHECK(a.toString() == "2 + 3i");
    CHECK((a / DComplex{}).real == 0.0);
}
