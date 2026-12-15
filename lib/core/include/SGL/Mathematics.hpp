#pragma once

// glm/gtx/quaternion.hpp is an experimental GLM extension.
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif

// C Includes
#include <concepts>
#include <cstdint>
#include <cmath>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <SGL/Types.hpp>
// GLM
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <random>

namespace SGL {
  using UUID = std::string;

  template<typename T>
  concept Arithmetic = std::is_arithmetic_v<T>;

  template<typename T>
  concept Floatingpoint = std::floating_point<T>;

  template<typename T>
  concept Number = std::integral<T> || std::floating_point<T>;

  template<typename T>
  concept IntegerNumber = std::integral<T>;

  class Exception {
    protected:
    std::string message;
    Exception()= default;

    void setMessage(const std::string &m) {
      message = m;
    };

    public:
    explicit Exception(std::string message) : message(std::move(message)){};
    virtual  ~Exception() = default;

    [[nodiscard]] std::string getMessage() const {
      return (message);
    };
  };

  class IndexOutOfBoundsException : public Exception {
    private:
    i32 expectedMin;
    i32 expectedMax;
    i32 found;

    public:
    IndexOutOfBoundsException(const std::string& message, const i32 expectedMin, const i32 expectedMax, const i32 found) : expectedMin(expectedMin), expectedMax(expectedMax), found(found) {
      setMessage(message);
    };

    [[nodiscard]] i32 getExpectedMin() const {
      return (expectedMin);
    };

    [[nodiscard]] i32 getExpectedMax() const {
      return (expectedMax);
    };

    [[nodiscard]] i32 getFoundIndex() const {
      return (found);
    };
  };

  class IllegalArgumentException : public Exception {
    private:
    std::string illegalArgument;

    public:
    explicit IllegalArgumentException(const std::string& message) {
      setMessage(message);
    };

    IllegalArgumentException(const std::string& message, std::string  value) : illegalArgument(std::move(value)) {
      setMessage(message);
    };

    [[nodiscard]] std::string getIllegalArgument() const {
      return (illegalArgument);
    };
  };

  class ArgumentNullException : public Exception {
  };

  class InvalidOperationException : public Exception {
    public:
      explicit InvalidOperationException(const std::string& message) {
      setMessage(message);
    };
  };

  // Physikalische Konstanten
  constexpr f32     GRAVITY_VALUE = 9.80665f;
  constexpr glm::vec3 GRAVITY_DIRECTION{0.0f, -GRAVITY_VALUE, 0.0f};
  constexpr f32     ONE_OVER_SQRT_2      = 0.7071067811865475244008444f;
  constexpr f32     ONE_OVER_SQRT_TWO_PI = 0.3989422804014326779399461f;

#define M_DEPS 1e-12
#define M_FEPS 1e-6
#ifndef M_PI
#  define M_PI 3.1415926535897932384626433832795
#endif

  constexpr long double operator""_PI(const long double x) {
    return x * static_cast<long double>(M_PI);
  }

  constexpr long double operator""_PI(const unsigned long long int x) {
    return x * static_cast<long double>(M_PI);
  }
#ifndef M_E
#  define M_E 2.7182818284590452353602874713527
#endif

  constexpr long double operator""_E(const long double x) {
    return x * static_cast<long double>(M_E);
  }

  constexpr long double operator""_E(const unsigned long long int x) {
    return x * static_cast<long double>(M_E);
  }

#ifndef M_SQRT2
#  define M_SQRT2 1.4142135623730950488016887242097
#endif

/* Makro's */
#ifndef ABS
#  define ABS(x) (x < 0 ? -(x) : (x))
#endif
#ifndef MIN
#  define MIN(x, y) (x < y ? x : y)
#endif
#ifndef MAX
#  define MAX(x, y) (x > y ? x : y)
#endif


  /**
   * @brief liefert den kleineren Wert zurück
   */
  auto min(Arithmetic auto a, Arithmetic auto b) -> decltype(a) {
    return a <= b ? a : b;
  }

