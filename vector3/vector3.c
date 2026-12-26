#include "vector3.h"

void Vector3Add(Vector3* a, Vector3 b) {
	a->x += b.x;
	a->y += b.y;
	a->z += b.z;
}

void Vector3Sub(Vector3* a, Vector3 b) {
	a->x -= b.x;
	a->y -= b.y;
	a->z -= b.z;
}

void Vector3Mul(Vector3* a, float value) {
	a->x *= value;
	a->y *= value;
	a->z *= value;
}

void Vector3Div(Vector3* a, float value) {
	Vector3Mul(a, 1.0f / value);
}

float Vector3MagSq(Vector3 v)
{
	float value = (v.x * v.x) + (v.y * v.y) + (v.z * v.z);
	return value;
}

