/*
    Next Engine - ne_math.h
    Utilidades matematicas compartilhadas. Depende apenas de raylib/raymath.
*/
#ifndef NE_MATH_H
#define NE_MATH_H

#include "raylib.h"
#include "raymath.h"
#include <math.h>
#include <stdint.h>
#include <stdbool.h>

#ifndef NE_PI
#define NE_PI 3.14159265358979323846f
#endif
#define NE_DEG2RAD (NE_PI / 180.0f)
#define NE_RAD2DEG (180.0f / NE_PI)
#define NE_EPSILON 1e-5f

static inline float ne_clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float ne_clamp01(float v) { return ne_clampf(v, 0.0f, 1.0f); }
static inline float ne_lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float ne_signf(float v) { return v < 0.0f ? -1.0f : 1.0f; }
static inline float ne_smoothstep(float e0, float e1, float x)
{
    float t = ne_clamp01((x - e0) / (e1 - e0 + 1e-8f));
    return t * t * (3.0f - 2.0f * t);
}
static inline float ne_move_towards(float current, float target, float maxDelta)
{
    float d = target - current;
    if (fabsf(d) <= maxDelta) return target;
    return current + ne_signf(d) * maxDelta;
}
static inline Vector3 ne_v3(float x, float y, float z) { Vector3 v = { x, y, z }; return v; }
static inline Vector3 ne_v3s(float s) { Vector3 v = { s, s, s }; return v; }
static inline Vector4 ne_v4(float x, float y, float z, float w) { Vector4 v = { x, y, z, w }; return v; }
static inline Vector3 ne_v3_lerp(Vector3 a, Vector3 b, float t) { return Vector3Lerp(a, b, ne_clamp01(t)); }
static inline Vector3 ne_v3_flat(Vector3 v) { return ne_v3(v.x, 0.0f, v.z); }
static inline float ne_v3_dot_xz(Vector3 a, Vector3 b) { return a.x * b.x + a.z * b.z; }
static inline Vector3 ne_v3_safe_normalize(Vector3 v)
{
    float l = Vector3Length(v);
    if (l < 1e-6f) return ne_v3(0.0f, 1.0f, 0.0f);
    return Vector3Scale(v, 1.0f / l);
}
static inline Vector3 ne_v3_rotate_y(Vector3 v, float radians)
{
    float c = cosf(radians), s = sinf(radians);
    return ne_v3(v.x * c + v.z * s, v.y, -v.x * s + v.z * c);
}