  /**
   * @brief liefert den größeren Wert zurück
   */
  auto max(Arithmetic auto a, Arithmetic auto b) -> decltype(a) {
    return a >= b ? a : b;
  }

  auto clamp(Arithmetic auto _value, Arithmetic auto _min, Arithmetic auto _max) -> decltype(_value) {
    return max(_min, min(_max, _value));
  }

  auto euclideanModulo(IntegerNumber auto n, IntegerNumber auto m) -> decltype(n) {
    if (m == 0) return n;
    return ((n % m) + m) % m;
  }

  // https://en.wikipedia.org/wiki/Linear_interpolation
  auto lerp(Arithmetic auto x, Arithmetic auto y, Arithmetic auto t) -> decltype(x) {
    return (1 - t) * x + t * y;
  }

  // http://www.rorydriscoll.com/2016/03/07/frame-rate-independent-damping-using-lerp/
  auto damp(Arithmetic auto x, Arithmetic auto y, Arithmetic auto lambda, Arithmetic auto dt) -> decltype(x) {
    return lerp(x, y, 1 - std::exp(-lambda * dt));
  }

  // https://www.desmos.com/calculator/vcsjnyz7x4
  auto pingpong(IntegerNumber auto x, IntegerNumber auto length = 1) -> decltype(x) {
    return length - std::abs(euclideanModulo(x, length * 2) - length);
  }

  // http://en.wikipedia.org/wiki/Smoothstep
  auto smoothstep(Arithmetic auto x, Arithmetic auto minimum, Arithmetic auto maximum) -> decltype(x) {
    if (x <= minimum) return 0;
    if (x >= maximum) return 1;
    x = (x - minimum) / (maximum - minimum);
    return x * x * (3 - 2 * x);
  }

  /**
   *  @brief berechnet den Logarithmus zur Basis 2
   */
  inline f64 ld(const f64 d) {
    return (::log(d) / ::log(2.0));
  }
  /**
   *  @brief berechnet den Logarithmus zur Basis 2
   */
  inline u32 ld(const u32 d) {
    u32 ret = 0;
    u32 x   = d;
    while (x >>= 1)
      ++ret;

    return ret;
  }

  /**
   * @brief rundet den übergebenen f64 auf die nächste Ganzzahl
   */
  inline int32_t round2(const f64 d) {
    return static_cast<i32>(std::lround(d));
  }

  /**
   * @brief gibt den ganzzahligen Anteil des übergebenen f64 zurück
   */
  inline int32_t floor2(const f64 d) {
    return static_cast<i32>(std::floor(d));
  }

  /**
   * @brief gibt den Nachkommaanteil des Wertes t zurück
   * @param t
   * @return
   */
  inline std::double_t fract(std::double_t t) {
    return t - std::floor(t);
  }
  /**
   * @brief überträgt einen Wert von einem Zahlenbereich in einen anderen Zahlenbereich
   * @param value   Wert
   * @param istart  Startwert aus Bereich des Wertes
   * @param istop   Endwert aus Bereich des Wertes
   * @param ostart  Startwert aus Zielbereich
   * @param ostop   Endwert aus Zielbereich
   * @return        Wert im Zielbereich
   */

  auto map(Arithmetic auto value, Arithmetic auto istart, Arithmetic auto istop, Arithmetic auto ostart, Arithmetic auto ostop) {
    return ostart + (((ostop - ostart) * (value - istart)) / (istop - istart));
  }

  /**
   * @brief berechnet den Anteil von value zwischen min und max
   * @see Funktion lerp
   * @tparam T
   * @param value
   * @param min
   * @param max
   * @return
   */
  auto norm(Arithmetic auto value, Arithmetic auto min, Arithmetic auto max) {
    return (value - min) / (max - min);
  }

  /**
   * @brief berechnet aus dem Anteil norm den Wert zwischen min und max
   * @see Funktion norm
   *
   * @param norm
   * @param min
   * @param max
   * @return
   */

  auto lerpRange(Arithmetic auto norm, Arithmetic auto min, Arithmetic auto max) {
    return (max - min) * norm + min;
  }

