#pragma once
#include <raylib.h>

// Newtonian gravitational constant in simulation units
#define GRAVITATIONAL_CONSTANT 1.0

// Max no. of bodies the engine handles in a single call
#define CELESTIAL_MAX_BODIES 64

typedef struct {
	float mass;
	float radius;

	Vector3 currentPosition;
	Vector3 previousPosition;

	Color color;

} CelestialBody;

// Advances every body by one time step using Newtonian gravity + position Verlet integration.
void ResolveAll(CelestialBody* bodies, int count, float dt);
void VerletIntegrate(CelestialBody* body, Vector3 force, float dt);