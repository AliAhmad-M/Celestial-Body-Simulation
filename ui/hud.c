#include "hud.h"
#include "ui.h"
#include "../engine/vmath.h"
#include "../engine/scenarios.h"
#include "../engine/camera_controller.h"
#include <stdio.h>
#include <math.h>

static const float MARGIN = 8.0f;
static const float LEFT_W = 288.0f;
static const float RIGHT_W = 272.0f;
static const float BAR_H = 26.0f;

static float PanelMaxHeight(Engine* e) {
	return (float)e->screenHeight - BAR_H - MARGIN * 2.0f;
}

static void DrawSimTab(Engine* e) {
	UiSliderFloat("Time scale", &e->timeScale, 0.1f, 16.0f, "%.2fx", true);
	UiToggle("Merge on collision", &e->mergeOnCollision);
	UiSeparator();

	UiLabel("Scenario", UI_FONT_HEADER, uiTheme.textDim);
	for (int i = 0; i < SCENARIO_COUNT; i++) {
		char key[8];
		snprintf(key, sizeof(key), "");
		if (UiSelectable(ScenarioName(i), key, uiTheme.textDim, e->scenario == i)) {
			LoadScenario(e, i);
		}
	}
	UiLabelWrapped(ScenarioDescription(e->scenario), UI_FONT_SMALL, uiTheme.textDim);

	UiRow(2);
	if (UiButton("Zero drift")) {
		EngineZeroMomentum(e);
		EngineToast(e, "Net momentum zeroed");
	}
	if (UiButtonEx("Clear all", UI_BUTTON_DANGER)) {
		EngineClearBodies(e);
		EngineToast(e, "Cleared all bodies");
	}
}

static void DrawSpawnTab(Engine* e) {
	UiLabelWrapped("Left-drag empty space to launch a body. Hold Shift to auto-orbit.", UI_FONT_SMALL, uiTheme.textDim);
	UiSliderFloat("Mass##spawn", &e->spawn.mass, 0.02f, 50.0f, "%.2f", true);
	UiSliderFloat("Radius##spawn", &e->spawn.radius, 0.1f, 3.0f, "%.2f", false);
	UiToggle("Star (emissive)##spawn", &e->spawn.isStar);
	UiToggle("Random color##spawn", &e->spawn.randomColor);
	if (!e->spawn.randomColor) {
		UiColorSwatches("spawnColor", &e->spawn.color, BODY_PALETTE, BODY_PALETTE_COUNT);
	}
}

static void DrawViewTab(Engine* e) {
	UiToggle("Orbit trails", &e->vis.showTrails);
	if (e->vis.showTrails) {
		UiSliderInt("Trail length", &e->vis.trailLength, 50, TRAIL_CAPACITY);
	}
	UiToggle("Orbit prediction", &e->vis.showPrediction);
	if (e->vis.showPrediction) {
		UiSliderInt("Predict steps", &e->vis.predictionSteps, 200, PREDICT_MAX_STEPS);
	}
	UiToggle("Glow", &e->vis.showGlow);
	UiToggle("Starfield", &e->vis.showStarfield);
	UiToggle("Body labels", &e->vis.showLabels);
	UiToggle("Velocity vectors", &e->vis.showVelocity);
	UiToggle("Auto-orbit camera", &e->vis.autoRotate);

	UiSeparator();
	UiToggle("Spacetime grid", &e->vis.showGrid);
	if (e->vis.showGrid) {
		static const char* PALETTES[GRID_PALETTE_COUNT] = { "Classic", "Neon", "Ember", "Mono" };
		UiSegmented("gridPalette", PALETTES, GRID_PALETTE_COUNT, &e->vis.gridPalette);
		UiSliderFloat("Warp depth", &e->vis.warpScale, 0.0f, 4.0f, "%.2f", false);
		UiSliderFloat("Grid extent", &e->vis.gridExtent, 24.0f, 120.0f, "%.0f", false);
		UiSliderInt("Grid cells", &e->vis.gridCells, 32, 144);
	}
}

static void DrawLeftPanel(Engine* e) {
	static int tab = 0;
	static const char* TABS[] = { "Sim", "Spawn", "View" };

	UiPanelBegin("controls", MARGIN, MARGIN, LEFT_W, PanelMaxHeight(e));

	UiRow(5);
	if (UiIconButton("##play", e->paused ? UI_ICON_PLAY : UI_ICON_PAUSE, !e->paused,
		e->paused ? "Resume (Space)" : "Pause (Space)")) {
		e->paused = !e->paused;
	}
	if (UiIconButton("##step", UI_ICON_STEP, false, "Step forward (.)")) {
		e->paused = true;
		e->pendingSteps++;
	}
	if (UiIconButton("##slower", UI_ICON_MINUS, false, "Slower ([)")) {
		EngineChangeSpeed(e, -1);
	}
	if (UiIconButton("##faster", UI_ICON_PLUS, false, "Faster (])")) {
		EngineChangeSpeed(e, +1);
	}
	if (UiIconButton("##reset", UI_ICON_RESET, false, "Reset scenario (R)")) {
		LoadScenario(e, e->scenario);
	}

	UiSegmented("tabs", TABS, 3, &tab);
	UiSeparator();

	if (tab == 0) DrawSimTab(e);
	else if (tab == 1) DrawSpawnTab(e);
	else DrawViewTab(e);

	UiSeparator();
	UiRow(2);
	if (UiButton("Reset camera")) {
		CameraControllerReset(e);
	}
	if (UiButton("Shortcuts (?)")) {
		e->hud.showHelp = true;
	}

	UiPanelEnd();
}