  /**
   * @brief gibt das Vorzeichen des f64 zurück positiv -> 1 ; negativ -> -1; 0 -> 0;
   */
  auto sgn(Arithmetic auto x) -> int {
    if (x > 0) return 1;
    if (x < 0) return -1;
    return 0;
  }

  /**
   * @brief berechnet den größten gemeinsamen Teiler von a und b
   * @param a
   * @param b
   * @return ggT
   */
  auto ggT(IntegerNumber auto a, IntegerNumber auto b) {
    using T = decltype(a + b);
    T first = a < 0 ? static_cast<T>(-a) : static_cast<T>(a);
    T second = b < 0 ? static_cast<T>(-b) : static_cast<T>(b);
    while (second != 0)
    {
      const T remainder = first % second;
      first = second;
      second = remainder;
    }
    return first;
  }

  /**
   * @brief berechnet das kleinste gemeinsame Vielfache von a und b
   * @param a
   * @param b
   * @return kgV
   */
  auto kgV(IntegerNumber auto a, IntegerNumber auto b) {
    if (a == 0 || b == 0) return decltype(a + b){0};
    return (a / ggT(a, b)) * b;
  }

  /* Trigonometrie */

  /**
   * @brief wandelt einen Winkel im Bogenmaß in das Gradmaß um
   */
  auto radian2Degree(Floatingpoint auto angle) {
    return static_cast<std::double_t>(180.0 / static_cast<std::double_t>(M_PI) * static_cast<std::double_t>(angle));
  }

  /**
   * @brief wandelt einen Winkel im Gradmaß in das Bogenmaß um
   */
  auto degree2Radian(Floatingpoint auto angle) {
    return static_cast<std::double_t>(static_cast<std::double_t>(M_PI) / 180.0 * static_cast<std::double_t>(angle));
  }

  /**
   * @brief berechnet den Schwerpunkt einer Punktwolke
   *
   * @param [in] Punktwolke
   * @return Schwerpunkt
   */
  glm::vec3 centroid(const std::vector<glm::vec3> &);

  /**
   * @brief berechnet den Schwerpunkt eines Dreiecks
   *
   * @param p1
   * @param p2
   * @param p3
   * @param [in] Dreieckspunkte
   * @return Schwerpunkt
   */
  glm::vec3 centroid(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3);

  /**
   * @brief berechnet einen Mittelpunkt und einen Radius aus den gegebenen Kugelkoordinaten
   * @param A 1. Punkt
   * @param B 2. Punkt
   * @param C 3. Punkt
   * @return Mittelpunkt, Radius
   */
  std::tuple<glm::vec3, float> sphereFrom(const glm::vec3 &A, const glm::vec3 &B, const glm::vec3 &C);

  /**
   * @brief berechnet einen Mittelpunkt und einen Radius aus den gegebenen Kugelkoordinaten
   * @param A 1. Punkt
   * @param B 2. Punkt
   * @param C 3. Punkt
   * @param D 4. Punkt
   * @return Mittelpunkt, Radius
   */
  std::tuple<glm::vec3, float>
  sphereFrom(const glm::vec3 &A, const glm::vec3 &B, const glm::vec3 &C, const glm::vec3 &D);

  /**
   *
   * @param p1 Linesegment Start
   * @param p2 Linesegment End
   * @param pa Punkt 1 der Ebene
   * @param pb Punkt 2 der Ebene
   * @param pc Punkt 3 der Ebene
   * @param p  Schnittpunkt
   * @return   true, wenn Schnittpunkt vorhanden, sonst false
   */
  bool
  lineFacet(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &pa, const glm::vec3 &pb, const glm::vec3 &pc,
            glm::vec3 *p);

  /**
   * Rotationsmatrix - Rotation um beliebige Achse
   * @param p0    1. Vektor, welcher die Rotationsachse bestimmt
   * @param p1    2. Vektor, welcher die Rotationsachse bestimmt
   * @param angle Winkel in Grad
   * @return
   */
  glm::mat4 rotate(glm::vec3 p0, glm::vec3 p1, f32 angle);

