#include "engine.h"
#include "vmath.h"
#include "render.h"
#include "scenarios.h"
#include "camera_controller.h"
#include "interaction.h"
#include "../ui/ui.h"
#include "../ui/hud.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <float.h>

const Color BODY_PALETTE[BODY_PALETTE_COUNT] = {
	{ 255, 204,  90, 255 },   // Gold
	{ 255, 128,  64, 255 },   // Orange
	{ 255,  90, 120, 255 },   // Rose
	{ 196, 120, 255, 255 },   // Violet
	{  92, 140, 255, 255 },   // Blue
	{  90, 200, 255, 255 },   // Sky
	{  70, 230, 170, 255 },   // Mint
	{ 165, 230,  95, 255 },   // Lime
	{ 232, 234, 242, 255 },   // White
	{ 176, 154, 132, 255 },   // Rock
};

static const float SPEED_STEPS[] = { 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f };
#define SPEED_STEP_COUNT ((int)(sizeof(SPEED_STEPS) / sizeof(SPEED_STEPS[0])))

static const float MIN_Y_POSITION = 0.0f;

static void FixIndex(int* value, int removed) {
	if (*value == removed) *value = -1;
	else if (*value > removed) (*value)--;
}

static Vector3 BodyVelocity(const CelestialBody* body) {
	// Position Verlet stores velocity implicitly: v = (x(t) - x(t-dt)) / dt
	return V3Scale(V3Sub(body->currentPosition, body->previousPosition), 1.0f / SIM_DT);
}

static Vector3 ClampToPlane(Vector3 p) {
	p.y = fmaxf(MIN_Y_POSITION, p.y);
	return p;
}

void EngineToast(Engine* engine, const char* fmt, ...) {
	va_list args;
	va_start(args, fmt);
	vsnprintf(engine->toast, sizeof(engine->toast), fmt, args);
	va_end(args);
	engine->toastTimer = TOAST_DURATION;
}

void EngineMarkEdited(Engine* engine) {
	engine->energyDirty = true;
}

int CreateBody(Engine* engine, float mass, float radius, Vector3 position, Color color) {
	return EngineAddBody(engine, NULL, mass, radius, position, V3(0.0f, 0.0f, 0.0f), color, false);
}

int EngineAddBody(Engine* engine, const char* name, float mass, float radius,
                  Vector3 position, Vector3 velocity, Color color, bool isStar) {
	if (engine->celestialBodyCount >= MAX_CELESTIAL_BODY_COUNT) {
		EngineToast(engine, "Body limit reached (%d)", MAX_CELESTIAL_BODY_COUNT);
		return -1;
	}

	int index = engine->celestialBodyCount++;

	CelestialBody body = {
		.mass = fmaxf(mass, MIN_BODY_MASS),
		.radius = radius,
		.currentPosition = position,
		.previousPosition = V3Sub(position, V3Scale(velocity, SIM_DT)),
		.color = color
	};
	engine->bodies[index] = body;

	BodyInfo* info = &engine->info[index];
	memset(info, 0, sizeof(*info));
	info->isStar = isStar;
	if (name && name[0]) {
		snprintf(info->name, BODY_NAME_LEN, "%s", name);
	}
	else {
		snprintf(info->name, BODY_NAME_LEN, "%s %d", isStar ? "Star" : "Body", ++engine->nameCounter);
	}

	engine->renderPos[index] = ClampToPlane(position);
	EngineMarkEdited(engine);
	return index;
}

void EngineRemoveBody(Engine* engine, int index) {
	if (index < 0 || index >= engine->celestialBodyCount) return;

	int tail = engine->celestialBodyCount - index - 1;
	if (tail > 0) {
		memmove(&engine->bodies[index], &engine->bodies[index + 1], tail * sizeof(CelestialBody));
		memmove(&engine->info[index], &engine->info[index + 1], tail * sizeof(BodyInfo));
		memmove(&engine->renderPos[index], &engine->renderPos[index + 1], tail * sizeof(Vector3));
	}
	engine->celestialBodyCount--;

	FixIndex(&engine->selected, index);
	FixIndex(&engine->hovered, index);
	FixIndex(&engine->followed, index);
	if (engine->input.mode == DRAG_MOVE) {
		FixIndex(&engine->input.bodyIndex, index);
		if (engine->input.bodyIndex < 0) engine->input.mode = DRAG_NONE;
	}

	EngineMarkEdited(engine);
}

