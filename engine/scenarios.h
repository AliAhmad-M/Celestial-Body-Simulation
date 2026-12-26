#pragma once
#include "engine.h"

typedef enum {
	SCENARIO_SUN_EARTH,
	SCENARIO_BINARY,
	SCENARIO_FIGURE_EIGHT,
	SCENARIO_EMPTY,
	SCENARIO_COUNT
} ScenarioId;

const char* ScenarioName(int id);
const char* ScenarioDescription(int id);
float       ScenarioCameraDistance(int id);
void        LoadScenario(Engine* engine, int id);

