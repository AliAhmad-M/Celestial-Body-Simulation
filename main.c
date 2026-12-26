#include "engine/engine.h"
#include "engine/scenarios.h"
#include <stdlib.h>
#include <string.h>

#define TITLE       "Gravity Simulation"
#define SCREEN_W    1920
#define SCREEN_H    1080
#define TARGET_FPS  60

int main(int argc, char** argv) {
	Engine* engine = EngineInit(TITLE, SCREEN_W, SCREEN_H, TARGET_FPS, false);
	if (!engine) return 1;

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--scenario") == 0 && i + 1 < argc) {
			int id = atoi(argv[++i]);
			if (id >= 0 && id < SCENARIO_COUNT) engine->scenario = id;
		}
		else if (strcmp(argv[i], "--predict") == 0) {
			engine->vis.showPrediction = true;
		}
		else if (strcmp(argv[i], "--grid") == 0 && i + 1 < argc) {
			int p = atoi(argv[++i]);
			if (p >= 0 && p < GRID_PALETTE_COUNT) engine->vis.gridPalette = p;
		}
	}

	EngineUpdate(engine);
	EngineDestroy(engine);

	return 0;
}