static void DrawSelected(Engine* e) {
	int idx = e->selected;
	CelestialBody* body = &e->bodies[idx];
	BodyInfo* info = &e->info[idx];

	UiTitleBlock(info->name, info->isStar ? "Emissive star" : "Celestial body", uiTheme.text);

	char buf[64];
	snprintf(buf, sizeof(buf), "%.2f u/s", V3Length(EngineGetVelocity(e, idx)));
	UiKeyValue("Speed", buf, uiTheme.text);
	snprintf(buf, sizeof(buf), "(%.1f, %.1f)", body->currentPosition.x, body->currentPosition.z);
	UiKeyValue("Position", buf, uiTheme.text);

	int dom = EngineDominantBody(e, body->currentPosition, idx);
	if (dom >= 0) {
		float dist = V3Distance(body->currentPosition, e->bodies[dom].currentPosition);
		snprintf(buf, sizeof(buf), "%.2f (%s)", dist, e->info[dom].name);
		UiKeyValue("Orbit dist", buf, uiTheme.text);
	}

	if (UiSliderFloat("Mass##sel", &body->mass, MIN_BODY_MASS, 100.0f, "%.2f", true)) {
		EngineMarkEdited(e);
	}
	UiSliderFloat("Radius##sel", &body->radius, 0.08f, 4.0f, "%.2f", false);
	UiToggle("Star (emissive)##sel", &info->isStar);
	UiColorSwatches("selColor", &body->color, BODY_PALETTE, BODY_PALETTE_COUNT);

	UiRow(2);
	if (UiButton("Circularize")) {
		int center = -1;
		Vector3 v = EngineCircularVelocity(e, body->currentPosition, idx, &center);
		if (center >= 0) {
			EngineSetVelocity(e, idx, v);
			EngineToast(e, "%s circularized around %s", info->name, e->info[center].name);
		}
	}
	if (UiButton("Halt")) {
		EngineSetVelocity(e, idx, V3(0, 0, 0));
		EngineToast(e, "%s halted", info->name);
	}

	UiRow(2);
	bool following = (e->followed == idx);
	if (UiButtonEx(following ? "Unfollow" : "Follow (F)", following ? UI_BUTTON_ACCENT : UI_BUTTON_NORMAL)) {
		e->followed = following ? -1 : idx;
	}
	if (UiButton("Focus")) {
		e->orbit.targetGoal = e->renderPos[idx];
	}

	UiRow(2);
	if (UiButton("Deselect")) {
		e->selected = -1;
	}
	if (UiButtonEx("Delete (Del)", UI_BUTTON_DANGER)) {
		char name[BODY_NAME_LEN];
		snprintf(name, sizeof(name), "%s", info->name);
		EngineRemoveBody(e, idx);
		EngineToast(e, "Removed %s", name);
	}
	UiSeparator();
}

// Show properties of the selected body
static void DrawRightPanel(Engine* e) {
	if (e->celestialBodyCount <= 0) return;

	if (e->selected >= 0 && e->selected < e->celestialBodyCount) {
		float x = (float)e->screenWidth - RIGHT_W - MARGIN;
		UiPanelBegin("bodies", x, MARGIN, RIGHT_W, PanelMaxHeight(e));
		DrawSelected(e);
		UiPanelEnd();
	}
}

static void DrawStatusBar(Engine* e) {
	float y = (float)e->screenHeight - BAR_H;
	DrawRectangle(0, (int)y, e->screenWidth, (int)BAR_H, uiTheme.panel);
	DrawRectangle(0, (int)y, e->screenWidth, 1, uiTheme.panelBorder);

	char drift[24] = "--";
	if (e->celestialBodyCount >= 2 && fabs(e->energyBaseline) > 1e-6) {
		double pct = (e->energyNow - e->energyBaseline) / fabs(e->energyBaseline) * 100.0;
		// Monochrome warning: "!" marks drift of 2% or more
		snprintf(drift, sizeof(drift), "%+.3f%%%s", pct, fabs(pct) >= 2.0 ? " !" : "");
	}

	char status[192];
	snprintf(status, sizeof(status), "%s | %s | t %.1f s | %.2fx | bodies %d/%d | dE %s | %d fps",
		e->paused ? "PAUSED" : "RUNNING", ScenarioName(e->scenario), e->simTime, e->timeScale,
		e->celestialBodyCount, MAX_CELESTIAL_BODY_COUNT, drift, GetFPS());

	float ty = y + (BAR_H - UiFontSize(UI_FONT_SMALL)) * 0.5f;
	UiText(UI_FONT_SMALL, status, MARGIN, ty, uiTheme.text);

	const char* hint = "H hide UI   ? help";
	float hx = (float)e->screenWidth - UiTextWidth(UI_FONT_SMALL, hint) - MARGIN;
	if (hx > UiTextWidth(UI_FONT_SMALL, status) + MARGIN * 4.0f) {
		UiText(UI_FONT_SMALL, hint, hx, ty, uiTheme.textDim);
	}
}