  /**
   * Reflektionsmatrix - Ebene
   * @param p0 1. Punkt der Ebene
   * @param p1 2. Punkt der Ebene
   * @param p2 3. Punkt der Ebene
   * @return Reflektionsmatrix
   */
  glm::mat4 reflect(glm::vec3 p0, glm::vec3 p1, glm::vec3 p2);

  /**
   * @brief lineare Interpolation zwischen a und b über t 0 <= t <= 1
   *
   * @param [in] a
   * @param [in] b
   * @param [in] t
   * @return interpolierter Wert
   */
  f64 linearInterpolate(f64 a, f64 b, f64 t);

  /**
   * @brief Kosinus Interpolation zwischen a und b über t 0 <= t <= 1
   * @
   * @param [in] a
   * @param [in] b
   * @param [in] t
   * @return interpolierter Wert
   */
  f64 cosineInterpolate(f64 a, f64 b, f64 t);

  /**
   * @brief  kubische Interpolation zwischen a, b, c und d über t 0 <= t <= 1
   *
   * @param [in] a
   * @param [in] b
   * @param [in] c
   * @param [in] d
   * @param [in] t
   * @return interpolierter Wert
   */
  f64 cubicInterpolate(f64 a, f64 b, f64 c, f64 d, f64 t);

  /**
   * @brief
   * Tension: 1 is high, 0 normal, -1 is low
   * Bias: 0 is even, positive is towards first segment,
   * negative towards the other
   * @param y0
   * @param y1
   * @param y2
   * @param y3
   * @param mu
   * @param tension
   * @param bias
   * @return
   */
  f64 hermiteInterpolate(f64 y0, f64 y1, f64 y2, f64 y3,
                            f64 mu, f64 tension, f64 bias);

  /**
   * @brief        berechnet den interpolierten Punkt an der Stelle t
   * @param p0     Startpoint
   * @param p1     Controllpoint
   * @param p2     Endpoint
   * @param t      [0-1]
   * @param pFinal calculated Point
   * @return       calculated Point
   */
  glm::vec2
  quadraticBezier(const glm::vec2 &p0, const glm::vec2 &p1, const glm::vec2 &p2, f32 t, glm::vec2 &pFinal);

  /**
   * @brief        berechnet den interpolierten Punkt an der Stelle t
   *               Kurve geht durch Kontrollpunkt p1
   * @param p0     Startpoint
   * @param p1     Controllpoint
   * @param p2     Endpoint
   * @param t      [0-1]
   * @param pFinal calculated Point
   * @return       calculated Point
   */
  glm::vec2
  quadraticBezier2(const glm::vec2 &p0, const glm::vec2 &p1, const glm::vec2 &p2, f32 t, glm::vec2 &pFinal);

  /**
   * @brief         berechnet den interpolierten Punkt an der Stelle t
   * @param p0      Startpoint
   * @param p1      Controllpoint 1
   * @param p2      ControllPoint 2
   * @param p3      Endpoint
   * @param t       [0-1]
   * @param pFinal  calculated Point
   * @return        calculated Point
   */
  glm::vec2 cubicBezier(const glm::vec2 &p0, const glm::vec2 &p1, const glm::vec2 &p2, const glm::vec2 &p3, f32 t,
                        glm::vec2 &pFinal);

  /**
   * @brief        berechnet den interpolierten Punkt an der Stelle t
   * @param p0     Startpoint
   * @param p1     Controllpoint
   * @param p2     Endpoint
   * @param t      [0-1]
   * @param pFinal calculated Point
   * @return       calculated Point
   */
  glm::vec3
  quadraticBezier(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2, f32 t, glm::vec3 &pFinal);

  /**
   * @brief         berechnet den interpolierten Punkt an der Stelle t
   *
   * @param p0      Startpoint
   * @param p1      Controllpoint 1
   * @param p2      ControllPoint 2
   * @param p3      Endpoint
   * @param t       [0-1]
   * @param pFinal  calculated Point
   * @return        calculated Point
   */
  glm::vec3 cubicBezier(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3, f32 t,
                        glm::vec3 &pFinal);

