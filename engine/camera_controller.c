#include "camera_controller.h"
#include "scenarios.h"
#include "vmath.h"
#include <math.h>

#define MIN_DISTANCE   2.5f
#define MAX_DISTANCE   320.0f
#define MIN_PITCH     -1.2f
#define MAX_PITCH      1.55f

void CameraControllerInit(OrbitCamera* orbit) {
	orbit->target = orbit->targetGoal = V3(0.0f, 0.0f, 0.0f);
	orbit->yaw = 0.0f;
	orbit->pitch = 0.46f;
	orbit->distance = orbit->distanceGoal = 30.0f;
	orbit->rotating = orbit->panning = false;
}

void CameraControllerReset(Engine* engine) {
	engine->followed = -1;
	engine->orbit.targetGoal = V3(0.0f, 0.0f, 0.0f);
	engine->orbit.distanceGoal = ScenarioCameraDistance(engine->scenario);
	engine->orbit.yaw = 0.0f;
	engine->orbit.pitch = 0.46f;
}

void CameraControllerApply(Engine* engine) {
	OrbitCamera* o = &engine->orbit;
	Vector3 offset = V3(cosf(o->pitch) * sinf(o->yaw), sinf(o->pitch), cosf(o->pitch) * cosf(o->yaw));

	engine->camera.position = V3Add(o->target, V3Scale(offset, o->distance));
	engine->camera.target = o->target;
	engine->camera.up = V3(0.0f, 1.0f, 0.0f);
	engine->camera.fovy = 55.0f;
	engine->camera.projection = CAMERA_PERSPECTIVE;
}

static void Pan(Engine* engine, Vector3 delta) {
	engine->followed = -1;
	engine->orbit.target = V3Add(engine->orbit.target, delta);
	engine->orbit.targetGoal = V3Add(engine->orbit.targetGoal, delta);
}

void CameraControllerUpdate(Engine* engine, float dt, bool uiWantsMouse) {
	OrbitCamera* o = &engine->orbit;
	Vector2 md = GetMouseDelta();
	bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);

	Vector3 right = V3(cosf(o->yaw), 0.0f, -sinf(o->yaw));
	Vector3 forward = V3(-sinf(o->yaw), 0.0f, -cosf(o->yaw));

	// Mouse start drags only when the pointer isn't over the interface
	if (!uiWantsMouse) {
		if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
			if (shift) o->panning = true;
			else o->rotating = true;
		}
		if (IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) o->panning = true;

		float wheel = GetMouseWheelMove();
		if (wheel != 0.0f) {
			o->distanceGoal = Clampf(o->distanceGoal * powf(0.87f, wheel), MIN_DISTANCE, MAX_DISTANCE);
		}
	}

	if (o->rotating) {
		if (!IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) o->rotating = false;
		else {
			o->yaw -= md.x * 0.0055f;
			o->pitch = Clampf(o->pitch + md.y * 0.0055f, MIN_PITCH, MAX_PITCH);
		}
	}

	if (o->panning) {
		if (!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) && !IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) o->panning = false;
		else if (md.x != 0.0f || md.y != 0.0f) {
			float s = o->distance * 0.0011f;
			Pan(engine, V3Add(V3Scale(right, -md.x * s), V3Scale(forward, md.y * s)));
		}
	}

	// WASD to pan, Q/E to rotate
	Vector3 move = V3(0.0f, 0.0f, 0.0f);
	if (IsKeyDown(KEY_W)) move = V3Add(move, forward);
	if (IsKeyDown(KEY_S)) move = V3Sub(move, forward);
	if (IsKeyDown(KEY_D)) move = V3Add(move, right);
	if (IsKeyDown(KEY_A)) move = V3Sub(move, right);
	if (V3Length(move) > 0.0f) Pan(engine, V3Scale(V3Normalize(move), o->distance * 0.9f * dt));
	if (IsKeyDown(KEY_Q)) o->yaw += 1.4f * dt;
	if (IsKeyDown(KEY_E)) o->yaw -= 1.4f * dt;

	if (engine->vis.autoRotate && !o->rotating) o->yaw += 0.07f * dt;

	// Follow the selected body
	if (engine->followed >= 0 && engine->followed < engine->celestialBodyCount) {
		o->targetGoal = engine->renderPos[engine->followed];
	}
	else {
		engine->followed = -1;
	}

	// Smooth towards goals
	float k = 1.0f - expf(-dt * 9.0f);
	o->target = V3Lerp(o->target, o->targetGoal, k);
	o->distance = Lerpf(o->distance, o->distanceGoal, k);

	CameraControllerApply(engine);
}

