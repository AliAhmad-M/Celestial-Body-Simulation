#pragma once
#include "engine.h"

typedef struct Renderer Renderer;

Renderer* RendererCreate(void);
void      RendererDestroy(Renderer* renderer);

// 3D scene: starfield, bodies, spacetime grid, trails, predictions, glow
void      RenderWorld(Engine* engine, Renderer* renderer);
// 2D overlays drawn on top of the scene: labels, drag readouts
void      RenderOverlay(Engine* engine, Renderer* renderer);