  /**
  * berechnet den kleinsten Abstand zwischen einem Punkt und einer Linie (Liniensegment)
  *
  * @param p1            Punkt
  * @param p2            1. Punkt der Linie
  * @param p3            2. Punkt der Linie
  * @param closestPoint  Punkt auf der Linie, welcher den kleinsten Abstand zu p1 hat
  *
  * @return kleinster Abstand zwischen Punkt und Linie
  */
  std::tuple<float, glm::vec3> distancePointLine(const glm::vec3 &p1, const glm::vec3 &p2, const glm::vec3 &p3, glm::vec3& closestPoint);

  //  bool rayIntersectAABB(const glm::vec3 &rayOrigin,
  //                        const glm::vec3 &rayDirection,
  //                        const glm::vec3 &box_max,
  //                        const glm::vec3 &box_min) {
  //    glm::vec3 tmin = (box_min - rayOrigin) / rayDirection;
  //    glm::vec3 tmax = (box_max - rayOrigin) / rayDirection;
  //
  //    glm::vec3 real_min = glm::min(tmin, tmax);
  //    glm::vec3 real_max = glm::max(tmin, tmax);
  //
  //    f32 minmax = std::fmin(std::fmin(real_max.x, real_max.y), real_max.z);
  //    f32 maxmin = std::fmax(std::fmax(real_min.x, real_min.y), real_min.z);
  //
  //    return (minmax >= maxmin);
  //  }

  /**
   * interpoliert zwischen 2 gegebenen Quaternions
   * @param from    Start Quaternion
   * @param to      Ziel Quaternion
   * @param t       0.0 - 1.0
   * @param res     interpoliertes Quaternion
   */
  void quatSlerp(const glm::quat &from, const glm::quat &to, f32 t, glm::quat &res);

  /**
   *
   * @param width               Breite des Screen in Pixel
   * @param height              Höhe des Screen in Pixel
   * @param mousePos            Koordinaten der Maus auf dem Screen(Window)
   * @param projectionMatrix    Projektionsmatrix
   * @param viewMatrix          Viewmatrix
   * @return                    Richtungsvektor des Strahles
   */
  glm::vec3
  calcPickRay(f32 width, f32 height, const glm::vec2 &mousePos, const glm::mat4 &projectionMatrix, const glm::mat4 &viewMatrix);

  /**
 * prüft ob ein gegebener Strahl eine Ebene schneidet
 *
 * @param rayOrigin             Startpunkt des Strahles
 * @param rayDirection          Richtung des Strahles (Einheitsvektor)
 * @param planeNormal           Ebenennormale (Einheitsvektor)
 * @param planePoint            Punkt auf der Ebene
 * @param outIntersectionPoint  Koordinaten des Schnittpunktes
 * @return true, wenn Strahl die Ebene schneidet sonst false
 */
  bool rayIntersectsPlane(const glm::vec3 &rayOrigin,
                          const glm::vec3 &rayDirection,
                          const glm::vec3 &planeNormal,
                          const glm::vec3 &planePoint,
                          glm::vec3 &outIntersectionPoint);

  /**
 * prüft ob ein gegebener Strahl ein Dreieck schneidet
 * und berechnet gegebenenfalls den Schnittpunkt
 *
 * @param rayOrigin
 * @param rayDirection
 * @param triangleVertex1
 * @param triangleVertex2
 * @param triangleVertex3
 * @param outIntersectionPoint
 * @return true, wenn Strahl das Dreieck schneidet sonst false
 */
  bool rayIntersectsTriangle(const glm::vec3 &rayOrigin,
                             const glm::vec3 &rayDirection,
                             const glm::vec3 &triangleVertex1,
                             const glm::vec3 &triangleVertex2,
                             const glm::vec3 &triangleVertex3,
                             glm::vec3 &outIntersectionPoint);

