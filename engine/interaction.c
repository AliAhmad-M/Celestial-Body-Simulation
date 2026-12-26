#include "interaction.h"
#include "vmath.h"
#include "scenarios.h"
#include "camera_controller.h"
#include <stdio.h>
#include <math.h>

#define DRAG_THRESHOLD_PX 6.0f

// Intersects a screen ray with the horizontal plane y = planeY
static bool RayPlaneY(Ray ray, float planeY, Vector3* out) {
	if (fabsf(ray.direction.y) < 1e-4f) return false;
	float t = (planeY - ray.position.y) / ray.direction.y;
	if (t < 0.0f || t > 1000.0f) return false;
	*out = V3Add(ray.position, V3Scale(ray.direction, t));
	return true;
}

static int PickBody(const Engine* e, Vector2 mouse) {
	Ray ray = GetScreenToWorldRay(mouse, e->camera);
	int best = -1;
	float bestDist = 1e30f;

	for (int i = 0; i < e->celestialBodyCount; i++) {
		Vector3 center = e->renderPos[i];
		float radius = fmaxf(e->bodies[i].radius * 1.35f, V3Distance(e->camera.position, center) * 0.022f);
		RayCollision hit = GetRayCollisionSphere(ray, center, radius);
		if (hit.hit && hit.distance < bestDist) {
			bestDist = hit.distance;
			best = i;
		}
	}
	return best;
}

static Color NextSpawnColor(Engine* e) {
	if (!e->spawn.randomColor) return e->spawn.color;
	static int idx = 0;
	idx = (idx + 1) % BODY_PALETTE_COUNT;
	return BODY_PALETTE[idx];
}

void InteractionShortcuts(Engine* e) {
	if (IsKeyPressed(KEY_ESCAPE)) {
		if (e->hud.showHelp) {
			e->hud.showHelp = false;
			return;
		}
		if (e->input.mode != DRAG_NONE) {
			e->input.mode = DRAG_NONE;
			return;
		}
		e->selected = -1;
		e->followed = -1;
		return;
	}

	if (IsKeyPressed(KEY_SLASH) || IsKeyPressed(KEY_F1)) {
		e->hud.showHelp = !e->hud.showHelp;
		return;
	}

	if (e->hud.showHelp) return;

	if (IsKeyPressed(KEY_SPACE)) {
		e->paused = !e->paused;
		EngineToast(e, e->paused ? "Paused" : "Resumed");
	}
	if (IsKeyPressed(KEY_PERIOD)) {
		e->paused = true;
		e->pendingSteps++;
	}
	if (IsKeyPressed(KEY_LEFT_BRACKET)) EngineChangeSpeed(e, -1);
	if (IsKeyPressed(KEY_RIGHT_BRACKET)) EngineChangeSpeed(e, +1);

	if (IsKeyPressed(KEY_R)) LoadScenario(e, e->scenario);
	if (IsKeyPressed(KEY_C)) {
		CameraControllerReset(e);
		EngineToast(e, "Camera reset");
	}

	if (IsKeyPressed(KEY_F) && e->selected >= 0) {
		e->followed = (e->followed == e->selected) ? -1 : e->selected;
		EngineToast(e, e->followed >= 0 ? "Following %s" : "Unfollowed", e->info[e->selected].name);
	}

	if ((IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) && e->selected >= 0) {
		char name[BODY_NAME_LEN];
		snprintf(name, sizeof(name), "%s", e->info[e->selected].name);
		EngineRemoveBody(e, e->selected);
		EngineToast(e, "Removed %s", name);
	}

	if (IsKeyPressed(KEY_H) || IsKeyPressed(KEY_TAB)) {
		e->hud.showUI = !e->hud.showUI;
		if (!e->hud.showUI) e->hud.hiddenHintTimer = 3.0f;
	}

	if (IsKeyPressed(KEY_G)) e->vis.showGrid = !e->vis.showGrid;
	if (IsKeyPressed(KEY_T)) e->vis.showTrails = !e->vis.showTrails;
	if (IsKeyPressed(KEY_P)) e->vis.showPrediction = !e->vis.showPrediction;
	if (IsKeyPressed(KEY_V)) e->vis.showVelocity = !e->vis.showVelocity;
	if (IsKeyPressed(KEY_L)) e->vis.showLabels = !e->vis.showLabels;
	if (IsKeyPressed(KEY_M)) {
		e->mergeOnCollision = !e->mergeOnCollision;
		EngineToast(e, e->mergeOnCollision ? "Collision merging ON" : "Collision merging OFF");
	}

	if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();

	// Number keys switch scenarios
	for (int i = 0; i < SCENARIO_COUNT && i < 9; i++) {
		if (IsKeyPressed(KEY_ONE + i)) {
			LoadScenario(e, i);
			break;
		}
	}
}

