#pragma once
#include <raylib.h>
#include "../bodies/celestial_body.h"

#define MAX_CELESTIAL_BODY_COUNT 32

typedef struct {
	// Screen properties
	const char* title;
	int screenWidth;
	int screenHeight;

	// FPS to run simulation at
	int targetFPS;

	// Engine camera
	Camera3D camera;

	// Celestial bodies
	CelestialBody* bodies;
	int celestialBodyCount;
} Engine;

int CreateBody(Engine* engine, float mass, float radius, Vector3 position, Color color);

Engine* EngineInit(const char* title, int screenWidth, int screenHeight, int targetFPS);
void EngineUpdate(Engine* engine);
void EngineRender(Engine* engine);
void EngineDestroy(Engine* engine);