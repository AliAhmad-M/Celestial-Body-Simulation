#include "scenarios.h"
#include "vmath.h"
#include <math.h>

typedef struct {
	const char* name;
	const char* description;
	float cameraDistance;
} ScenarioDef;

static const ScenarioDef SCENARIOS[SCENARIO_COUNT] = {
	{ "Sun & Earth",   "One planet on a near-circular orbit around a heavy star.", 30.0f },
	{ "Binary Stars",  "Two equal stars locked in orbit, with a circumbinary planet.", 46.0f },
	{ "Three Body",  "The stable three-body choreography found by Chenciner & Montgomery (2000).", 24.0f },
	{ "Empty Space",   "A blank canvas. Drag on the grid to launch bodies.", 36.0f },
};

const char* ScenarioName(int id) {
	return (id >= 0 && id < SCENARIO_COUNT) ? SCENARIOS[id].name : "?";
}

const char* ScenarioDescription(int id) {
	return (id >= 0 && id < SCENARIO_COUNT) ? SCENARIOS[id].description : "";
}

float ScenarioCameraDistance(int id) {
	return (id >= 0 && id < SCENARIO_COUNT) ? SCENARIOS[id].cameraDistance : 36.0f;
}

// Small deterministic RNG so randomized scenarios are reproducible per seed
static unsigned int rngState;
static float RandomFloat(float lo, float hi) {
	rngState = rngState * 1664525u + 1013904223u;
	return lo + (hi - lo) * ((rngState >> 8) / 16777216.0f);
}

// Adds a body on a circular orbit around `center`
static int AddOrbiter(Engine* e, const char* name, float mass, float radius, Color color,
                      int center, float distance, float angle) {
	const CelestialBody* c = &e->bodies[center];
	Vector3 offset = V3(cosf(angle) * distance, 0.0f, sinf(angle) * distance);
	Vector3 position = V3Add(c->currentPosition, offset);
	Vector3 tangent = V3Normalize(V3(-offset.z, 0.0f, offset.x));
	float speed = sqrtf((float)(GRAVITATIONAL_CONSTANT * c->mass / distance));
	Vector3 velocity = V3Add(EngineGetVelocity(e, center), V3Scale(tangent, speed));
	return EngineAddBody(e, name, mass, radius, position, velocity, color, false);
}

static void BuildSunEarth(Engine* e) {
	EngineAddBody(e, "Sun", 20.0f, 2.0f, V3(0, 0, 0), V3(0, 0, 0), YELLOW, true);
	EngineAddBody(e, "Earth", 0.35f, 0.5f, V3(8.0f, 0, 0), V3(0, 0, 0.025f / SIM_DT), SKYBLUE, false);
}

static void BuildBinary(Engine* e) {
	// Equal masses m at separation d orbit their barycenter with v = sqrt(G m / 2d)
	const float m = 10.0f, d = 6.0f;
	float v = sqrtf((float)(GRAVITATIONAL_CONSTANT * m / (2.0f * d)));
	EngineAddBody(e, "Alpha", m, 1.1f, V3(-d * 0.5f, 0, 0), V3(0, 0, -v), (Color){ 255, 168, 80, 255 }, true);
	EngineAddBody(e, "Beta", m, 1.1f, V3(d * 0.5f, 0, 0), V3(0, 0, v), (Color){ 140, 184, 255, 255 }, true);

	float r = 17.0f;
	float vp = sqrtf((float)(GRAVITATIONAL_CONSTANT * 2.0f * m / r));
	EngineAddBody(e, "Tatooine", 0.2f, 0.4f, V3(0, 0, r), V3(-vp, 0, 0), (Color){ 214, 180, 120, 255 }, false);
}