  /**
   * prüft ob ein gegebener Strahl eine Kugel mit gegebenen Mittelpunkt und Radius
   * schneidet und berechnet gegebenenfalls die Schnittpunkte
   *
   * @param rayOrigin                 Startpunkt des Strahles
   * @param rayDirection              Richtung des Strahles
   * @param sphereCenter              Mittelpunk der Kugel
   * @param radius                    Radius der Kugel
   * @param firstIntersectionPoint    Koordinaten des 1. Schnittpunktes
   * @param secondIntersectionPoint   Koordinaten des 2. Schnittpunktes
   * @return true, wenn Strahl die Kugel schneidet sonst false
   */
  bool rayIntersectsSphere(const glm::vec3 &rayOrigin,
                           const glm::vec3 &rayDirection,
                           const glm::vec3 &sphereCenter, f32 radius,
                           glm::vec3 &firstIntersectionPoint,
                           glm::vec3 &secondIntersectionPoint);

  /**
   * Berechnung des Umkreises eines Dreiecks
   * @param p1 Eckpunkt 1
   * @param p2 Eckpunkt 2
   * @param p3 Eckpunkt 3
   * @return std::tuple<glm::vec2, float> Koordinaten des Mittelpunktes und Radius
   */
  std::tuple<glm::vec2, float> circumCircle(glm::vec2 p1, glm::vec2 p2, glm::vec2 p3);

  /**
   * Berechnung des Inkreises eines Dreiecks
   * @param A Eckpunkt 1
   * @param B Eckpunkt 2
   * @param C Eckpunkt 3
   * @return std::tuple<glm::vec2, float> Koordinaten des Mittelpunktes und Radius
   *
   *   B
   *   |\
   *   | \
   *   |  \
   * c |   \ b
   *   |    \
   * A |_____\ C
   *      a
   *
   * Formel
   * ------
   *
   * Seitenlängen
   * a = B - C
   * b = A - C
   * c = A - B
   *
   * Umfang / halber Umfang
   * u = a + b + c
   * u2 = u / 2
   *
   * Radius
   * r = sqrt( ( (u2 - a) * (u2 -b) * (u2 - c) ) / u2)
   *
   * Mittelpunkt
   * M = (a*A.x + b*B.x + c*C.x)/u, (a*A.y + b*B.y + c*C.y)/u
   */
  std::tuple<glm::vec2, float> innerCircle(glm::vec2 A, glm::vec2 B, glm::vec2 C);

  /**
   *
   * @param ray_origin
   * @param ray_direction
   * @param aabb_min
   * @param aabb_max
   * @param ModelMatrix
   * @param intersection_distance
   * @return
   */
  bool rayIntersectsBoundingBox(
      glm::vec3 ray_origin,       // Ray origin, in world space
      glm::vec3 ray_direction,    // Ray direction (NOT target position!), in world space. Must be normalize()'d.
      glm::vec3 aabb_min,         // Minimum X,Y,Z coords of the mesh when not transformed at all.
      glm::vec3 aabb_max,         // Maximum X,Y,Z coords. Often aabb_min*-1 if your mesh is centered, but it's not always the case.
      glm::mat4 ModelMatrix,      // Transformation applied to the mesh (which will thus be also applied to its bounding box)
      f32 &intersection_distance// Output : distance between ray_origin and the intersection with the OBB
  );

  glm::vec4 planeFromNormalAndPoint(const glm::vec3 &n, const glm::vec3 &p);

  /**
   * erstellt aus 3 Punkten der Ebene die Ebenengleichung
   * @param p0
   * @param pa
   * @param pb
   * @return Ebene in Hessescher Normalform (x,y,z) => Normalenvektor der Länge 1, w Abstand vom Koordinatenursprung
   */
  glm::vec4 makePlane(glm::vec3 p0, glm::vec3 pa, glm::vec3 pb);

