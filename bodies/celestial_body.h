#pragma once
#include <raylib.h>

typedef struct {
	float mass;
	float radius;

	Vector3 currentPosition;
	Vector3 previousPosition;

	Color color;

} CelestialBody;

void ResolveAll(CelestialBody* bodies, int count, float dt);
void VerletIntegrate(CelestialBody* body, Vector3 force, float dt);