// hawk_math.h - vector and matrix math for Hawk Engine.
// Conventions: left-handed, Y up, +Z forward (the Direct3D default).
// Matrices are row-major and vectors are row vectors, so a point transforms as p' = p * M.
#pragma once

#include <cmath>

namespace hawk {

constexpr float kPi = 3.14159265358979323846f;

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline Vec3 Cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float Length(const Vec3& v) { return std::sqrt(Dot(v, v)); }

// Returns a zero vector instead of dividing by zero.
inline Vec3 Normalize(const Vec3& v) {
    const float len = Length(v);
    if (len < 1e-8f) return {0.0f, 0.0f, 0.0f};
    return v * (1.0f / len);
}

struct Mat4 {
    float m[4][4] = {};
};

inline Mat4 Identity() {
    Mat4 r;
    for (int i = 0; i < 4; ++i) r.m[i][i] = 1.0f;
    return r;
}

// Returns a * b. Transforming by the result is the same as transforming by a first, then b.
inline Mat4 Multiply(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) sum += a.m[i][k] * b.m[k][j];
            r.m[i][j] = sum;
        }
    }
    return r;
}

inline Mat4 Scale(const Vec3& s) {
    Mat4 r = Identity();
    r.m[0][0] = s.x;
    r.m[1][1] = s.y;
    r.m[2][2] = s.z;
    return r;
}

inline Mat4 Translate(const Vec3& t) {
    Mat4 r = Identity();
    r.m[3][0] = t.x;
    r.m[3][1] = t.y;
    r.m[3][2] = t.z;
    return r;
}

inline Mat4 RotateX(float angle) {
    Mat4 r = Identity();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    r.m[1][1] = c;
    r.m[1][2] = s;
    r.m[2][1] = -s;
    r.m[2][2] = c;
    return r;
}

inline Mat4 RotateY(float angle) {
    Mat4 r = Identity();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    r.m[0][0] = c;
    r.m[0][2] = -s;
    r.m[2][0] = s;
    r.m[2][2] = c;
    return r;
}

inline Mat4 RotateZ(float angle) {
    Mat4 r = Identity();
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    r.m[0][0] = c;
    r.m[0][1] = s;
    r.m[1][0] = -s;
    r.m[1][1] = c;
    return r;
}

// Left-handed view matrix, the same as DirectX's XMMatrixLookAtLH.
inline Mat4 LookAtLH(const Vec3& eye, const Vec3& target, const Vec3& up) {
    const Vec3 z = Normalize(target - eye);
    const Vec3 x = Normalize(Cross(up, z));
    const Vec3 y = Cross(z, x);
    Mat4 r = Identity();
    r.m[0][0] = x.x;
    r.m[0][1] = y.x;
    r.m[0][2] = z.x;
    r.m[1][0] = x.y;
    r.m[1][1] = y.y;
    r.m[1][2] = z.y;
    r.m[2][0] = x.z;
    r.m[2][1] = y.z;
    r.m[2][2] = z.z;
    r.m[3][0] = -Dot(x, eye);
    r.m[3][1] = -Dot(y, eye);
    r.m[3][2] = -Dot(z, eye);
    return r;
}

// Left-handed perspective projection with depth in [0, 1], the same as XMMatrixPerspectiveFovLH.
inline Mat4 PerspectiveFovLH(float fovY, float aspect, float zNear, float zFar) {
    Mat4 r;
    const float yScale = 1.0f / std::tan(fovY * 0.5f);
    const float xScale = yScale / aspect;
    const float q = zFar / (zFar - zNear);
    r.m[0][0] = xScale;
    r.m[1][1] = yScale;
    r.m[2][2] = q;
    r.m[2][3] = 1.0f;
    r.m[3][2] = -q * zNear;
    return r;
}

}  // namespace hawk