void InteractionUpdate(Engine* e, bool uiWantsMouse) {
	Interaction* in = &e->input;
	Vector2 mouse = GetMousePosition();
	bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);

	// Hover detection when idle
	if (in->mode == DRAG_NONE && !uiWantsMouse && !e->orbit.rotating && !e->orbit.panning) {
		e->hovered = PickBody(e, mouse);
	}
	else if (in->mode == DRAG_NONE) {
		e->hovered = -1;
	}

	// Start a left-mouse interaction
	if (in->mode == DRAG_NONE && !uiWantsMouse && !e->orbit.rotating && !e->orbit.panning &&
	    IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
		int hit = PickBody(e, mouse);
		if (hit >= 0) {
			e->selected = hit;
			in->mode = DRAG_MOVE;
			in->bodyIndex = hit;
			in->dragging = false;
			in->pressMouse = mouse;
			in->planeY = e->bodies[hit].currentPosition.y;

			Vector3 planePt;
			if (RayPlaneY(GetScreenToWorldRay(mouse, e->camera), in->planeY, &planePt)) {
				in->moveOffset = V3Sub(e->bodies[hit].currentPosition, planePt);
			}
			else {
				in->moveOffset = V3(0, 0, 0);
			}
		}
		else {
			Vector3 pt;
			if (RayPlaneY(GetScreenToWorldRay(mouse, e->camera), 0.0f, &pt)) {
				if (e->spawn.randomColor) e->spawn.color = NextSpawnColor(e);
				in->mode = DRAG_SPAWN;
				in->dragging = false;
				in->pressMouse = mouse;
				in->anchor = pt;
				in->current = pt;
				in->planeY = 0.0f;
			}
		}
	}

	// Active move drag
	if (in->mode == DRAG_MOVE) {
		if (!in->dragging && V2Distance(mouse, in->pressMouse) > DRAG_THRESHOLD_PX) {
			in->dragging = true;
		}
		if (in->dragging) {
			Vector3 pt;
			if (RayPlaneY(GetScreenToWorldRay(mouse, e->camera), in->planeY, &pt)) {
				EngineMoveBody(e, in->bodyIndex, V3Add(pt, in->moveOffset));
			}
		}
		if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
			in->mode = DRAG_NONE;
			in->dragging = false;
		}
	}

	// Active spawn drag
	if (in->mode == DRAG_SPAWN) {
		if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
			in->mode = DRAG_NONE;
			in->dragging = false;
			return;
		}
		if (!in->dragging && V2Distance(mouse, in->pressMouse) > DRAG_THRESHOLD_PX) {
			in->dragging = true;
		}
		Vector3 pt;
		if (RayPlaneY(GetScreenToWorldRay(mouse, e->camera), in->planeY, &pt)) {
			in->current = pt;
		}

		if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
			if (in->dragging || shift) {
				Vector3 velocity;
				if (shift && !in->dragging) {
					velocity = EngineCircularVelocity(e, in->anchor, -1, NULL);
				}
				else {
					velocity = V3Scale(V3Sub(in->current, in->anchor), SPAWN_VELOCITY_SCALE);
				}
				int created = EngineAddBody(e, NULL, e->spawn.mass, e->spawn.radius,
				                            in->anchor, velocity, e->spawn.color, e->spawn.isStar);
				if (created >= 0) {
					e->selected = created;
					EngineToast(e, "Spawned %s", e->info[created].name);
				}
			}
			else {
				// Simple click on empty space deselects
				e->selected = -1;
			}
			in->mode = DRAG_NONE;
			in->dragging = false;
		}
	}
}