void EngineClearBodies(Engine* engine) {
	engine->celestialBodyCount = 0;
	engine->selected = engine->hovered = engine->followed = -1;
	engine->input.mode = DRAG_NONE;
	engine->predictCount = 0;
	engine->predictLength = 0;
	EngineMarkEdited(engine);
}

void EngineMoveBody(Engine* engine, int index, Vector3 position) {
	if (index < 0 || index >= engine->celestialBodyCount) return;
	CelestialBody* body = &engine->bodies[index];

	// Shift both Verlet positions so the body keeps its velocity
	Vector3 delta = V3Sub(position, body->currentPosition);
	body->currentPosition = V3Add(body->currentPosition, delta);
	body->previousPosition = V3Add(body->previousPosition, delta);

	engine->info[index].trailCount = 0;
	engine->renderPos[index] = ClampToPlane(body->currentPosition);
	EngineMarkEdited(engine);
}

Vector3 EngineGetVelocity(const Engine* engine, int index) {
	if (index < 0 || index >= engine->celestialBodyCount) return V3(0.0f, 0.0f, 0.0f);
	return BodyVelocity(&engine->bodies[index]);
}

void EngineSetVelocity(Engine* engine, int index, Vector3 velocity) {
	if (index < 0 || index >= engine->celestialBodyCount) return;
	CelestialBody* body = &engine->bodies[index];
	body->previousPosition = V3Sub(body->currentPosition, V3Scale(velocity, SIM_DT));
	EngineMarkEdited(engine);
}

int EngineDominantBody(const Engine* engine, Vector3 position, int exclude) {
	int best = -1;
	float bestPull = 0.0f;
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		if (i == exclude) continue;
		float r = V3Distance(position, engine->bodies[i].currentPosition) + FLT_EPSILON;
		float pull = engine->bodies[i].mass / (r * r);
		if (pull > bestPull) {
			bestPull = pull;
			best = i;
		}
	}
	return best;
}

Vector3 EngineCircularVelocity(const Engine* engine, Vector3 position, int exclude, int* outDominant) {
	int dominant = EngineDominantBody(engine, position, exclude);
	if (outDominant) *outDominant = dominant;
	if (dominant < 0) return V3(0.0f, 0.0f, 0.0f);

	const CelestialBody* center = &engine->bodies[dominant];
	Vector3 offset = V3Sub(position, center->currentPosition);
	offset.y = 0.0f;
	float r = V3Length(offset);
	if (r < 1e-4f) return BodyVelocity(center);

	// Counter-clockwise (seen from above), matching the scenarios
	Vector3 tangent = V3Normalize(V3(-offset.z, 0.0f, offset.x));
	float speed = sqrtf((float)(GRAVITATIONAL_CONSTANT * center->mass / r));
	return V3Add(BodyVelocity(center), V3Scale(tangent, speed));
}

void EngineZeroMomentum(Engine* engine) {
	Vector3 momentum = V3(0.0f, 0.0f, 0.0f);
	float totalMass = 0.0f;
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		CelestialBody* body = &engine->bodies[i];
		momentum = V3Add(momentum, V3Scale(BodyVelocity(body), body->mass));
		totalMass += body->mass;
	}
	if (totalMass <= 0.0f) return;

	Vector3 vcm = V3Scale(momentum, 1.0f / totalMass);
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		engine->bodies[i].previousPosition = V3Add(engine->bodies[i].previousPosition, V3Scale(vcm, SIM_DT));
	}
	EngineMarkEdited(engine);
}


