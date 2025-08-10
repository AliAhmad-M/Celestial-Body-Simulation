#include "engine/engine.h"

#define TITLE		"GRAVITY SIMULTATION"
#define SCREEN_W	1280
#define SCREEN_H	720
#define TARGET_FPS	60

int main() {
	Engine* engine = EngineInit(TITLE, SCREEN_W, SCREEN_H, TARGET_FPS);
	EngineUpdate(engine);
	EngineDestroy(engine);

	return 0;
}