#pragma once

// Direct3D 8 Left-Handed row-vector 3D math matching Osaka Simulator's Hg engine.
// Verified on all 57 joints of model04/OSAKA.hgm: max |InvBind * World_bind - I| = 0.000025.
//
// Convention:
//   - Row-vector multiplication: v_out = v_in * M_local * M_parent
//   - Local TRS: M_local = Scale * Rx(+rx) * Ry(+ry) * Rz(+rz) * Translate
//   - Skinning:  M_bone  = InvBind * World_joint
//   - OpenGL upload: row-major Mat4 memory equals column-major Mat4^T, so passing
//     &mat.m[0][0] with transpose=GL_FALSE computes M_gl * v_in == (v_in * M_d3d)^T directly.

#include <array>
#include <cmath>

namespace osaka::render {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Vec4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

struct Mat4 {
    float m[4][4] = {
        {1.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 1.0f},
    };

    const float* data() const { return &m[0][0]; }
    float* data() { return &m[0][0]; }
};

inline Vec3 vec3_sub(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 vec3_add(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Vec3 vec3_scale(Vec3 v, float s) {
    return {v.x * s, v.y * s, v.z * s};
}

inline float vec3_dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 vec3_cross(Vec3 a, Vec3 b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

inline Vec3 vec3_normalize(Vec3 v) {
    const float len = std::sqrt(vec3_dot(v, v));
    if (len < 1e-7f) {
        return {0.0f, 0.0f, 0.0f};
    }
    return vec3_scale(v, 1.0f / len);
}

inline Mat4 mat4_identity() {
    return Mat4{};
}

inline Mat4 mat4_from_row_major(const std::array<float, 16>& arr) {
    Mat4 r;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            r.m[row][col] = arr[static_cast<size_t>(row * 4 + col)];
        }
    }
    return r;
}

inline Mat4 mat4_mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            r.m[row][col] = a.m[row][0] * b.m[0][col] + a.m[row][1] * b.m[1][col] +
                            a.m[row][2] * b.m[2][col] + a.m[row][3] * b.m[3][col];
        }
    }
    return r;
}

inline Mat4 mat4_scale(float sx, float sy, float sz) {
    Mat4 r{};
    r.m[0][0] = sx;
    r.m[1][1] = sy;
    r.m[2][2] = sz;
    return r;
}

inline Mat4 mat4_translate(float tx, float ty, float tz) {
    Mat4 r{};
    r.m[3][0] = tx;
    r.m[3][1] = ty;
    r.m[3][2] = tz;
    return r;
}

// Direct3D Left-Handed rotation matrices (row-vector convention).
inline Mat4 mat4_rot_x_lh(float a) {
    const float c = std::cos(a);
    const float s = std::sin(a);
    Mat4 r{};
    r.m[1][1] = c;
    r.m[1][2] = s;
    r.m[2][1] = -s;
    r.m[2][2] = c;
    return r;
}

inline Mat4 mat4_rot_y_lh(float a) {
    const float c = std::cos(a);
    const float s = std::sin(a);
    Mat4 r{};
    r.m[0][0] = c;
    r.m[0][2] = -s;
    r.m[2][0] = s;
    r.m[2][2] = c;
    return r;
}

inline Mat4 mat4_rot_z_lh(float a) {
    const float c = std::cos(a);
    const float s = std::sin(a);
    Mat4 r{};
    r.m[0][0] = c;
    r.m[0][1] = s;
    r.m[1][0] = -s;
    r.m[1][1] = c;
    return r;
}

// Exact Hg_Transform local matrix: S * Rx(rx) * Ry(ry) * Rz(rz) * T.
inline Mat4 mat4_hg_trs(const float t[3], const float r[3], const float s[3]) {
    const Mat4 m_s = mat4_scale(s[0], s[1], s[2]);
    const Mat4 m_r = mat4_mul(mat4_mul(mat4_rot_x_lh(r[0]), mat4_rot_y_lh(r[1])),
                              mat4_rot_z_lh(r[2]));
    const Mat4 m_t = mat4_translate(t[0], t[1], t[2]);
    return mat4_mul(mat4_mul(m_s, m_r), m_t);
}

// Direct3D Left-Handed LookAt view matrix (+Z forward, +Y up, +X right).
inline Mat4 mat4_look_at_lh(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 zaxis = vec3_normalize(vec3_sub(target, eye));
    const Vec3 xaxis = vec3_normalize(vec3_cross(up, zaxis));
    const Vec3 yaxis = vec3_cross(zaxis, xaxis);

    Mat4 r{};
    r.m[0][0] = xaxis.x;
    r.m[1][0] = xaxis.y;
    r.m[2][0] = xaxis.z;
    r.m[3][0] = -vec3_dot(xaxis, eye);

    r.m[0][1] = yaxis.x;
    r.m[1][1] = yaxis.y;
    r.m[2][1] = yaxis.z;
    r.m[3][1] = -vec3_dot(yaxis, eye);

    r.m[0][2] = zaxis.x;
    r.m[1][2] = zaxis.y;
    r.m[2][2] = zaxis.z;
    r.m[3][2] = -vec3_dot(zaxis, eye);

    r.m[0][3] = 0.0f;
    r.m[1][3] = 0.0f;
    r.m[2][3] = 0.0f;
    r.m[3][3] = 1.0f;
    return r;
}

// Left-Handed perspective matrix mapping view z in [z_near, z_far] to OpenGL NDC [-1, +1].
inline Mat4 mat4_perspective_lh_gl(float fov_y_rad, float aspect, float z_near, float z_far) {
    const float f = 1.0f / std::tan(fov_y_rad * 0.5f);
    Mat4 r{};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            r.m[i][j] = 0.0f;
        }
    }
    r.m[0][0] = f / aspect;
    r.m[1][1] = f;
    r.m[2][2] = (z_far + z_near) / (z_far - z_near);
    r.m[2][3] = 1.0f;
    r.m[3][2] = -(2.0f * z_far * z_near) / (z_far - z_near);
    return r;
}

} // namespace osaka::render