static void ResolveCollisions(Engine* engine) {
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		for (int j = i + 1; j < engine->celestialBodyCount; j++) {
			CelestialBody* a = &engine->bodies[i];
			CelestialBody* b = &engine->bodies[j];

			float d = V3Distance(a->currentPosition, b->currentPosition);
			if (d >= (a->radius + b->radius) * 0.75f) continue;

			int keep = a->mass >= b->mass ? i : j;
			int drop = keep == i ? j : i;
			CelestialBody* k = &engine->bodies[keep];
			CelestialBody* r = &engine->bodies[drop];

			float M = k->mass + r->mass;
			Vector3 position = V3Scale(V3Add(V3Scale(k->currentPosition, k->mass), V3Scale(r->currentPosition, r->mass)), 1.0f / M);
			Vector3 velocity = V3Scale(V3Add(V3Scale(BodyVelocity(k), k->mass), V3Scale(BodyVelocity(r), r->mass)), 1.0f / M);

			k->radius = cbrtf(k->radius * k->radius * k->radius + r->radius * r->radius * r->radius);
			k->mass = M;
			k->currentPosition = position;
			k->previousPosition = V3Sub(position, V3Scale(velocity, SIM_DT));
			engine->info[keep].isStar = engine->info[keep].isStar || engine->info[drop].isStar;

			EngineToast(engine, "%s absorbed %s", engine->info[keep].name, engine->info[drop].name);

			if (engine->selected == drop) engine->selected = keep;
			if (engine->followed == drop) engine->followed = keep;
			EngineRemoveBody(engine, drop);

			i = -1;   // Restart the scan, indices have shifted
			break;
		}
	}
}

void EngineStep(Engine* engine) {
	ResolveAll(engine->bodies, engine->celestialBodyCount, SIM_DT);

	if (engine->mergeOnCollision) ResolveCollisions(engine);

	engine->simTime += SIM_DT;
	engine->stepCount++;

	for (int i = 0; i < engine->celestialBodyCount; i++) {
		BodyInfo* info = &engine->info[i];
		if (++info->trailTick >= TRAIL_SAMPLE_STEPS) {
			info->trailTick = 0;
			info->trail[info->trailHead] = engine->bodies[i].currentPosition;
			info->trailHead = (info->trailHead + 1) % TRAIL_CAPACITY;
			if (info->trailCount < TRAIL_CAPACITY) info->trailCount++;
		}
	}
}

void EngineChangeSpeed(Engine* engine, int direction) {
	float current = engine->timeScale;
	float next = current;
	if (direction > 0) {
		next = SPEED_STEPS[SPEED_STEP_COUNT - 1];
		for (int i = 0; i < SPEED_STEP_COUNT; i++) {
			if (SPEED_STEPS[i] > current * 1.01f) { next = SPEED_STEPS[i]; break; }
		}
	}
	else {
		next = SPEED_STEPS[0];
		for (int i = SPEED_STEP_COUNT - 1; i >= 0; i--) {
			if (SPEED_STEPS[i] < current * 0.99f) { next = SPEED_STEPS[i]; break; }
		}
	}
	engine->timeScale = next;
	EngineToast(engine, "Time scale %.2gx", next);
}

static double ComputeEnergy(const Engine* engine) {
	// Kinetic energy uses the Verlet velocity estimate, which lives at t - dt/2,
	// so potential energy is evaluated at the matching midpoint positions.
	double kinetic = 0.0, potential = 0.0;
	Vector3 mid[MAX_CELESTIAL_BODY_COUNT];

	for (int i = 0; i < engine->celestialBodyCount; i++) {
		const CelestialBody* b = &engine->bodies[i];
		Vector3 v = BodyVelocity(b);
		kinetic += 0.5 * b->mass * V3Dot(v, v);
		mid[i] = V3Scale(V3Add(b->currentPosition, b->previousPosition), 0.5f);
	}
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		for (int j = i + 1; j < engine->celestialBodyCount; j++) {
			double r = V3Distance(mid[i], mid[j]) + FLT_EPSILON;
			potential -= GRAVITATIONAL_CONSTANT * engine->bodies[i].mass * engine->bodies[j].mass / r;
		}
	}
	return kinetic + potential;
}

