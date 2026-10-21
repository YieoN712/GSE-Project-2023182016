#pragma once

#include <cmath>
#include <algorithm>

struct Vec3
{
    float x, y, z;

    Vec3(float x_ = 0, float y_ = 0, float z_ = 0) : x(x_), y(y_), z(z_)
    {
    }

    Vec3 operator+(const Vec3& v) const
    {
        return Vec3(x + v.x, y + v.y, z + v.z);
    }

    Vec3 operator-(const Vec3& v) const
    {
        return Vec3(x - v.x, y - v.y, z - v.z);
    }

    Vec3 operator*(float s) const
    {
        return Vec3(x * s, y * s, z * s);
    }
};

inline float Dot(const Vec3& a, const Vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return Vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

inline float Length(const Vec3& v)
{
    return std::sqrt(Dot(v, v));
}

inline Vec3 Normalize(const Vec3& v)
{
    float n = Length(v);
    return n > 0.00001f ? v * (1.0f / n) : Vec3();
}

inline float Clamp(float v, float lo, float hi)
{
    return (std::max)(lo, (std::min)(hi, v));
}

struct Color
{
    float r, g, b, a;

    Color(float r_ = 1, float g_ = 1, float b_ = 1, float a_ = 1) : r(r_), g(g_), b(b_), a(a_)
    {
    }
};

// Column-major matrices, column vectors; Y is up in the 3D world.
struct Mat4
{
    float m[16] = {};

    static Mat4 Ortho(float left, float right, float bottom, float top, float nearZ, float farZ)
    {
        Mat4 r;
        r.m[0] = 2 / (right - left);
        r.m[5] = 2 / (top - bottom);
        r.m[10] = -2 / (farZ - nearZ);
        r.m[12] = -(right + left) / (right - left);
        r.m[13] = -(top + bottom) / (top - bottom);
        r.m[14] = -(farZ + nearZ) / (farZ - nearZ);
        r.m[15] = 1;
        return r;
    }

    static Mat4 LookAt(const Vec3& eye, const Vec3& target)
    {
        Vec3 f = Normalize(target - eye), s = Normalize(Cross(f, Vec3(0, 1, 0))), u = Cross(s, f);
        Mat4 r;
        r.m[0] = s.x;
        r.m[4] = s.y;
        r.m[8] = s.z;
        r.m[1] = u.x;
        r.m[5] = u.y;
        r.m[9] = u.z;
        r.m[2] = -f.x;
        r.m[6] = -f.y;
        r.m[10] = -f.z;
        r.m[12] = -Dot(s, eye);
        r.m[13] = -Dot(u, eye);
        r.m[14] = Dot(f, eye);
        r.m[15] = 1;
        return r;
    }

    Mat4 operator*(const Mat4& b) const
    {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row)
                for (int k = 0; k < 4; ++k)
                    r.m[c * 4 + row] += m[k * 4 + row] * b.m[c * 4 + k];
        return r;
    }
};
