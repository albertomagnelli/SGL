# Mathematics API

`SGL/Mathematics.hpp` contains the scalar, geometry, interpolation and complex-number helpers. All free functions live in namespace `SGL`; `namespace sg = SGL;` remains as a compatibility alias for code from the original sources.

## Scalar helpers

`min`, `max`, `clamp`, `euclideanModulo`, `lerp`, `lerpRange`, `damp`, `pingpong`, `smoothstep`, `ld`, `round2`, `floor2`, `fract`, `map`, `norm`, `sgn`, `ggT`, `kgV`, `radian2Degree`, `degree2Radian`.

`lerp(x, y, t)` interpolates between two values. The former overload `lerp(norm, min, max)` had the same signature and was ambiguous; it is now **`lerpRange(norm, min, max)`**. `euclideanModulo(n, 0)` returns `n` instead of dividing by zero. `fract` uses `floor`, so negative inputs are handled correctly. `ggT`/`kgV` are iterative, handle zero and avoid the obvious overflow in `kgV`.

## Geometry

`centroid`, `sphereFrom`, `distancePointLine`, `lineFacet`, `rotate`, `reflect`, `circumCircle`, `innerCircle`, `planeFromNormalAndPoint`, `makePlane`, `intersectPlaneLineSegment`, `intersectPlaneLine`, `intersectPlaneRay`.

Degenerate input (empty point cloud, collinear/coplanar sphere points, zero-length lines, coincident plane points) returns neutral values instead of NaN or division by zero. Ray/plane intersection rejects rays pointing away from the plane.

## Rays and picking

`calcPickRay`, `rayIntersectsPlane`, `rayIntersectsSphere`, `rayIntersectsTriangle`, `rayIntersectsBoundingBox`.

Ray directions are normalized internally. `calcPickRay` unprojects the near-plane point correctly (perspective divide) and transforms the direction by the inverse view matrix without applying translation. The bounding-box test normalizes the model axes and handles scaled transforms.

## Interpolation and curves

`linearInterpolate`, `cosineInterpolate`, `cubicInterpolate`, `hermiteInterpolate`, `quadraticBezier`, `quadraticBezier2`, `cubicBezier` (2D and 3D where available), `quatSlerp`.

`hermiteInterpolate` was declared but never defined; it is now implemented. `quadraticBezier2` now passes through its control point at `t = 0.5`. `quatSlerp` uses a practical near-equal threshold and normalizes its result.

## Math/physics and utilities

`phillips`, `fresnel`, `generateUUID`, `Complex<T>` with `DComplex`/`FComplex`, `Exception` and its subclasses, `_PI`/`_E` user-defined literals and the `GRAVITY_*` constants.

`generateUUID()` is thread-safe and produces standard v4 UUIDs. `Complex::abs()`/`arg()` are const, division by zero returns a zero complex value, and `Exception` has a virtual destructor for polymorphic use.

## Tests

`tests/test_mathematics.cpp` covers 147 assertions in 8 cases: scalar edge cases, exceptions, centroids/spheres, interpolation/curves, ray/plane/box intersections, segment/distance helpers, transforms/circles/physics and UUID/complex numbers. The full core suite also passes under AddressSanitizer and UndefinedBehaviorSanitizer with leak detection enabled.
