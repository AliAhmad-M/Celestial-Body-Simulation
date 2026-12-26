#pragma once
#include "engine.h"

void CameraControllerInit(OrbitCamera* orbit);
void CameraControllerReset(Engine* engine);
void CameraControllerUpdate(Engine* engine, float dt, bool uiWantsMouse);
void CameraControllerApply(Engine* engine);