static void BuildFigureEight(Engine* e) {
	// Canonical G = m = 1 initial conditions, scaled by length L and mass M.
	// Velocities scale with sqrt(G M / L); with L = M = 5 they stay unchanged.
	const float L = 5.0f, M = 5.0f;
	const float vs = sqrtf((float)(GRAVITATIONAL_CONSTANT * M / L));
	const float px = 0.97000436f, pz = -0.24308753f;
	const float vx = -0.93240737f, vz = -0.86473146f;

	EngineAddBody(e, "Red", M, 0.45f, V3(px * L, 0, pz * L), V3(-vx * 0.5f * vs, 0, -vz * 0.5f * vs), (Color){ 255, 96, 96, 255 }, true);
	EngineAddBody(e, "Green", M, 0.45f, V3(-px * L, 0, -pz * L), V3(-vx * 0.5f * vs, 0, -vz * 0.5f * vs), (Color){ 96, 240, 160, 255 }, true);
	EngineAddBody(e, "Blue", M, 0.45f, V3(0, 0, 0), V3(vx * vs, 0, vz * vs), (Color){ 110, 156, 255, 255 }, true);
}

static void BuildDisk(Engine* e) {
	rngState = e->scenarioSeed;
	int star = EngineAddBody(e, "Proto", 25.0f, 1.7f, V3(0, 0, 0), V3(0, 0, 0), (Color){ 255, 214, 120, 255 }, true);

	for (int i = 0; i < 26; i++) {
		float r = RandomFloat(5.0f, 22.0f);
		float angle = RandomFloat(0.0f, 2.0f * PI);
		float mass = 0.02f * powf(20.0f, RandomFloat(0.0f, 1.0f));      // 0.02 .. 0.4, log-uniform
		float radius = 0.12f + 0.3f * cbrtf(mass / 0.4f);
		Color color = BODY_PALETTE[(int)RandomFloat(0.0f, (float)BODY_PALETTE_COUNT - 0.01f)];
		int idx = AddOrbiter(e, NULL, mass, radius, color, star, r, angle);
		if (idx >= 0) {
			Vector3 v = EngineGetVelocity(e, idx);
			EngineSetVelocity(e, idx, V3Scale(v, RandomFloat(0.96f, 1.04f)));
		}
	}
}

static void BuildFlyby(Engine* e) {
	int sun = EngineAddBody(e, "Sol", 20.0f, 1.5f, V3(0, 0, 0), V3(0, 0, 0), (Color){ 255, 200, 90, 255 }, true);
	AddOrbiter(e, "Inner", 0.2f, 0.3f, (Color){ 236, 140, 96, 255 }, sun, 5.0f, 0.0f);
	AddOrbiter(e, "Terra", 0.35f, 0.38f, (Color){ 80, 170, 255, 255 }, sun, 8.0f, 2.1f);
	AddOrbiter(e, "Outer", 0.3f, 0.36f, (Color){ 120, 230, 190, 255 }, sun, 12.0f, 4.2f);
	EngineAddBody(e, "Rogue", 12.0f, 1.1f, V3(-42.0f, 0, 9.0f), V3(2.0f, 0, 0), (Color){ 255, 90, 110, 255 }, true);
}

void LoadScenario(Engine* e, int id) {
	if (id < 0 || id >= SCENARIO_COUNT) return;

	EngineClearBodies(e);
	e->scenario = id;
	e->simTime = 0.0;
	e->stepCount = 0;
	e->accumulator = 0.0f;
	e->pendingSteps = 0;
	e->nameCounter = 0;

	switch (id) {
	case SCENARIO_SUN_EARTH:     BuildSunEarth(e); break;
	case SCENARIO_BINARY:        BuildBinary(e); break;
	case SCENARIO_FIGURE_EIGHT:  BuildFigureEight(e); break;
	default: break;
	}

	// Cancel any net drift so the system stays centered on screen
	EngineZeroMomentum(e);

	e->orbit.targetGoal = V3(0, 0, 0);
	e->orbit.distanceGoal = SCENARIOS[id].cameraDistance;
	EngineToast(e, "%s", SCENARIOS[id].name);
}

