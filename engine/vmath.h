#pragma once
// Small value-type vector helpers used by the presentation layer.
// (Named V3* to avoid clashing with vector3.h and raymath.h.)
#include <raylib.h>
#include <math.h>

#ifdef _MSC_VER
#define VM_INLINE static __inline
#else
#define VM_INLINE static inline
#endif

VM_INLINE Vector3 V3(float x, float y, float z) { Vector3 v = { x, y, z }; return v; }
VM_INLINE Vector3 V3Add(Vector3 a, Vector3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
VM_INLINE Vector3 V3Sub(Vector3 a, Vector3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
VM_INLINE Vector3 V3Scale(Vector3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
VM_INLINE float   V3Dot(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
VM_INLINE Vector3 V3Cross(Vector3 a, Vector3 b) { return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
VM_INLINE float   V3Length(Vector3 a) { return sqrtf(V3Dot(a, a)); }
VM_INLINE float   V3Distance(Vector3 a, Vector3 b) { return V3Length(V3Sub(a, b)); }
VM_INLINE Vector3 V3Normalize(Vector3 a) { float l = V3Length(a); return l > 1e-6f ? V3Scale(a, 1.0f / l) : V3(0.0f, 0.0f, 0.0f); }
VM_INLINE Vector3 V3Lerp(Vector3 a, Vector3 b, float t) { return V3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t); }

VM_INLINE float V2Distance(Vector2 a, Vector2 b) { float dx = a.x - b.x, dy = a.y - b.y; return sqrtf(dx * dx + dy * dy); }

VM_INLINE float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
VM_INLINE float Lerpf(float a, float b, float t) { return a + (b - a) * t; }
VM_INLINE float Smoothstep(float e0, float e1, float x) { float t = Clampf((x - e0) / (e1 - e0), 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

VM_INLINE Color LerpColor(Color a, Color b, float t) {
	t = Clampf(t, 0.0f, 1.0f);
	Color c = {
		(unsigned char)(a.r + (b.r - a.r) * t),
		(unsigned char)(a.g + (b.g - a.g) * t),
		(unsigned char)(a.b + (b.b - a.b) * t),
		(unsigned char)(a.a + (b.a - a.a) * t)
	};
	return c;
}

VM_INLINE Color WithAlpha(Color c, float alpha01) {
	c.a = (unsigned char)(Clampf(alpha01, 0.0f, 1.0f) * 255.0f);
	return c;
}