static void DrawMessage(Engine* e, const char* text, float y, float alpha) {
	float w = UiTextWidth(UI_FONT_BODY, text) + 24.0f;
	Rectangle box = { (e->screenWidth - w) * 0.5f, y, w, 28.0f };
	UiRoundRect(box, 0, WithAlpha(uiTheme.panel, alpha));
	UiRoundRectLines(box, 0, 1.0f, WithAlpha(uiTheme.panelBorder, alpha));
	UiText(UI_FONT_BODY, text, box.x + 12.0f, box.y + 7.0f, WithAlpha(uiTheme.text, alpha));
}

static void DrawHelpModal(Engine* e) {
	if (!e->hud.showHelp) return;

	DrawRectangle(0, 0, e->screenWidth, e->screenHeight, (Color) { 0, 0, 0, 190 });

	float w = 500.0f;
	float h = 468.0f;
	float x = (e->screenWidth - w) * 0.5f;
	float y = (e->screenHeight - h) * 0.5f;

	Rectangle modalRect = { x, y, w, h };
	if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(GetMousePosition(), modalRect)) {
		e->hud.showHelp = false;
		return;
	}

	UiPanelBegin("helpModal", x, y, w, h);
	UiTitleBlock("Controls and shortcuts", "N-body gravity simulation", uiTheme.text);
	UiSeparator();

	UiLabel("Mouse", UI_FONT_HEADER, uiTheme.textDim);
	UiKeyValue("Left click body", "Select / inspect", uiTheme.text);
	UiKeyValue("Left drag body", "Reposition body", uiTheme.text);
	UiKeyValue("Left drag space", "Launch new body", uiTheme.text);
	UiKeyValue("Shift+Left click space", "Spawn in circular orbit", uiTheme.text);
	UiKeyValue("Right drag", "Orbit camera", uiTheme.text);
	UiKeyValue("Middle / Shift+Right drag", "Pan camera", uiTheme.text);
	UiKeyValue("Scroll wheel", "Zoom", uiTheme.text);

	UiSpacing(4.0f);
	UiLabel("Keyboard", UI_FONT_HEADER, uiTheme.textDim);
	char range[16];
	snprintf(range, sizeof(range), "1 .. %d", (int)SCENARIO_COUNT);
	UiKeyValue("Space / .", "Pause / single step", uiTheme.text);
	UiKeyValue("[ / ]", "Time scale down / up", uiTheme.text);
	UiKeyValue(range, "Switch scenario", uiTheme.text);
	UiKeyValue("R / C", "Reset scenario / camera", uiTheme.text);
	UiKeyValue("F / Del / Esc", "Follow / delete / deselect", uiTheme.text);
	UiKeyValue("G / T / P / V", "Grid / trails / predict / vel", uiTheme.text);
	UiKeyValue("H / F11", "UI / fullscreen", uiTheme.text);

	UiSpacing(6.0f);
	if (UiButton("Close")) {
		e->hud.showHelp = false;
	}
	UiPanelEnd();

	UiSetModal(true);
}

void HudDraw(Engine* e) {
	UiBeginFrame();
	UiSetBlocked(e->input.mode != DRAG_NONE || e->orbit.rotating || e->orbit.panning);

	if (e->hud.showUI) {
		// Panels stay visible but inert behind the help modal
		if (e->hud.showHelp) UiSetModal(true);
		DrawLeftPanel(e);
		DrawRightPanel(e);
		if (e->hud.showHelp) UiSetModal(false);
		DrawStatusBar(e);
	}
	else if (e->hud.hiddenHintTimer > 0.0f) {
		DrawMessage(e, "UI hidden. Press H to show", e->screenHeight - 44.0f,
			Clampf(e->hud.hiddenHintTimer / 0.8f, 0.0f, 1.0f));
	}

	if (e->toastTimer > 0.0f && e->toast[0]) {
		DrawMessage(e, e->toast, MARGIN, Clampf(e->toastTimer / 0.5f, 0.0f, 1.0f));
	}
	DrawHelpModal(e);

	UiEndFrame();
}