  /**
   * @brief berechnet, wenn vorhanden, den Schnittpunkt zwischen einer Ebene und einem
   *        Liniensegment
   *
   * @param plane Ebene in Hessescher Normalform
   * @param pa    Startpunkt des Segmentes
   * @param pb    Endpunkt des Segmentes
   * @param p     Schnittpunkt
   *
   * @return true, wenn es einen Schnittpunkt gibt, sonst false
   */
  bool intersectPlaneLineSegment(glm::vec4 plane, glm::vec3 pa, glm::vec3 pb, glm::vec3 &p);

  /**
   * @brief berechnet, wenn vorhanden, den Schnittpunkt zwischen einer Ebene und einer
   *        Linie
   *
   * @param plane Ebene in Hessescher Normalform
   * @param pa    1. Punkt auf der Linie
   * @param pb    2. Punkt auf der Linie
   * @param p     Schnittpunkt
   * @return true, wenn es einen Schnittpunkt gibt, sonst false
   */
  bool intersectPlaneLine(glm::vec4 plane, glm::vec3 pa, glm::vec3 pb, glm::vec3 &p);

  /**
   * @brief berechnet, wenn vorhanden, den Schnittpunkt zwischen einer Ebene und einem
   *        Strahl
   *
   * @param plane Ebene in Hessescher Normalform
   * @param ro    Ausgangspunkt der Strahles
   * @param dir   Richtung des Strahles
   * @param p     Schnittpunkt
   * @return true, wenn es einen Schnittpunkt gibt, sonst false
   */
  bool intersectPlaneRay(glm::vec4 plane, glm::vec3 ro, glm::vec3 dir, glm::vec3 &p);

  f32 phillips(const glm::vec2 &k, const glm::vec2 &w, f32 V, f32 A);

  f32 fresnel(f32 alpha, f32 n1, f32 n2);

  // http://stackoverflow.com/questions/105034/how-to-create-a-guid-uuid-in-javascript/21963136#21963136
  UUID generateUUID() ;

  template<typename T>
  class Complex {
    public:
    T real;
    T imag;

    Complex(T real = .0, T imag = .0) : real(real), imag(imag) {
    }

    Complex(const Complex<T> &c) {
      real = c.real;
      imag = c.imag;
    }

    Complex operator+(const Complex &c) const {
      Complex dest(real + c.real, imag + c.imag);
      return (dest);
    }

    Complex operator-(const Complex &c) const {
      Complex dest(real - c.real, imag - c.imag);
      return (dest);
    };

    Complex operator*(const Complex &cx) const {
      T a = real, b = imag, c = cx.real, d = cx.imag;
      Complex dest(a * c - b * d, a * d + b * c);
      return (dest);
    };

    Complex operator/(const Complex &cx) const {
      const T denominator = cx.real * cx.real + cx.imag * cx.imag;
      if (denominator == T{0}) return {};
      return Complex((real * cx.real + imag * cx.imag) / denominator,
                        (imag * cx.real - real * cx.imag) / denominator);
    };

    Complex &operator+=(const Complex &c) {
      real += c.real;
      imag += c.imag;
      return (*this);
    };

    Complex &operator-=(const Complex &c) {
      real -= c.real;
      imag -= c.imag;
      return (*this);
    };

    Complex &operator*=(const Complex &cx) {
      T a = real, b = imag, c = cx.real, d = cx.imag;
      real = a * c - b * d;
      imag = a * d + b * c;
      return (*this);
    };

    Complex &operator/=(const Complex &cx) {
      *this = *this / cx;
      return (*this);
    };

    T abs() const {
      return static_cast<T>(::sqrt(real * real + imag * imag));
    }

    T arg() const {
      return static_cast<T>(::atan2(imag, real));
    }

    Complex conj() const {
      return (Complex(real, -imag));
    }

    Complex<T> &conj() {
      imag = -imag;
      return (*this);
    }

    [[nodiscard]] std::string toString() const {
      std::ostringstream o;
      o << real << " + " << imag << "i";
      return (o.str());
    }
  };

  typedef Complex<f64> DComplex;
  typedef Complex<f32> FComplex;
}// namespace SGL

// Backward-compatible alias for code coming from the original SGL sources.
namespace sg = SGL;
