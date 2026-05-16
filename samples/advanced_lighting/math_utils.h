#pragma once
// ===========================================================================
// math_utils.h  –  lightweight 3-D math for the engine samples
// ===========================================================================
#include <cmath>
#include <algorithm>
#include <cstdint>

// ---------------------------------------------------------------------------
// Basic types
// ---------------------------------------------------------------------------
struct Vec2 { float x = 0, y = 0; };

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    Vec3 operator*(float s)        const { return {x*s,   y*s,   z*s  }; }
    Vec3 operator/(float s)        const { return {x/s,   y/s,   z/s  }; }
    Vec3 operator-()               const { return {-x,    -y,    -z   }; }
    Vec3& operator+=(const Vec3& o){ x+=o.x; y+=o.y; z+=o.z; return *this; }
    Vec3& operator-=(const Vec3& o){ x-=o.x; y-=o.y; z-=o.z; return *this; }
    Vec3& operator*=(float s)      { x*=s; y*=s; z*=s; return *this; }
    float length()   const { return std::sqrt(x*x + y*y + z*z); }
    Vec3  normalized() const {
        float l = length();
        return l > 1e-7f ? Vec3{x/l, y/l, z/l} : Vec3{0,0,0};
    }
};

struct Vec4 { float x = 0, y = 0, z = 0, w = 0; };

// Column-major 4x4 matrix  (m[col*4 + row])
struct Mat4 { float m[16] = {}; };

// ---------------------------------------------------------------------------
// Vector math
// ---------------------------------------------------------------------------
inline float dot(const Vec3& a, const Vec3& b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return { a.y*b.z - a.z*b.y,
             a.z*b.x - a.x*b.z,
             a.x*b.y - a.y*b.x };
}

// ---------------------------------------------------------------------------
// Matrix construction  (all column-major, matching GLSL/Vulkan convention)
// ---------------------------------------------------------------------------
inline Mat4 identity() {
    Mat4 m;
    m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.f;
    return m;
}

inline Mat4 translate(const Vec3& v) {
    Mat4 m = identity();
    m.m[12] = v.x; m.m[13] = v.y; m.m[14] = v.z;
    return m;
}

inline Mat4 makeScale(const Vec3& s) {
    Mat4 m = identity();
    m.m[0] = s.x; m.m[5] = s.y; m.m[10] = s.z;
    return m;
}

// Rotation around X – consistent with RH convention used in project
inline Mat4 rotateX(float angle) {
    Mat4 m = identity();
    float c = std::cos(angle), s = std::sin(angle);
    m.m[5] = c;  m.m[6] = -s;
    m.m[9] = s;  m.m[10] = c;
    return m;
}
inline Mat4 rotateY(float angle) {
    Mat4 m = identity();
    float c = std::cos(angle), s = std::sin(angle);
    m.m[0] = c;  m.m[2] = s;
    m.m[8] = -s; m.m[10] = c;
    return m;
}
inline Mat4 rotateZ(float angle) {
    Mat4 m = identity();
    float c = std::cos(angle), s = std::sin(angle);
    m.m[0] = c;  m.m[1] = s;
    m.m[4] = -s; m.m[5] = c;
    return m;
}

// Matrix multiplication: returns a * b
inline Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 4; ++col)
            for (int k = 0; k < 4; ++k)
                r.m[col*4+row] += a.m[k*4+row] * b.m[col*4+k];
    return r;
}

// Mat4 * Vec4
inline Vec4 mulMV(const Mat4& m, Vec4 v) {
    return {
        m.m[ 0]*v.x + m.m[ 4]*v.y + m.m[ 8]*v.z + m.m[12]*v.w,
        m.m[ 1]*v.x + m.m[ 5]*v.y + m.m[ 9]*v.z + m.m[13]*v.w,
        m.m[ 2]*v.x + m.m[ 6]*v.y + m.m[10]*v.z + m.m[14]*v.w,
        m.m[ 3]*v.x + m.m[ 7]*v.y + m.m[11]*v.z + m.m[15]*v.w,
    };
}

// ---------------------------------------------------------------------------
// Camera matrices
// ---------------------------------------------------------------------------
inline Mat4 perspective(float fovY, float aspect, float nearZ, float farZ) {
    Mat4 m;
    float t = std::tan(fovY * 0.5f);
    m.m[0]  =  1.f / (aspect * t);
    m.m[5]  = -1.f / t;              // Vulkan Y-flip
    m.m[10] =  farZ / (nearZ - farZ);
    m.m[11] = -1.f;
    m.m[14] = (farZ * nearZ) / (nearZ - farZ);
    return m;
}

inline Mat4 ortho(float l, float r, float b, float t, float nearZ, float farZ) {
    Mat4 m;
    m.m[0]  =  2.f / (r - l);
    m.m[5]  =  2.f / (t - b);
    m.m[10] = -1.f / (farZ - nearZ);
    m.m[12] = -(r + l) / (r - l);
    m.m[13] = -(t + b) / (t - b);
    m.m[14] = -nearZ / (farZ - nearZ);
    m.m[15] =  1.f;
    return m;
}