/* ---- Ruido deterministico (hash + value noise) ---- */
static inline uint32_t ne_hash_u32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
static inline uint32_t ne_hash2(int x, int z, uint32_t seed)
{
    return ne_hash_u32((uint32_t)x * 0x9E3779B1U ^ (uint32_t)z * 0x85EBCA77U ^ seed);
}
static inline float ne_hash01(int x, int z, uint32_t seed)
{
    return (float)(ne_hash2(x, z, seed) & 0x00FFFFFFu) / 16777215.0f;
}
static inline float ne_value_noise(float x, float z, uint32_t seed)
{
    int xi = (int)floorf(x), zi = (int)floorf(z);
    float fx = x - (float)xi, fz = z - (float)zi;
    float ux = fx * fx * (3.0f - 2.0f * fx);
    float uz = fz * fz * (3.0f - 2.0f * fz);
    float a = ne_hash01(xi, zi, seed);
    float b = ne_hash01(xi + 1, zi, seed);
    float c = ne_hash01(xi, zi + 1, seed);
    float d = ne_hash01(xi + 1, zi + 1, seed);
    return ne_lerpf(ne_lerpf(a, b, ux), ne_lerpf(c, d, ux), uz);
}
static inline float ne_fbm(float x, float z, uint32_t seed, int octaves)
{
    float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; ++i)
    {
        sum += ne_value_noise(x * freq, z * freq, seed + (uint32_t)i * 7919u) * amp;
        norm += amp;
        amp *= 0.5f;
        freq *= 2.03f;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

/* ---- AABB ---- */
typedef struct NeAABB {
    Vector3 min;
    Vector3 max;
} NeAABB;

static inline NeAABB ne_aabb(Vector3 center, Vector3 halfExtents)
{
    NeAABB b;
    b.min = Vector3Subtract(center, halfExtents);
    b.max = Vector3Add(center, halfExtents);
    return b;
}
static inline NeAABB ne_aabb_union(NeAABB a, NeAABB b)
{
    NeAABB r;
    r.min = ne_v3(fminf(a.min.x, b.min.x), fminf(a.min.y, b.min.y), fminf(a.min.z, b.min.z));
    r.max = ne_v3(fmaxf(a.max.x, b.max.x), fmaxf(a.max.y, b.max.y), fmaxf(a.max.z, b.max.z));
    return r;
}
static inline NeAABB ne_aabb_expand(NeAABB a, float amount)
{
    NeAABB r;
    r.min = Vector3SubtractValue(a.min, amount);
    r.max = Vector3AddValue(a.max, amount);
    return r;
}
static inline bool ne_aabb_contains(NeAABB a, Vector3 p)
{
    return p.x >= a.min.x && p.x <= a.max.x && p.y >= a.min.y && p.y <= a.max.y && p.z >= a.min.z && p.z <= a.max.z;
}
static inline bool ne_aabb_overlap(NeAABB a, NeAABB b)
{
    return a.min.x <= b.max.x && a.max.x >= b.min.x &&
           a.min.y <= b.max.y && a.max.y >= b.min.y &&
           a.min.z <= b.max.z && a.max.z >= b.min.z;
}
static inline Vector3 ne_aabb_center(NeAABB a) { return Vector3Scale(Vector3Add(a.min, a.max), 0.5f); }
static inline Vector3 ne_aabb_extents(NeAABB a) { return Vector3Scale(Vector3Subtract(a.max, a.min), 0.5f); }

/* ---- Plano de frustum (extraido de uma matriz linha/coluna combinada) ---- */
typedef struct NeFrustum {
    Vector4 planes[6];
} NeFrustum;

static inline NeFrustum ne_frustum_from_matrix(Matrix m)
{
    NeFrustum f;
    /* raylib Matrix: m0..m3 = primeira coluna. Linhas da matriz: (m0,m4,m8,m12), etc. */
    f.planes[0] = ne_v4(m.m3 + m.m0, m.m7 + m.m4, m.m11 + m.m8, m.m15 + m.m12);   /* esquerda */
    f.planes[1] = ne_v4(m.m3 - m.m0, m.m7 - m.m4, m.m11 - m.m8, m.m15 - m.m12);   /* direita */
    f.planes[2] = ne_v4(m.m3 + m.m1, m.m7 + m.m5, m.m11 + m.m9, m.m15 + m.m13);   /* baixo */
    f.planes[3] = ne_v4(m.m3 - m.m1, m.m7 - m.m5, m.m11 - m.m9, m.m15 - m.m13);   /* cima */
    f.planes[4] = ne_v4(m.m3 + m.m2, m.m7 + m.m6, m.m11 + m.m10, m.m15 + m.m14);  /* perto */
    f.planes[5] = ne_v4(m.m3 - m.m2, m.m7 - m.m6, m.m11 - m.m10, m.m15 - m.m14);  /* longe */
    for (int i = 0; i < 6; ++i)
    {
        float len = sqrtf(f.planes[i].x * f.planes[i].x + f.planes[i].y * f.planes[i].y + f.planes[i].z * f.planes[i].z);
        if (len > 1e-6f)
        {
            f.planes[i].x /= len; f.planes[i].y /= len; f.planes[i].z /= len; f.planes[i].w /= len;
        }
    }
    return f;
}
static inline bool ne_frustum_sphere(NeFrustum f, Vector3 center, float radius)
{
    for (int i = 0; i < 6; ++i)
    {
        float d = f.planes[i].x * center.x + f.planes[i].y * center.y + f.planes[i].z * center.z + f.planes[i].w;
        if (d < -radius) return false;
    }
    return true;
}
static inline bool ne_frustum_aabb(NeFrustum f, NeAABB b)
{
    for (int i = 0; i < 6; ++i)
    {
        Vector3 n = ne_v3(f.planes[i].x, f.planes[i].y, f.planes[i].z);
        Vector3 p = ne_v3(n.x > 0 ? b.max.x : b.min.x, n.y > 0 ? b.max.y : b.min.y, n.z > 0 ? b.max.z : b.min.z);
        if (Vector3DotProduct(n, p) + f.planes[i].w < 0.0f) return false;
    }
    return true;
}

/* ---- Quaternions auxiliares ---- */
static inline Quaternion ne_quat_from_yaw(float yaw)
{
    Quaternion q = { 0.0f, sinf(yaw * 0.5f), 0.0f, cosf(yaw * 0.5f) };
    return q;
}
static inline Quaternion ne_quat_mul(Quaternion a, Quaternion b)
{
    Quaternion r;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return r;
}
static inline Quaternion ne_quat_normalize(Quaternion q)
{
    float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (l < 1e-8f) { Quaternion i = { 0, 0, 0, 1 }; return i; }
    Quaternion r = { q.x / l, q.y / l, q.z / l, q.w / l };
    return r;
}
static inline Quaternion ne_quat_integrate(Quaternion q, Vector3 angularVelocity, float dt)
{
    Quaternion w = { angularVelocity.x, angularVelocity.y, angularVelocity.z, 0.0f };
    Quaternion dq = ne_quat_mul(w, q);
    Quaternion r = { q.x + dq.x * 0.5f * dt, q.y + dq.y * 0.5f * dt, q.z + dq.z * 0.5f * dt, q.w + dq.w * 0.5f * dt };
    return ne_quat_normalize(r);
}
static inline Vector3 ne_quat_rotate(Quaternion q, Vector3 v)
{
    Quaternion qv = { v.x, v.y, v.z, 0.0f };
    Quaternion inv = { -q.x, -q.y, -q.z, q.w };
    Quaternion r = ne_quat_mul(ne_quat_mul(q, qv), inv);
    return ne_v3(r.x, r.y, r.z);
}

/* ---- Matrizes de transformacao ---- */
static inline Matrix ne_matrix_trs(Vector3 position, Quaternion rotation, Vector3 scale)
{
    Matrix m = QuaternionToMatrix(rotation);
    m.m0 *= scale.x; m.m1 *= scale.x; m.m2 *= scale.x;
    m.m4 *= scale.y; m.m5 *= scale.y; m.m6 *= scale.y;
    m.m8 *= scale.z; m.m9 *= scale.z; m.m10 *= scale.z;
    m.m12 = position.x; m.m13 = position.y; m.m14 = position.z;
    return m;
}
static inline Matrix ne_matrix_yaw_scale(Vector3 position, float yaw, Vector3 scale)
{
    return ne_matrix_trs(position, ne_quat_from_yaw(yaw), scale);
}
static inline Matrix ne_matrix_from_aabb(NeAABB b)
{
    Vector3 c = ne_aabb_center(b);
    Vector3 e = ne_aabb_extents(b);
    return ne_matrix_trs(c, (Quaternion){ 0, 0, 0, 1 }, e);
}

/* ---- Cores ---- */
static inline Color ne_color_mul(Color c, float f)
{
    return (Color){ (unsigned char)ne_clampf((float)c.r * f, 0, 255), (unsigned char)ne_clampf((float)c.g * f, 0, 255), (unsigned char)ne_clampf((float)c.b * f, 0, 255), c.a };
}
static inline Color ne_color_lerp(Color a, Color b, float t)
{
    return (Color){
        (unsigned char)ne_clampf(ne_lerpf((float)a.r, (float)b.r, t), 0, 255),
        (unsigned char)ne_clampf(ne_lerpf((float)a.g, (float)b.g, t), 0, 255),
        (unsigned char)ne_clampf(ne_lerpf((float)a.b, (float)b.b, t), 0, 255),
        (unsigned char)ne_clampf(ne_lerpf((float)a.a, (float)b.a, t), 0, 255)
    };
}
static inline Vector3 ne_color_to_v3(Color c)
{
    return ne_v3((float)c.r / 255.0f, (float)c.g / 255.0f, (float)c.b / 255.0f);
}

/* ---- Colisao basica ---- */
static inline bool ne_ray_sphere(Vector3 origin, Vector3 dir, Vector3 center, float radius, float *t)
{
    Vector3 oc = Vector3Subtract(origin, center);
    float b = Vector3DotProduct(oc, dir);
    float c = Vector3DotProduct(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return false;
    float sq = sqrtf(disc);
    float t0 = -b - sq;
    float t1 = -b + sq;
    if (t0 < 0.0f) t0 = t1;
    if (t0 < 0.0f) return false;
    *t = t0;
    return true;
}
static inline bool ne_ray_aabb(Vector3 origin, Vector3 dir, NeAABB b, float *t)
{
    float tmin = 0.0f, tmax = 1e30f;
    for (int i = 0; i < 3; ++i)
    {
        float o = (&origin.x)[i];
        float d = (&dir.x)[i];
        float lo = (&b.min.x)[i];
        float hi = (&b.max.x)[i];
        if (fabsf(d) < 1e-8f)
        {
            if (o < lo || o > hi) return false;
        }
        else
        {
            float inv = 1.0f / d;
            float t1 = (lo - o) * inv;
            float t2 = (hi - o) * inv;
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return false;
        }
    }
    *t = tmin;
    return true;
}
static inline float ne_ray_plane(Vector3 origin, Vector3 dir, Vector3 planePoint, Vector3 planeNormal)
{
    float denom = Vector3DotProduct(dir, planeNormal);
    if (fabsf(denom) < 1e-8f) return -1.0f;
    return Vector3DotProduct(Vector3Subtract(planePoint, origin), planeNormal) / denom;
}

#endif /* NE_MATH_H */
