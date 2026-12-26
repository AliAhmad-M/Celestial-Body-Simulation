#include "celestial_body.h"
#include "../vector3/vector3.h"
#include <math.h>
#include <stdio.h>
#include <float.h>

#define G GRAVITATIONAL_CONSTANT

void ResolveAll(CelestialBody* bodies, int count, float dt) {
    if (count < 0 || count > CELESTIAL_MAX_BODIES) {
        fprintf(stderr, "Error resolving gravities, invalid count");
        return;
    }

    // Net force acting on every body this step
    Vector3 netForce[CELESTIAL_MAX_BODIES] = { 0 };

    // Resolve gravity on all body pairs
    for (int i = 0; i < count; i++) {
        CelestialBody* bodyA = &bodies[i];

        for (int j = i + 1; j < count; j++) {
            CelestialBody* bodyB = &bodies[j];

            double M = bodyA->mass;
            double m = bodyB->mass;

            // Line vector from body A to body B
            Vector3 ab = bodyB->currentPosition;
            Vector3Sub(&ab, bodyA->currentPosition);

            // Distance between body A and B
            float r = sqrtf(Vector3MagSq(ab)) + FLT_EPSILON;

            // Magnitude and the direction of force
            float F = (float)(G * M * m / (r * r));
            Vector3 direction = ab;
            Vector3Div(&direction, r);

            // Gravitational forces
            Vector3 forceOnA = direction;  // Force applied on A by B
            Vector3Mul(&forceOnA, F);

            Vector3 forceOnB = direction;  // Force applied on B by A
            Vector3Mul(&forceOnB, -F);

            Vector3Add(&netForce[i], forceOnA);
            Vector3Add(&netForce[j], forceOnB);
        }
    }

    // Integrate every body once with its accumulated force
    for (int i = 0; i < count; i++) {
        VerletIntegrate(&bodies[i], netForce[i], dt);
    }
}

void VerletIntegrate(CelestialBody* body, Vector3 force, float dt) {
    // Calculate the acceleration
    Vector3 acceleration = force;
    Vector3Div(&acceleration, body->mass);

    // Verlet integration: x(t+dt) = 2 * x(t) - x(t-dt) + a * dt^2
    Vector3 newPosition = body->currentPosition;
    Vector3Mul(&newPosition, 2.0f);                     // 2 * x(t)
    Vector3Sub(&newPosition, body->previousPosition);   // - x(t-dt)

    Vector3 accelTerm = acceleration;
    Vector3Mul(&accelTerm, dt * dt);
    Vector3Add(&newPosition, accelTerm);                // + a * dt^2

    body->previousPosition = body->currentPosition;
    body->currentPosition = newPosition;
}