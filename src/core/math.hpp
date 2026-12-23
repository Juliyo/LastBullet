#pragma once
// Small math vocabulary shared by every module. The simulation does not depend
// on raylib or Bullet types so it can run headless on the dedicated server.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lb
{
inline constexpr float kPi = 3.14159265358979f;

struct Vec3
{
    float x = 0, y = 0, z = 0;
    constexpr Vec3 operator+(Vec3 b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }
    constexpr Vec3 operator-(Vec3 b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }
    constexpr Vec3 operator-() const
    {
        return {-x, -y, -z};
    }
    constexpr Vec3 operator*(float s) const
    {
        return {x * s, y * s, z * s};
    }
    constexpr Vec3 operator/(float s) const
    {
        return {x / s, y / s, z / s};
    }
    constexpr Vec3 operator*(Vec3 b) const
    {
        return {x * b.x, y * b.y, z * b.z};
    }
    Vec3 &operator+=(Vec3 b)
    {
        return *this = *this + b;
    }
    Vec3 &operator-=(Vec3 b)
    {
        return *this = *this - b;
    }
    Vec3 &operator*=(float s)
    {
        return *this = *this * s;
    }
    constexpr bool operator==(const Vec3 &) const = default;
    constexpr float dot(Vec3 b) const
    {
        return x * b.x + y * b.y + z * b.z;
    }
    constexpr Vec3 cross(Vec3 b) const
    {
        return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
    }
    float length() const
    {
        return std::sqrt(dot(*this));
    }
    constexpr float lengthSq() const
    {
        return dot(*this);
    }
    Vec3 normalized() const
    {
        float l = length();
        return l > 1e-6f ? *this / l : Vec3{};
    }
    constexpr Vec3 flat() const
    {
        return {x, 0, z};
    }
};
inline Vec3 lerp(Vec3 a, Vec3 b, float t)
{
    return a + (b - a) * t;
}
inline float distance(Vec3 a, Vec3 b)
{
    return (a - b).length();
}
inline float wrapAngle(float a)
{
    return std::remainder(a, 2 * kPi);
}
inline float radians(float degrees)
{
    return degrees * kPi / 180.f;
}

// Yaw 0 looks down -Z (OpenGL convention used by the original engine).
inline Vec3 forwardFrom(float yaw, float pitch = 0)
{
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}
inline Vec3 rightFrom(float yaw)
{
    return {std::cos(yaw), 0, std::sin(yaw)};
}
inline float yawTowards(Vec3 d)
{
    return std::atan2(d.x, -d.z);
}
inline float pitchTowards(Vec3 d)
{
    return std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z));
}

// Row-major 3x3 rotation. Columns are the local axes in world space.
struct Mat3
{
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    Vec3 operator*(Vec3 v) const
    {
        return {m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
                m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z};
    }
    Mat3 operator*(const Mat3 &b) const
    {
        Mat3 r;
        for (int i = 0; i < 3; i++)
        {
            for (int j = 0; j < 3; j++)
            {
                r.m[i][j] = m[i][0] * b.m[0][j] + m[i][1] * b.m[1][j] + m[i][2] * b.m[2][j];
            }
        }
        return r;
    }
    Vec3 column(int c) const
    {
        return {m[0][c], m[1][c], m[2][c]};
    }
    static Mat3 rotationX(float a)
    {
        float c = std::cos(a), s = std::sin(a);
        return {{{1, 0, 0}, {0, c, -s}, {0, s, c}}};
    }
    Mat3 transposed() const
    {
        return {{{m[0][0], m[1][0], m[2][0]}, {m[0][1], m[1][1], m[2][1]}, {m[0][2], m[1][2], m[2][2]}}};
    }
    static Mat3 rotationY(float a)
    {
        float c = std::cos(a), s = std::sin(a);
        return {{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}};
    }
    static Mat3 rotationZ(float a)
    {
        float c = std::cos(a), s = std::sin(a);
        return {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
    }
    // Same composition as TModelEstatico::setRotationXYZ in the 2017 engine.
    static Mat3 fromEulerYXZ(Vec3 degrees)
    {
        return rotationY(radians(degrees.y)) * rotationX(radians(degrees.x)) * rotationZ(radians(degrees.z));
    }
};

inline Mat3 fromColumns(Vec3 a, Vec3 b, Vec3 c)
{
    return {{
        {a.x, b.x, c.x},
        {a.y, b.y, c.y},
        {a.z, b.z, c.z}
    }};
}

// A rotation of angle radians about a unit axis.
inline Mat3 aboutAxis(Vec3 axis, float angle, const Mat3& basis = {})
{
    const float c = std::cos(angle);
    const float s = std::sin(angle);

    auto rotate = [&](Vec3 v)
    {
        return v * c
            + axis.cross(v) * s
            + axis * (axis.dot(v) * (1.f - c));
    };

    return fromColumns(
        rotate(basis.column(0)),
        rotate(basis.column(1)),
        rotate(basis.column(2))
    );
}

struct Aabb
{
    Vec3 min, max;
    bool contains(Vec3 p) const
    {
        return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y && p.z >= min.z && p.z <= max.z;
    }
};

// Distance along a normalized ray to an axis aligned box, or a negative value.
inline float rayBox(Vec3 origin, Vec3 dir, const Aabb &box)
{
    float near = 0, far = 1e30f;
    const float o[3] = {origin.x, origin.y, origin.z}, d[3] = {dir.x, dir.y, dir.z};
    const float lo[3] = {box.min.x, box.min.y, box.min.z}, hi[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; i++)
    {
        if (std::abs(d[i]) < 1e-7f)
        {
            if (o[i] < lo[i] || o[i] > hi[i])
            {
                return -1;
            }
            continue;
        }
        float a = (lo[i] - o[i]) / d[i], b = (hi[i] - o[i]) / d[i];
        near = std::max(near, std::min(a, b));
        far = std::min(far, std::max(a, b));
        if (near > far)
        {
            return -1;
        }
    }
    return near;
}

// Deterministic generator: the server and tests must reproduce matches.
class Random
{
    uint32_t state;

  public:
    explicit Random(uint32_t seed = 2561) : state(seed ? seed : 1)
    {
    }
    uint32_t next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    int below(int n)
    {
        return n > 0 ? int(next() % uint32_t(n)) : 0;
    }
    float unit()
    {
        return (next() >> 8) * (1.f / 16777216.f);
    }
    float range(float a, float b)
    {
        return a + (b - a) * unit();
    }
};
} // namespace lb