inline Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
    Vec3 f = (center - eye).normalized();
    Vec3 r = cross(f, up).normalized();
    Vec3 u = cross(r, f);
    Mat4 m = identity();
    m.m[0] = r.x;  m.m[4] = r.y;  m.m[8]  = r.z;
    m.m[1] = u.x;  m.m[5] = u.y;  m.m[9]  = u.z;
    m.m[2] = -f.x; m.m[6] = -f.y; m.m[10] = -f.z;
    m.m[12] = -dot(r, eye);
    m.m[13] = -dot(u, eye);
    m.m[14] =  dot(f, eye);
    return m;
}

// ---------------------------------------------------------------------------
// Ray / projection math
// ---------------------------------------------------------------------------

// Project world-space point to 2-D screen coordinates.
// Returns (-9999,-9999) for points behind the camera.
inline Vec2 worldToScreen(const Vec3& p, const Mat4& view, const Mat4& proj,
                           float screenW, float screenH) {
    Vec4 v = mulMV(view, {p.x, p.y, p.z, 1.f});
    Vec4 c = mulMV(proj, v);
    if (std::abs(c.w) < 1e-6f || c.w < 0.f) return {-9999.f, -9999.f};
    float ndcX = c.x / c.w;
    float ndcY = c.y / c.w;  // Vulkan proj already has m[5]<0; (ndcY+1)*0.5*H maps -1→top, +1→bottom
    return { (ndcX + 1.f) * 0.5f * screenW,
             (ndcY + 1.f) * 0.5f * screenH };
}

// Build a world-space ray direction from a screen-space mouse position.
// proj.m[5] is negative (Vulkan Y-flip); this undoes that flip.
inline Vec3 screenToWorldRay(float mx, float my, float screenW, float screenH,
                              const Mat4& view, const Mat4& proj) {
    float ndcX = (mx / screenW) * 2.f - 1.f;
    float ndcY = (my / screenH) * 2.f - 1.f;
    // Unproject to view space.
    // proj.m[5] is negative (Vulkan Y-flip); dividing by it correctly inverts ndcY.
    float vx = ndcX / proj.m[0];
    float vy = ndcY / proj.m[5];  // m[5]<0: top pixel (ndcY<0) → positive view-Y ✓
    // Right / up / forward from the view matrix (rotation-transpose = inverse)
    Vec3 right   = { view.m[0], view.m[4], view.m[8]  };
    Vec3 up      = { view.m[1], view.m[5], view.m[9]  };
    Vec3 forward = {-view.m[2],-view.m[6],-view.m[10] }; // camera look direction
    return Vec3{
        right.x*vx + up.x*vy + forward.x,
        right.y*vx + up.y*vy + forward.y,
        right.z*vx + up.z*vy + forward.z
    }.normalized();
}

// Closest distance between an infinite ray and a finite line segment.
// t_line receives the parametric position along lineDir closest to the ray.
inline float closestPointOnLine(Vec3 rayOrig, Vec3 rayDir,
                                 Vec3 lineOrig, Vec3 lineDir,
                                 float& t_line) {
    Vec3 w  = rayOrig - lineOrig;
    float a = dot(rayDir, rayDir);
    float b = dot(rayDir, lineDir);
    float c = dot(lineDir, lineDir);
    float d = dot(rayDir, w);
    float e = dot(lineDir, w);
    float denom = a*c - b*b;
    float t_ray;
    if (std::abs(denom) < 1e-7f) {
        t_ray = 0.f;
        t_line = (c > 1e-7f) ? e / c : 0.f;
    } else {
        t_ray  = (b*e - c*d) / denom;
        t_line = (a*e - b*d) / denom;
    }
    Vec3 p1 = rayOrig   + rayDir   * t_ray;
    Vec3 p2 = lineOrig  + lineDir  * t_line;
    return (p1 - p2).length();
}

// Ray–plane intersection; returns t along ray (negative = no hit in front).
inline float rayPlaneIntersect(Vec3 rayOrig, Vec3 rayDir,
                                Vec3 planePoint, Vec3 planeNormal) {
    float denom = dot(planeNormal, rayDir);
    if (std::abs(denom) < 1e-7f) return -1.f;
    return dot(planeNormal, planePoint - rayOrig) / denom;
}

// Ray–sphere intersection; returns t (negative = miss).
inline float raySphereIntersect(Vec3 rayOrig, Vec3 rayDir, Vec3 center, float radius) {
    Vec3 oc = rayOrig - center;
    float b = dot(oc, rayDir);
    float c = dot(oc, oc) - radius * radius;
    float disc = b*b - c;
    if (disc < 0.f) return -1.f;
    float sq = std::sqrt(disc);
    float t = -b - sq;
    if (t > 0.f) return t;
    t = -b + sq;
    return t > 0.f ? t : -1.f;
}

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------
static constexpr float PI      = 3.14159265358979f;
static constexpr float DEG2RAD = PI / 180.f;
static constexpr float RAD2DEG = 180.f / PI;
