#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>

#include <SGL/Mathematics.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace SGL {

  glm::vec3 centroid(const std::vector<glm::vec3> &p) {
    glm::vec3 sum(0.0f, 0.0f, 0.0f);

    const usize n = p.size();
    if (n == 0)
    {
      return glm::vec3{0.0f};
    }

    for (usize i = 0; i < n; i++) {
      sum.x += p[i].x;
      sum.y += p[i].y;
      sum.z += p[i].z;
    }
    sum /= n;

    return (sum);
  }

  glm::vec3 centroid(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3) {
    return ((p1 + p2 + p3) / 3.0f);
  }

  std::tuple<glm::vec3, f32> sphereFrom(const glm::vec3 &A, const glm::vec3 &B, const glm::vec3 &C) {
    const glm::vec3 a = B - A;
    const glm::vec3 b = C - A;

    const f32 d = 2.0f * glm::dot(glm::cross(a, b), glm::cross(a, b));
    if (std::abs(d) < M_FEPS)
    {
      return std::tuple{A, 0.0f};
    }

    const glm::vec3 o = (glm::dot(b, b) * glm::cross(glm::cross(a, b), a) +
                   glm::dot(a, a) * glm::cross(b, glm::cross(a, b))) / d;

    return std::tuple{A + o, glm::length(o)};
  }

  std::tuple<glm::vec3, f32>
  sphereFrom(const glm::vec3 &A, const glm::vec3 &B, const glm::vec3 &C, const glm::vec3 &D) {
    const glm::vec3 a = B - A;
    const glm::vec3 b = C - A;
    const glm::vec3 c = D - A;

    const f32 d = 2.0f * glm::determinant(glm::mat3(a.x, a.y, a.z,
                                                      b.x, b.y, b.z,
                                                      c.x, c.y, c.z));
    if (std::abs(d) < M_FEPS)
    {
      return std::tuple{A, 0.0f};
    }

    glm::vec3 o = (glm::dot(c, c) * glm::cross(a, b) +
                   glm::dot(b, b) * glm::cross(c, a) +
                   glm::dot(a, a) * glm::cross(b, c)) / d;
    return std::tuple{A + o, glm::length(o)};
  }

  bool rayIntersectsPlane(const glm::vec3 &rayOrigin,
                          const glm::vec3 &rayDirection,
                          const glm::vec3 &planeNormal,
                          const glm::vec3 &planePoint,
                          glm::vec3 &outIntersectionPoint) {

    if (glm::length(rayDirection) < M_FEPS || glm::length(planeNormal) < M_FEPS)
    {
      return false;
    }
    const glm::vec3 nRayDirection = glm::normalize(rayDirection);
    const glm::vec3 nPlaneNormal = glm::normalize(planeNormal);

    /* Winkel zwischen Strahlrichtung und Ebenennormale berechnen */
    /* falls der Winkel nahe 0 ist,
     * dann sind Ebene und Strahlrichtung 90° zueinander und es gibt keinen
     * Schnittpunkt
     */
    if (const f32 alpha = glm::dot(nPlaneNormal, nRayDirection); std::abs(alpha) > M_FEPS) {
      const glm::vec3 rop0 = planePoint - rayOrigin;
      const f32 beta = glm::dot(rop0, nPlaneNormal);
      const f32 t = beta / alpha;
      outIntersectionPoint = rayOrigin + nRayDirection * t;
      return (t >= 0);
    }

    return false;
  }

  bool rayIntersectsSphere(const glm::vec3 &rayOrigin,
                           const glm::vec3 &rayDirection,
                           const glm::vec3 &sphereCenter,
                           const f32 radius,
                           glm::vec3 &firstIntersectionPoint,
                           glm::vec3 &secondIntersectionPoint) {
    if (radius <= 0.0f || glm::length(rayDirection) < M_FEPS)
    {
      return false;
    }
    const glm::vec3 direction = glm::normalize(rayDirection);
    const glm::vec3 originToCenter = sphereCenter - rayOrigin;
    const f32 centerDistanceSquared = glm::dot(originToCenter, originToCenter);
    const f32 projection = glm::dot(originToCenter, direction);
    const f32 discriminant = radius * radius - (centerDistanceSquared - projection * projection);
    if (discriminant < 0.0f)
    {
      return false;
    }

    const f32 root = std::sqrt(discriminant);
    const f32 near = projection - root;
    const f32 far = projection + root;
    if (far < 0.0f)
    {
      return false;
    }
    firstIntersectionPoint = rayOrigin + direction * std::max(near, 0.0f);
    secondIntersectionPoint = rayOrigin + direction * far;
    return true;
  }

  bool rayIntersectsTriangle(const glm::vec3 &rayOrigin,
                             const glm::vec3 &rayDirection,
                             const glm::vec3 &triangleVertex1,
                             const glm::vec3 &triangleVertex2,
                             const glm::vec3 &triangleVertex3,
                             glm::vec3 &outIntersectionPoint) {

    if (glm::length(rayDirection) < M_FEPS)
    {
      return false;
    }
    auto vertex0 = triangleVertex1;
    auto vertex1 = triangleVertex2;
    auto vertex2 = triangleVertex3;
    const glm::vec3 direction = glm::normalize(rayDirection);

    glm::vec3 edge1, edge2, h, s, q;
    f32 a, f, u, v;

    edge1 = vertex1 - vertex0;
    edge2 = vertex2 - vertex0;

    h = glm::cross(direction, edge2);
    a = glm::dot(edge1, h);
    if (a > -M_FEPS && a < M_FEPS)
      return false;

    f = 1.0f / a;
    s = rayOrigin - vertex0;
    u = f * glm::dot(s, h);
    if (u < 0.0 || u > 1.0)
      return false;

    q = glm::cross(s, edge1);
    v = f * glm::dot(direction, q);
    if (v < 0.0 || u + v > 1.0)
      return false;

    f32 t = f * glm::dot(edge2, q);
    if (t > M_FEPS && t < 1 / M_FEPS) {
      outIntersectionPoint = rayOrigin + direction * t;
      return true;
    } else
      return false;
  }

  [[maybe_unused]] void quatSlerp(const glm::quat &from, const glm::quat &to, f32 t, glm::quat &res) {
    f32  to1[4];
    f64 scale0, scale1;
    // calc cosine
    f64 cosom = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w;
    // adjust signs (if necessary)
    if (cosom < 0.0) {
      cosom = -cosom;
      to1[0] = -to.x;
      to1[1] = -to.y;
      to1[2] = -to.z;
      to1[3] = -to.w;
    } else {
      to1[0] = to.x;
      to1[1] = to.y;
      to1[2] = to.z;
      to1[3] = to.w;
    }
    // calculate coefficients
    if ((1.0 - cosom) > 1e-6) {
      // standard case (slerp)
      const f64 omega = std::acos(cosom);
      f64 sinom = std::sin(omega);
      scale0       = std::sin((1.0 - t) * omega) / sinom;
      scale1       = std::sin(t * omega) / sinom;
    } else {
      // "from" and "to" quaternions are very close
      //  ... so we can do a linear interpolation
      scale0 = 1.0 - t;
      scale1 = t;
    }
    // calculate final values
    res.x = static_cast<f32>(scale0 * from.x + scale1 * to1[0]);
    res.y = static_cast<f32>(scale0 * from.y + scale1 * to1[1]);
    res.z = static_cast<f32>(scale0 * from.z + scale1 * to1[2]);
    res.w = static_cast<f32>(scale0 * from.w + scale1 * to1[3]);
    res = glm::normalize(res);
  }

  bool
  lineFacet(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &pa, const glm::vec3 &pb, const glm::vec3 &pc,
            glm::vec3 *p) {
    f64 d;
    f64 a1, a2, a3;
    f64 total, denom, mu;
    glm::vec3 n, pa1, pa2, pa3;

    /* Make sure the arguments are OK */
    if (glm::length(p1 - p2) < M_FEPS)
      return (false);
    if (glm::length(pa - pb) < M_FEPS ||
        glm::length(pb - pc) < M_FEPS ||
        glm::length(pc - pa) < M_FEPS)
      return (false);

    /* Calculate the parameters for the plane */
    n.x = (pb.y - pa.y) * (pc.z - pa.z) - (pb.z - pa.z) * (pc.y - pa.y);
    n.y = (pb.z - pa.z) * (pc.x - pa.x) - (pb.x - pa.x) * (pc.z - pa.z);
    n.z = (pb.x - pa.x) * (pc.y - pa.y) - (pb.y - pa.y) * (pc.x - pa.x);
    if (ABS(n.x) < M_FEPS && ABS(n.y) < M_FEPS && ABS(n.z) < M_FEPS)
      return (false);
    n = glm::normalize(n);
    d = -n.x * pa.x - n.y * pa.y - n.z * pa.z;

    /* Calculate the position on the line that intersects the plane */
    denom = n.x * (p2.x - p1.x) + n.y * (p2.y - p1.y) + n.z * (p2.z - p1.z);
    if (ABS(denom) < M_FEPS)         /* Line and plane don't intersect */
      return (false);
    mu = -(d + n.x * p1.x + n.y * p1.y + n.z * p1.z) / denom;
    p->x = static_cast<f32>(p1.x + mu * (p2.x - p1.x));
    p->y = static_cast<f32>(p1.y + mu * (p2.y - p1.y));
    p->z = static_cast<f32>(p1.z + mu * (p2.z - p1.z));
    if (mu < 0 || mu > 1)   /* Intersection not along line segment */
      return (false);

    /* Determine whether the intersection point is bounded by pa,pb,pc */
    pa1.x = pa.x - p->x;
    pa1.y = pa.y - p->y;
    pa1.z = pa.z - p->z;
    pa2.x = pb.x - p->x;
    pa2.y = pb.y - p->y;
    pa2.z = pb.z - p->z;
    pa3.x = pc.x - p->x;
    pa3.y = pc.y - p->y;
    pa3.z = pc.z - p->z;
    if (glm::length(pa1) < M_FEPS || glm::length(pa2) < M_FEPS || glm::length(pa3) < M_FEPS)
    {
      return true; // intersection at a vertex counts as inside
    }
    pa1 = glm::normalize(pa1);
    pa2 = glm::normalize(pa2);
    pa3 = glm::normalize(pa3);
    a1 = pa1.x * pa2.x + pa1.y * pa2.y + pa1.z * pa2.z;
    a2 = pa2.x * pa3.x + pa2.y * pa3.y + pa2.z * pa3.z;
    a3 = pa3.x * pa1.x + pa3.y * pa1.y + pa3.z * pa1.z;
    const auto clampCos = [](f64 value) { return std::clamp(value, -1.0, 1.0); };
    total = (std::acos(clampCos(a1)) + std::acos(clampCos(a2)) + std::acos(clampCos(a3))) * 57.2957795;
    if (std::abs(total - 360.0) > 1e-2)
      return (false);
    return (true);
  }

  f64 linearInterpolate(f64 const a, const f64 b, const f64 t) {
    return (a * (1 - t) + b * t);
  }

  f64 cosineInterpolate(const f64 a, const f64 b, const f64 t) {
    const f64 t2 = (1 - cos(t * M_PI)) / 2;
    return (a * (1 - t2) + b * t2);
  }

  f64 cubicInterpolate(const f64 a, const f64 b, const f64 c, const f64 d, const f64 t) {
    const f64 a0 = d - c - a + b;
    const f64 a1 = a - b - a0;
    const f64 a2 = c - a;
    const f64 a3 = b;

    const f64 t2 = t * t;
    const f64 t3 = t2 * t;
    return (a0 * t3 + a1 * t2 + a2 * t + a3);
  }

  f64 hermiteInterpolate(const f64 y0, const f64 y1, const f64 y2, const f64 y3,
                            const f64 mu, const f64 tension, const f64 bias) {
    const f64 mu2 = mu * mu;
    const f64 mu3 = mu2 * mu;
    const f64 m0 = (y1 - y0) * (1.0 + bias) * (1.0 - tension) * 0.5 +
                      (y2 - y1) * (1.0 - bias) * (1.0 + tension) * 0.5;
    const f64 m1 = (y2 - y1) * (1.0 + bias) * (1.0 - tension) * 0.5 +
                      (y3 - y2) * (1.0 - bias) * (1.0 + tension) * 0.5;
    const f64 a0 = 2.0 * mu3 - 3.0 * mu2 + 1.0;
    const f64 a1 = mu3 - 2.0 * mu2 + mu;
    const f64 a2 = -2.0 * mu3 + 3.0 * mu2;
    const f64 a3 = mu3 - mu2;
    return a0 * y1 + a1 * m0 + a2 * y2 + a3 * m1;
  }

  glm::vec2
  quadraticBezier(const glm::vec2 &p0, const glm::vec2 &p1, const glm::vec2 &p2, f32 t, glm::vec2 &pFinal) {
    const f32 t2 = t * t;
    const f32 t_1 = 1 - t;
    const f32 pt2 = t_1 * t_1;
    pFinal.x = pt2 * p0.x + t_1 * 2 * t * p1.x + t2 * p2.x;
    pFinal.y = pt2 * p0.y + t_1 * 2 * t * p1.y + t2 * p2.y;
    return pFinal;
  }

  glm::vec2
  quadraticBezier2(const glm::vec2 &p0, const glm::vec2 &p1, const glm::vec2 &p2, f32 t, glm::vec2 &pFinal) {
    const f32 t2 = t * t;
    const f32 omts = powf(1.0f - t, 2.0f);
    const auto cp = p1 * 2.0f - (p0 + p2) * 0.5f;
    pFinal = omts * p0 + (1 - t) * 2 * t * cp + t2 * p2;
    return pFinal;
  }

  glm::vec2 cubicBezier(const glm::vec2 &p0, const glm::vec2 &p1, const glm::vec2 &p2, const glm::vec2 &p3, f32 t,
                        glm::vec2 &pFinal) {
    const f32 t2 = t * t;
    const f32 t3 = t2 * t;
    const f32 t_1 = 1 - t;
    const f32 pt2 = t_1 * t_1;
    const f32 pt3 = pt2 * t_1;
    pFinal.x = pt3 * p0.x + pt2 * 3 * t * p1.x + t_1 * 3 * t2 * p2.x + t3 * p3.x;
    pFinal.y = pt3 * p0.y + pt2 * 3 * t * p1.y + t_1 * 3 * t2 * p2.y + t3 * p3.y;
    return pFinal;
  }

  glm::vec3
  quadraticBezier(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2, f32 t, glm::vec3 &pFinal) {

    const f32 t2 = t * t;
    const f32 t_1 = 1 - t;
    const f32 pt2 = t_1 * t_1;
    pFinal.x = pt2 * p0.x + t_1 * 2 * t * p1.x + t2 * p2.x;
    pFinal.y = pt2 * p0.y + t_1 * 2 * t * p1.y + t2 * p2.y;
    pFinal.z = pt2 * p0.z + t_1 * 2 * t * p1.z + t2 * p2.z;
    return pFinal;
  }

  glm::vec3 cubicBezier(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3, f32 t,
                        glm::vec3 &pFinal) {
    const f32 t2 = t * t;
    const f32 t3 = t2 * t;
    const f32 t_1 = 1 - t;
    const f32 pt2 = t_1 * t_1;
    const f32 pt3 = pt2 * t_1;
    pFinal.x = pt3 * p0.x + pt2 * 3 * t * p1.x + t_1 * 3 * t2 * p2.x + t3 * p3.x;
    pFinal.y = pt3 * p0.y + pt2 * 3 * t * p1.y + t_1 * 3 * t2 * p2.y + t3 * p3.y;
    pFinal.z = pt3 * p0.z + pt2 * 3 * t * p1.z + t_1 * 3 * t2 * p2.z + t3 * p3.z;
    return pFinal;
  }

  glm::mat4 rotate(const glm::vec3 p0, const glm::vec3 p1, const f32 angle) {
    glm::mat4 r = glm::translate(glm::mat4(1.0f), p0);
    r = glm::rotate(r, glm::radians(angle), glm::normalize(p1 - p0));
    return glm::translate(r, -p0);
  }

  glm::mat4 reflect(const glm::vec3 p0, const glm::vec3 p1, const glm::vec3 p2) {
    const glm::vec3 a = p1 - p0;
    const glm::vec3       b = p2 - p0;
    const glm::vec3       n = glm::normalize(glm::cross(a, b));
    if (glm::length(glm::cross(a, b)) < M_FEPS)
    {
      return glm::mat4{1.0f};
    }
    const f32 d = -glm::dot(n, p0);
    glm::mat4 r{1.0f};
    r[0][0] = 1.0f - 2.0f * n.x * n.x;
    r[1][0] = -2.0f * n.y * n.x;
    r[2][0] = -2.0f * n.z * n.x;
    r[3][0] = -2.0f * n.x * d;
    r[0][1] = -2.0f * n.x * n.y;
    r[1][1] = 1.0f - 2.0f * n.y * n.y;
    r[2][1] = -2.0f * n.z * n.y;
    r[3][1] = -2.0f * n.y * d;
    r[0][2] = -2.0f * n.x * n.z;
    r[1][2] = -2.0f * n.y * n.z;
    r[2][2] = 1.0f - 2.0f * n.z * n.z;
    r[3][2] = -2.0f * n.z * d;
    r[0][3] = 0.0;
    r[1][3] = 0.0;
    r[2][3] = 0.0;
    r[3][3] = 1.0;
    return r;
  }

