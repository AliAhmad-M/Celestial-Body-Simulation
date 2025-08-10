#include "engine.h"
#include "../vector3/vector3.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

int CreateBody(Engine* engine, float mass, float radius, Vector3 position, Color color) {
	// Create a new celestial body
	CelestialBody body = {
		.mass = mass,
		.radius = radius,
		.currentPosition = position,
		.previousPosition = position,
		.color = color
	};

	// Add the body to the engine
	int index = engine->celestialBodyCount;
	engine->bodies[index] = body;
	engine->celestialBodyCount++;

	return index;
}

void DrawSpacetimeGrid(Engine* engine, int gridSize, float spacing) {
	const float GRID_EXTENT = gridSize * spacing * 0.5f;
	const float MIN_GRID_Y = 0.0f;
	const float WARP_SCALE = 1.7f;
	const float FALLOFF = 1.0f;

	// Allocate memory for grid points and depths
	Vector3** gridPoints = malloc((gridSize + 1) * sizeof(Vector3*));
	float** depths = malloc((gridSize + 1) * sizeof(float*));

	for (int i = 0; i <= gridSize; i++) {
		gridPoints[i] = malloc((gridSize + 1) * sizeof(Vector3));
		depths[i] = malloc((gridSize + 1) * sizeof(float));
	}

	float maxDepth = 0.0f;

	// Calculate all grid points and find maximum depth
	for (int i = 0; i <= gridSize; i++) {
		for (int j = 0; j <= gridSize; j++) {
			float x = -GRID_EXTENT + (i * spacing);
			float z = -GRID_EXTENT + (j * spacing);
			float y = 0.0f;

			// Apply gravitational bending from all celestial bodies
			for (int bodyIndex = 0; bodyIndex < engine->celestialBodyCount; bodyIndex++) {
				CelestialBody* body = &engine->bodies[bodyIndex];

				float dx = x - body->currentPosition.x;
				float dz = z - body->currentPosition.z;
				float distance = sqrtf(dx * dx + dz * dz);

				if (distance < 0.1f) distance = 0.1f;

				// Warp effect: mass scaled by warpScale and distance falloff
				float gravitationalEffect = (body->mass * WARP_SCALE) / powf(distance, FALLOFF);

				// Limit depth to avoid extreme warping
				float maxDepthForBody = body->mass * WARP_SCALE * 1.5f;
				gravitationalEffect = fminf(gravitationalEffect, maxDepthForBody);

				y -= gravitationalEffect;
			}

			// Clamp to minimum Y offset
			y = fmaxf(y, MIN_GRID_Y - 16.0f);

			gridPoints[i][j] = (Vector3){ x, y, z };
			depths[i][j] = -y;  // Store positive depth value
			maxDepth = fmaxf(maxDepth, depths[i][j]);
		}
	}

	// Draw grid lines with color based on depth
	for (int i = 0; i <= gridSize; i++) {
		for (int j = 0; j < gridSize; j++) {
			float avgDepth = (depths[i][j] + depths[i][j + 1]) * 0.5f;
			float normalizedDepth = maxDepth > 0 ? avgDepth / maxDepth : 0;

			Color lineColor = {
				.r = (unsigned char)(normalizedDepth * 255),
				.g = 128,
				.b = (unsigned char)((1.0f - normalizedDepth) * 255),
				.a = 255
			};

			DrawLine3D(gridPoints[i][j], gridPoints[i][j + 1], lineColor);
		}
	}

	for (int j = 0; j <= gridSize; j++) {
		for (int i = 0; i < gridSize; i++) {
			float avgDepth = (depths[i][j] + depths[i + 1][j]) * 0.5f;
			float normalizedDepth = maxDepth > 0 ? avgDepth / maxDepth : 0;

			Color lineColor = {
				.r = (unsigned char)(normalizedDepth * 255),
				.g = 128,
				.b = (unsigned char)((1.0f - normalizedDepth) * 255),
				.a = 255
			};

			DrawLine3D(gridPoints[i][j], gridPoints[i + 1][j], lineColor);
		}
	}

	// Free allocated memory
	for (int i = 0; i <= gridSize; i++) {
		free(gridPoints[i]);
		free(depths[i]);
	}
	free(gridPoints);
	free(depths);
}

Engine* EngineInit(const char* title, int screenWidth, int screenHeight, int targetFPS) {
	// Validate parameters
	if (screenWidth < 0 || screenHeight < 0 || targetFPS < 0) {
		fprintf(stderr, "Invalid arguments for engine initialization\n");
		return NULL;
	}

	// Initialize raylib
	InitWindow(screenWidth, screenHeight, title);

	if (!IsWindowReady()) {
		fprintf(stderr, "Window initialization failed\n");
		return NULL;
	}

	SetTargetFPS(targetFPS);

	// Allocate memory
	Engine* engine = malloc(sizeof(Engine));
	if (!engine) {
		fprintf(stderr, "Error while initializing engine\n");
		return NULL;
	}

	// Assign properties
	engine->title = title;
	engine->screenWidth = screenWidth;
	engine->screenHeight = screenHeight;
	engine->targetFPS = targetFPS;

	Camera3D camera = {
		.position	= (Vector3){ 0.0f, 12.0f, 24.0f },
		.target		= (Vector3){ 0.0f, 0.0f, 0.0f },
		.up			= (Vector3){ 0.0f, 1.0f, 0.0f },
		.fovy		= 70.0f,
		.projection = CAMERA_PERSPECTIVE
	};

	engine->camera = camera;

	// Allocate memory for celestial bodies array
	engine->bodies = malloc(sizeof(CelestialBody) * MAX_CELESTIAL_BODY_COUNT);
	if (!engine->bodies) {
		fprintf(stderr, "Error while initializing engine\n");
		free(engine);
		return NULL;
	}
	engine->celestialBodyCount = 0;

	return engine;
}

void EngineRender(Engine* engine) {
	const float MIN_Y_POSITION = 0.0f;

	DrawSpacetimeGrid(engine, 48, 0.5f);
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		CelestialBody* body = &engine->bodies[i];

		// Calculate position to draw the body at
		Vector3 position = body->currentPosition;
		position.y = max(MIN_Y_POSITION, position.y);

		DrawSphere(position, body->radius, body->color);
	}
}

void EngineUpdate(Engine* engine) {
	int sunIndex = CreateBody(engine, 20.0f, 2.000f, (Vector3){ 0.0f, 0.0f, 0.0f }, YELLOW);
	int earthIndex  = CreateBody(engine, 0.35f, 0.500f, (Vector3){ 8.0f, 0.0f, 0.0f }, SKYBLUE);

	// Add an initial perpendicular velocity for orbit
	engine->bodies[earthIndex].currentPosition.z += 0.025f;

	while (!WindowShouldClose()) {
		HideCursor();
		UpdateCamera(&engine->camera, CAMERA_PERSPECTIVE);	

		BeginDrawing();
		ClearBackground(BLACK);
		BeginMode3D(engine->camera);

		EngineRender(engine);
		ResolveAll(engine->bodies, engine->celestialBodyCount, GetFrameTime());

		EndMode3D();
		DrawFPS(12, 16);
		EndDrawing();
	}
}

void EngineDestroy(Engine* engine) {
	free(engine);
	CloseWindow();
}