// Runs a throw-away copy of the system forward with the exact same solver.
static void UpdatePredictions(Engine* engine) {
	bool ghost = engine->input.mode == DRAG_SPAWN && engine->input.dragging &&
	             engine->celestialBodyCount < MAX_CELESTIAL_BODY_COUNT;

	engine->predictHasGhost = false;
	engine->predictCount = 0;
	engine->predictLength = 0;
	if (!engine->vis.showPrediction && !ghost) return;

	static CelestialBody scratch[MAX_CELESTIAL_BODY_COUNT];
	int n = engine->celestialBodyCount;
	memcpy(scratch, engine->bodies, n * sizeof(CelestialBody));

	if (ghost) {
		Vector3 velocity = V3Scale(V3Sub(engine->input.current, engine->input.anchor), SPAWN_VELOCITY_SCALE);
		CelestialBody body = {
			.mass = fmaxf(engine->spawn.mass, MIN_BODY_MASS),
			.radius = engine->spawn.radius,
			.currentPosition = engine->input.anchor,
			.previousPosition = V3Sub(engine->input.anchor, V3Scale(velocity, SIM_DT)),
			.color = engine->spawn.color
		};
		scratch[n++] = body;
		engine->predictHasGhost = true;
	}

	int steps = engine->vis.predictionSteps;
	if (steps > PREDICT_MAX_STEPS) steps = PREDICT_MAX_STEPS;

	int length = 0;
	for (int b = 0; b < n; b++) engine->predictPaths[b * PREDICT_CAPACITY] = ClampToPlane(scratch[b].currentPosition);
	length = 1;

	for (int s = 1; s <= steps && length < PREDICT_CAPACITY; s++) {
		ResolveAll(scratch, n, SIM_DT);
		if (s % PREDICT_STRIDE == 0) {
			for (int b = 0; b < n; b++) engine->predictPaths[b * PREDICT_CAPACITY + length] = ClampToPlane(scratch[b].currentPosition);
			length++;
		}
	}

	engine->predictCount = n;
	engine->predictLength = length;
}

static void UpdateRenderPositions(Engine* engine) {
	float alpha = Clampf(engine->accumulator / SIM_DT, 0.0f, 1.0f);
	for (int i = 0; i < engine->celestialBodyCount; i++) {
		const CelestialBody* b = &engine->bodies[i];
		engine->renderPos[i] = ClampToPlane(V3Lerp(b->previousPosition, b->currentPosition, alpha));
	}
}

static void AdvanceSimulation(Engine* engine, float frameDt) {
	if (!engine->paused) {
		engine->accumulator += frameDt * engine->timeScale;
		int steps = 0;
		while (engine->accumulator >= SIM_DT && steps < MAX_STEPS_PER_FRAME) {
			EngineStep(engine);
			engine->accumulator -= SIM_DT;
			steps++;
		}
		if (steps >= MAX_STEPS_PER_FRAME) engine->accumulator = 0.0f;   // Can't keep up
	}

	while (engine->pendingSteps > 0) {
		EngineStep(engine);
		engine->pendingSteps--;
	}
}