//  f32 distancePointLine(const glm::vec3 &point, const glm::vec3 &lineStart, const glm::vec3 &lineEnd) {
//    f32     lineLength;
//    f32     U;
//    glm::vec3 Intersection;
//
//    lineLength = glm::length(lineEnd - lineStart);
//
//    U = (((point.x - lineStart.x) * (lineEnd.x - lineStart.x)) +
//         ((point.y - lineStart.y) * (lineEnd.y - lineStart.y)) +
//         ((point.z - lineStart.z) * (lineEnd.z - lineStart.z))) /
//        (lineLength * lineLength);
//
//    if (U < 0.0f || U > 1.0f)
//      return 0;   // closest point does not fall within the line segment
//
//    Intersection.x = lineStart.x + U * (lineEnd.x - lineStart.x);
//    Intersection.y = lineStart.y + U * (lineEnd.y - lineStart.y);
//    Intersection.z = lineStart.z + U * (lineEnd.z - lineStart.z);
//
//    return glm::length(point - Intersection);
//  }

  /**
  * berechnet den kleinsten Abstand zwischen einem Punkt und einer Linie
  *
  * @param p1            1. Punkt der Linie
  * @param p2            2. Punkt der Linie
  * @param p3            Punkt
  * @param closestPoint  Punkt auf der Linie, welcher den kleinsten Abstand zu p3 hat
  *
  * @return kleinster Abstand zwischen Punkt und Linie
  */
  std::tuple<f32, glm::vec3> distancePointLine(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3, glm::vec3& closestPoint) {
    const auto v = p3 - p2; // Richtungsvektor Linie
    const auto w = p1 - p2; // Vektor Startpunkt Line und Punkt

    const auto d = glm::dot(v, v);
    if (d < M_FEPS)
    {
      closestPoint = p2;
      return std::tuple<f32, glm::vec3>{glm::length(w), p2};
    }
    const auto c = glm::dot(w, v);
    auto t = c / d;

    /* wenn t > 1 oder t < 0 ist,
     * dann liegt der gesuchte Punkt nicht zwischen p1 und p2
     * der nächstliegende Punkt ist dann p1 oder p2
     */
    if (t > 1.0) {
      t = 1.0;
    } else if (t < 0.0) {
      t = 0.0;
    }

    /* nächstliegenden Punkt berechnen aus p2 und t * dem Richtungsvektor der Linie */
    closestPoint = p2 + v * t;

    /* Abstand zwischen p1 und closestPoint */
    auto distance = glm::length(closestPoint - p1);

    return std::tuple{distance, closestPoint};

  }

  glm::vec3
  calcPickRay(const f32 width, const f32 height, const glm::vec2 &mousePos, const glm::mat4 &projectionMatrix, const glm::mat4 &viewMatrix) {
    const f32     x       = (2.0f * mousePos.x) / width - 1.0f;
    const f32     y       = 1.0f - (2.0f * mousePos.y) / height;
    constexpr f32 z       = 1.0f;
    const auto      ray_nds = glm::vec3(x, y, z);
    const glm::vec4 rayClip{ray_nds.x, ray_nds.y, -1.0f, 1.0f};
    glm::vec4       rayEye = glm::inverse(projectionMatrix) * rayClip;
    if (std::abs(rayEye.w) < M_FEPS)
    {
      return glm::vec3{0.0f};
    }
    rayEye /= rayEye.w;
    const glm::vec4 eyeDirection{rayEye.x, rayEye.y, -1.0f, 0.0f};
    const glm::vec4 worldDirection = glm::inverse(viewMatrix) * eyeDirection;
    return glm::normalize(glm::vec3(worldDirection));
  }

  bool rayIntersectsBoundingBox(
          glm::vec3 ray_origin,        // Ray origin, in world space
          glm::vec3 ray_direction,     // Ray direction (NOT target position!), in world space. Must be normalized()'d.
          glm::vec3 aabb_min,          // Minimum X,Y,Z coords of the mesh when not transformed at all.
          glm::vec3 aabb_max,          // Maximum X,Y,Z coords. Often aabb_min*-1 if your mesh is centered, but it's not always the case.
          glm::mat4 ModelMatrix,       // Transformation applied to the mesh (which will thus be also applied to its bounding box)
          f32 &intersection_distance // Output : distance between ray_origin and the intersection with the OBB
  ) {

    // Intersection method from Real-Time Rendering and Essential Mathematics for Games

    f32 tMin = 0.0f;
    f32 tMax = 100000.0f;

    glm::vec3 OBBposition_worldspace(ModelMatrix[3].x, ModelMatrix[3].y, ModelMatrix[3].z);

    glm::vec3 delta = OBBposition_worldspace - ray_origin;

    // Test intersection with the 2 planes perpendicular to the OBB's X axis
    {
      glm::vec3 xaxis(ModelMatrix[0].x, ModelMatrix[0].y, ModelMatrix[0].z);
      const f32 xLength = glm::length(xaxis);
      if (xLength < M_FEPS) return false;
      xaxis /= xLength;
      f32 e = glm::dot(xaxis, delta);

      if (f32 f = glm::dot(ray_direction, xaxis); std::fabs(f) > 0.001f) { // Standard case

        f32 t1 = (e + aabb_min.x) / f; // Intersection with the "left" plane
        f32 t2 = (e + aabb_max.x) / f; // Intersection with the "right" plane
        // t1 and t2 now contain distances between ray origin and ray-plane intersections

        // We want t1 to represent the nearest intersection,
        // so if it's not the case, invert t1 and t2
        if (t1 > t2) {
          f32 w = t1;
          t1 = t2;
          t2 = w; // swap t1 and t2
        }

        // tMax is the nearest "far" intersection (amongst the X,Y and Z planes pairs)
        if (t2 < tMax)
          tMax = t2;
        // tMin is the farthest "near" intersection (amongst the X,Y and Z planes pairs)
        if (t1 > tMin)
          tMin = t1;

        // And here's the trick :
        // If "far" is closer than "near", then there is NO intersection.
        // See the images in the tutorials for the visual explanation.
        if (tMax < tMin)
          return false;

      } else { // Rare case : the ray is almost parallel to the planes, so they don't have any "intersection"
        if (e + aabb_min.x > 0.0f || e + aabb_max.x < 0.0f)
          return false;
      }
    }


    // Test intersection with the 2 planes perpendicular to the OBB's Y axis
    // Exactly the same thing then above.
    {
      glm::vec3 yaxis(ModelMatrix[1].x, ModelMatrix[1].y, ModelMatrix[1].z);
      const f32 yLength = glm::length(yaxis);
      if (yLength < M_FEPS) return false;
      yaxis /= yLength;
      f32 e = glm::dot(yaxis, delta);

      if (f32 f = glm::dot(ray_direction, yaxis); fabs(f) > 0.001f) {

        f32 t1 = (e + aabb_min.y) / f;
        f32 t2 = (e + aabb_max.y) / f;

        if (t1 > t2) {
          f32 w = t1;
          t1 = t2;
          t2 = w;
        }

        if (t2 < tMax)
          tMax = t2;
        if (t1 > tMin)
          tMin = t1;
        if (tMin > tMax)
          return false;

      } else {
        if (e + aabb_min.y > 0.0f || e + aabb_max.y < 0.0f)
          return false;
      }
    }


    // Test intersection with the 2 planes perpendicular to the OBB's Z axis
    // Exactly the same thing then above.
    {
      glm::vec3 zaxis(ModelMatrix[2].x, ModelMatrix[2].y, ModelMatrix[2].z);
      const f32 zLength = glm::length(zaxis);
      if (zLength < M_FEPS) return false;
      zaxis /= zLength;
      f32 e = glm::dot(zaxis, delta);

      if (f32 f = glm::dot(ray_direction, zaxis); std::fabs(f) > 0.001f) {

        f32 t1 = (e + aabb_min.z) / f;
        f32 t2 = (e + aabb_max.z) / f;

        if (t1 > t2) {
          f32 w = t1;
          t1 = t2;
          t2 = w;
        }

        if (t2 < tMax)
          tMax = t2;
        if (t1 > tMin)
          tMin = t1;
        if (tMin > tMax)
          return false;

      } else {
        if (e + aabb_min.z > 0.0f || e + aabb_max.z < 0.0f)
          return false;
      }
    }

    intersection_distance = tMin;
    return true;
  }

  std::tuple<glm::vec2, f32> circumCircle(const glm::vec2 p1, const glm::vec2 p2, const glm::vec2 p3) {
    const auto x1 = p1.x;
    const auto y1 = p1.y;
    const auto x2 = p2.x;
    const auto y2 = p2.y;
    const auto x3 = p3.x;
    const auto y3 = p3.y;

    const auto a = x1 * (y2 - y3) - y1 * (x2 - x3) + x2 * y3 - x3 * y2;

    const auto b = (x1 * x1 + y1 * y1) * (y3 - y2)
             + (x2 * x2 + y2 * y2) * (y1 - y3)
             + (x3 * x3 + y3 * y3) * (y2 - y1);

    const auto c = (x1 * x1 + y1 * y1) * (x2 - x3)
             + (x2 * x2 + y2 * y2) * (x3 - x1)
             + (x3 * x3 + y3 * y3) * (x1 - x2);

    if (std::abs(a) < M_FEPS)
    {
      return std::tuple{glm::vec2{0.0f}, 0.0f};
    }
    const auto x = -b / (2 * a);
    const auto y = -c / (2 * a);
    auto r = glm::length(glm::vec2{x - x1, y - y1});

    return std::tuple{glm::vec2{x, y}, r};
  }

  std::tuple<glm::vec2, f32> innerCircle(const glm::vec2 A, const glm::vec2 B, const glm::vec2 C) {

    const auto a = glm::length(B - C);
    const auto b = glm::length(C - A);
    const auto c = glm::length(A - B);
    
    const auto u = a + b + c;
    const auto u2 = u / 2.0;

    if (u < M_FEPS || u2 < M_FEPS)
    {
      return std::tuple{glm::vec2{0.0f}, 0.0f};
    }
    auto r = sqrt(((u2 - a) * (u2 - b) * (u2 - c)) / u2);
    glm::vec2 M{(a * A.x + b * B.x + c * C.x) / u, (a * A.y + b * B.y + c * C.y) / u};

    return std::tuple{M, r};
  }

  glm::vec4 planeFromNormalAndPoint(const glm::vec3& n, const glm::vec3& p) {
    glm::vec4 out;
    out.x = n.x;
    out.y = n.y;
    out.z = n.z;
    out.w = -glm::dot(p, n);
    return out;
  }

  glm::vec4 makePlane(const glm::vec3 p0, const glm::vec3 pa, const glm::vec3 pb) {
    const auto v1 = pa - p0;
    const auto v2 = pb - p0;
    const auto c  = glm::cross(v1, v2);
    const auto length = glm::length(c);
    if (length < M_FEPS)
    {
      return glm::vec4{0.0f, 1.0f, 0.0f, 0.0f};
    }
    return glm::vec4{c, -glm::dot(c, p0)} / length;
  }

  bool intersectPlaneLineSegment(const glm::vec4 plane, const glm::vec3 pa, const glm::vec3 pb, glm::vec3& p) {
    const glm::vec3 n{plane.x, plane.y, plane.z};
    const auto ba = pb - pa;

    const auto dot_a  = glm::dot(n, pa);
    const auto dot_ba = glm::dot(n, ba);
    if(std::abs(dot_ba) < M_FEPS) return false;

    const auto d = plane.w;
    const auto f = ((-d-dot_a)/dot_ba);
    if(f<0.0 || f>1.0) return false;
    p = pa + (f * ba);
    return true;
  }

  bool intersectPlaneLine(glm::vec4 plane, glm::vec3 pa, glm::vec3 pb, glm::vec3& p) {
    const glm::vec3 n{plane.x, plane.y, plane.z};
    const auto ba = pb - pa;

    const auto dot_a  = glm::dot(n, pa);
    const auto dot_ba = glm::dot(n, ba);

    if(std::abs(dot_ba) < M_FEPS) return false;

    const auto d = plane.w;
    const auto f = ((-d-dot_a)/dot_ba);
    p = pa + (f * ba);

    return true;
  }

  bool intersectPlaneRay(const glm::vec4 plane, const glm::vec3 ro, const glm::vec3 dir, glm::vec3& p) {
    const glm::vec3 n{plane.x, plane.y, plane.z};

    const auto dot_a  = glm::dot(n, ro);
    const auto dot_ba = glm::dot(n, dir);

    if(std::abs(dot_ba) < M_FEPS) return false;

    const auto d = plane.w;
    const auto f = ((-d-dot_a)/dot_ba);
    if (f < 0.0f)
    {
      return false;
    }
    p = ro + (f * dir);

    return true;
  }

  f32 phillips(const glm::vec2 &k, const glm::vec2 &w, f32 V, f32 A) {
    const f32 L = (V * V) / GRAVITY_VALUE;  // largest possible wave for wind speed V
    const f32 l = L / 1000.0f;              // suppress waves smaller than this

    const f32 kdotw = glm::dot(k, w);
    const f32 k2 = glm::dot(k, k);      // squared length of wave vector k
    if (k2 < M_FEPS)
    {
      return 0.0f;
    }

    // k^6 because k must be normalized
    f32 P_h = A * (::expf(-1.0f / (k2 * L * L))) / (k2 * k2 * k2) * (kdotw * kdotw);

    if (kdotw < 0.0f) {
      // wave is moving against wind direction w
      P_h *= 0.07f;
    }

    return P_h * ::expf(-k2 * l * l);
  }

  f32 fresnel(const f32 alpha, const f32 n1, const f32 n2) {
    // air = 1.000293f, water = 1.33f
    const f32 sina = ::sinf(alpha);
    if (n2 == 0.0f)
    {
      return 1.0f;
    }
    const f32 sing = sina * (n1 / n2);
    f32 cosa = ::cosf(alpha);
    if (std::abs(sing) > 1.0f)
    {
      return 1.0f; // total internal reflection
    }
    f32 cosg = ::sqrtf(1.0f - sing * sing);

    const f32 rsDenominator = n1 * cosa + n2 * cosg;
    const f32 rpDenominator = n1 * cosg + n2 * cosa;
    if (std::abs(rsDenominator) < M_FEPS || std::abs(rpDenominator) < M_FEPS)
    {
      return 1.0f;
    }
    f32 Rs = (n1 * cosa - n2 * cosg) / rsDenominator;
    f32 Rp = (n1 * cosg - n2 * cosa) / rpDenominator;

    Rs *= Rs;
    Rp *= Rp;

    return 0.5f * (Rs + Rp);
  }

  // http://stackoverflow.com/questions/105034/how-to-create-a-guid-uuid-in-javascript/21963136#21963136
  UUID generateUUID() {
    static std::mutex                              mutex;
    static std::mt19937                            rng(std::random_device{}());
    static std::uniform_int_distribution<uint32_t> uniform(0, 0xffffffff);
    static constexpr std::array<const char*, 256> _lut = {"00", "01", "02", "03", "04", "05", "06", "07", "08", "09",
                                                              "0a", "0b", "0c", "0d", "0e", "0f", "10", "11", "12", "13",
                                                              "14", "15", "16", "17", "18", "19", "1a", "1b", "1c", "1d",
                                                              "1e", "1f", "20", "21", "22", "23", "24", "25", "26", "27",
                                                              "28", "29", "2a", "2b", "2c", "2d", "2e", "2f", "30", "31",
                                                              "32", "33", "34", "35", "36", "37", "38", "39", "3a", "3b",
                                                              "3c", "3d", "3e", "3f", "40", "41", "42", "43", "44", "45",
                                                              "46", "47", "48", "49", "4a", "4b", "4c", "4d", "4e", "4f",
                                                              "50", "51", "52", "53", "54", "55", "56", "57", "58", "59",
                                                              "5a", "5b", "5c", "5d", "5e", "5f", "60", "61", "62", "63",
                                                              "64", "65", "66", "67", "68", "69", "6a", "6b", "6c", "6d",
                                                              "6e", "6f", "70", "71", "72", "73", "74", "75", "76", "77",
                                                              "78", "79", "7a", "7b", "7c", "7d", "7e", "7f", "80", "81",
                                                              "82", "83", "84", "85", "86", "87", "88", "89", "8a", "8b",
                                                              "8c", "8d", "8e", "8f", "90", "91", "92", "93", "94", "95",
                                                              "96", "97", "98", "99", "9a", "9b", "9c", "9d", "9e", "9f",
                                                              "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "a8", "a9",
                                                              "aa", "ab", "ac", "ad", "ae", "af", "b0", "b1", "b2", "b3",
                                                              "b4", "b5", "b6", "b7", "b8", "b9", "ba", "bb", "bc", "bd",
                                                              "be", "bf", "c0", "c1", "c2", "c3", "c4", "c5", "c6", "c7",
                                                              "c8", "c9", "ca", "cb", "cc", "cd", "ce", "cf", "d0", "d1",
                                                              "d2", "d3", "d4", "d5", "d6", "d7", "d8", "d9", "da", "db",
                                                              "dc", "dd", "de", "df", "e0", "e1", "e2", "e3", "e4", "e5",
                                                              "e6", "e7", "e8", "e9", "ea", "eb", "ec", "ed", "ee", "ef",
                                                              "f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8", "f9",
                                                              "fa", "fb", "fc", "fd", "fe", "ff"};

    std::lock_guard lock(mutex);
    const uint32_t d0   = uniform(rng);
    const uint32_t d1   = uniform(rng);
    const uint32_t d2   = uniform(rng);
    const uint32_t d3   = uniform(rng);
    UUID uuid;
    uuid.reserve(36);
    const auto appendByte = [&uuid](uint32_t value) { uuid += _lut[value & 0xffu]; };
    appendByte(d0);
    appendByte(d0 >> 8u);
    appendByte(d0 >> 16u);
    appendByte(d0 >> 24u);
    uuid += '-';
    appendByte(d1);
    appendByte(d1 >> 8u);
    uuid += '-';
    appendByte(((d1 >> 16u) & 0x0fu) | 0x40u);
    appendByte(d1 >> 24u);
    uuid += '-';
    appendByte((d2 & 0x3fu) | 0x80u);
    appendByte(d2 >> 8u);
    uuid += '-';
    appendByte(d2 >> 16u);
    appendByte(d2 >> 24u);
    appendByte(d3);
    appendByte(d3 >> 8u);
    appendByte(d3 >> 16u);
    appendByte(d3 >> 24u);

    std::ranges::transform(uuid, uuid.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return uuid;

  }
}

