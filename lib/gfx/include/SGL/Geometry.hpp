#pragma once

// ─────────────────────────────────────────────────────────────────────────────
// Rectangle with collision and rotation. Public interface of this header:
//
//   Rectangle, getPosition, getSize, getCenter, getLeft
//   getTop, getRight, getBottom, isEmpty, contains
//   containsStrict, overlaps, intersection, united, overlapArea
//   equals, containsRotated, OverlapsRotated, cornerRotated, rotate
//   RectangleFromCorners, RectangleFromSize
//
// Example:
//
//   Rectangle box{10, 10, 100, 60};
//   bool hit = box.contains({50.0f, 40.0f});
//   Rectangle cut = box.intersection(other);
// ─────────────────────────────────────────────────────────────────────────────

// ─────────────────────────────────────────────────────────────────────────────
// sgl · Geometry
//
// The library's rectangle type (x, y, width, height in pixels) and helpers.
// The implementation is in Geometry.cpp.
//
// Coordinates are pixel centers: (0,0) is the center of the top-left pixel,
// y points downward. A rectangle covers exactly width*height pixels with
// width/height, i.e. x .. x+width-1.
//
// Conventions: methods camelCase, free functions capitalized,
// bool getters with "is", members "m_".
//
// Example:
//
//   const Rectangle rahmen = RectangleFromCorners({20, 10}, {80, 50});
//   const bool hit = rahmen.contains({50.0f, 40.0f});
// ─────────────────────────────────────────────────────────────────────────────

#include <SGL/Types.hpp>

namespace SGL {

// Rectangle in pixels (as in raylib): top-left corner plus size
struct Rectangle {
    f32 x{0.0f};
    f32 y{0.0f};
    f32 width{0.0f};
    f32 height{0.0f};

    constexpr Rectangle() = default;
    // not constexpr because the definition is in Geometry.cpp
    Rectangle(f32 positionX, f32 positionY, f32 rectangleWidth, f32 rectangleHeight);

    bool operator==(const Rectangle&) const = default;

    [[nodiscard]] vec2 getPosition() const;
    [[nodiscard]] vec2 getSize() const;
    [[nodiscard]] vec2 getCenter() const;

    [[nodiscard]] f32 getLeft() const;
    [[nodiscard]] f32 getTop() const;
    [[nodiscard]] f32 getRight() const;
    [[nodiscard]] f32 getBottom() const;

    // no content (width or height zero/negative)
    [[nodiscard]] bool isEmpty() const;

    // ── Collision ────────────────────────────────────────────────────────────
    // Point in the rectangle; the edge counts
    [[nodiscard]] bool contains(const vec2& point) const;
    // Point strictly inside; the edge does not count
    [[nodiscard]] bool containsStrict(const vec2& point) const;
    // another rectangle lies completely inside (edges may touch)
    [[nodiscard]] bool contains(const Rectangle& other) const;
    // Overlap of two axis-aligned rectangles; mere touching at an
    // edge does not count as an overlap
    [[nodiscard]] bool overlaps(const Rectangle& other) const;
    // Intersection area; empty rectangle if there is none
    [[nodiscard]] Rectangle intersection(const Rectangle& other) const;
    // smallest rectangle enclosing both
    [[nodiscard]] Rectangle united(const Rectangle& other) const;
    // area of the overlap in pixels
    [[nodiscard]] f32 overlapArea(const Rectangle& other) const;
    // same position and size (with tolerance since f32 is used)
    [[nodiscard]] bool equals(const Rectangle& other, f32 tolerance = 1e-4f) const;

    // ── Rotated rectangles ───────────────────────────────────────────────────
    // Point in the rectangle rotated about "origin" (relative to the top-left corner)
    [[nodiscard]] bool containsRotated(const vec2& point, const vec2& origin,
                                       f32 rotationDegrees) const;
    // Overlap of two rotated rectangles (separating axis test, SAT).
    // Both rectangles are rotated about their own origin.
    [[nodiscard]] static bool OverlapsRotated(const Rectangle& a, const vec2& aOrigin,
                                              f32 aRotation, const Rectangle& b,
                                              const vec2& bOrigin, f32 bRotation);
    // Corner 0..3 (0 = top-left, then clockwise in screen coordinates)
    [[nodiscard]] vec2 cornerRotated(i32 index, const vec2& origin, f32 rotationDegrees) const;
    // Rotation about the origin (degrees, positive values counterclockwise in
    // the mathematical sense – clockwise in screen coordinates)
    [[nodiscard]] static vec2 Rotate(const vec2& point, f32 degrees);
};

// Rectangle from any two corner points; the corners are sorted so that
// width/height are never negative.
[[nodiscard]] Rectangle RectangleFromCorners(const vec2& first, const vec2& second);

// Rectangle from position and size (vec2 version of Rectangle{x, y, w, h}).
[[nodiscard]] Rectangle RectangleFromSize(const vec2& position, const vec2& size);

}  // namespace SGL