// Lifecycle
Engine* EngineInit(const char* title, int screenWidth, int screenHeight, int targetFPS, bool fullscreen) {
	// Validate parameters
	if (screenWidth < 0 || screenHeight < 0 || targetFPS < 0) {
		fprintf(stderr, "Invalid arguments for engine initialization\n");
		return NULL;
	}

	// Initialize raylib
	SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | fullscreen ? FLAG_FULLSCREEN_MODE : FLAG_WINDOW_MINIMIZED);
	InitWindow(screenWidth, screenHeight, title);

	if (!IsWindowReady()) {
		fprintf(stderr, "Window initialization failed\n");
		return NULL;
	}

	SetWindowMinSize(640, 360);
	SetExitKey(KEY_NULL);   // Esc is used for deselecting
	SetTargetFPS(targetFPS);

	// Allocate memory
	Engine* engine = calloc(1, sizeof(Engine));
	if (!engine) {
		fprintf(stderr, "Error while initializing engine\n");
		CloseWindow();
		return NULL;
	}

	engine->bodies = calloc(MAX_CELESTIAL_BODY_COUNT, sizeof(CelestialBody));
	engine->info = calloc(MAX_CELESTIAL_BODY_COUNT, sizeof(BodyInfo));
	engine->predictPaths = calloc((size_t)MAX_CELESTIAL_BODY_COUNT * PREDICT_CAPACITY, sizeof(Vector3));
	if (!engine->bodies || !engine->info || !engine->predictPaths) {
		fprintf(stderr, "Error while initializing engine\n");
		free(engine->bodies);
		free(engine->info);
		free(engine->predictPaths);
		free(engine);
		CloseWindow();
		return NULL;
	}

	// Assign properties
	engine->title = title;
	engine->screenWidth = screenWidth;
	engine->screenHeight = screenHeight;
	engine->targetFPS = targetFPS;

	engine->timeScale = 1.0f;
	engine->selected = engine->hovered = engine->followed = -1;
	engine->scenarioSeed = 1337;

	engine->vis = (VisualSettings){
		.showGrid = true,
		.showTrails = true,
		.showPrediction = false,
		.showGlow = true,
		.showStarfield = true,
		.showLabels = true,
		.showVelocity = false,
		.autoRotate = false,
		.gridExtent = 48.0f,
		.gridCells = 96,
		.warpScale = 1.7f,
		.gridPalette = GRID_PALETTE_CLASSIC,
		.trailLength = 450,
		.predictionSteps = 1200
	};

	engine->spawn = (SpawnSettings){
		.mass = 0.3f,
		.radius = 0.4f,
		.color = BODY_PALETTE[5],
		.isStar = false,
		.randomColor = true
	};

	engine->hud = (HudState){
		.showUI = true,
		.showHelp = false,
		.secSimulation = true,
		.secScenarios = true,
		.secSpawn = false,
		.secVisuals = false,
		.secGrid = false
	};

	CameraControllerInit(&engine->orbit);
	CameraControllerApply(engine);

	engine->renderer = RendererCreate();
	UiInit();

	return engine;
}

void EngineRender(Engine* engine) {
	RenderWorld(engine, engine->renderer);
	RenderOverlay(engine, engine->renderer);
}

void EngineUpdate(Engine* engine) {
	LoadScenario(engine, engine->scenario);

	while (!WindowShouldClose()) {
		float frameDt = fminf(GetFrameTime(), 0.1f);
		engine->screenWidth = GetScreenWidth();
		engine->screenHeight = GetScreenHeight();

		InteractionShortcuts(engine);
		AdvanceSimulation(engine, frameDt);

		engine->energyNow = ComputeEnergy(engine);
		if (engine->energyDirty) {
			engine->energyBaseline = engine->energyNow;
			engine->energyDirty = false;
		}

		UpdateRenderPositions(engine);
		CameraControllerUpdate(engine, frameDt, UiWantsMouse());
		UpdatePredictions(engine);

		if (engine->toastTimer > 0.0f) engine->toastTimer -= frameDt;
		if (engine->hud.hiddenHintTimer > 0.0f) engine->hud.hiddenHintTimer -= frameDt;

		BeginDrawing();
		ClearBackground((Color){ 4, 5, 10, 255 });

		EngineRender(engine);
		HudDraw(engine);
		InteractionUpdate(engine, UiWantsMouse());

		EndDrawing();
	}
}

void EngineDestroy(Engine* engine) {
	if (!engine) return;
	UiShutdown();
	RendererDestroy(engine->renderer);
	free(engine->bodies);
	free(engine->info);
	free(engine->predictPaths);
	free(engine);
	CloseWindow();
}