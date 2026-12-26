#pragma once
#include <raylib.h>
#include <stdbool.h>
#include "../bodies/celestial_body.h"

// Tunables
#define MAX_CELESTIAL_BODY_COUNT  CELESTIAL_MAX_BODIES
#define SIM_DT                    (1.0f / 60.0f)   // Fixed physics step
#define MAX_STEPS_PER_FRAME       480
#define MIN_BODY_MASS             0.01f

#define TRAIL_CAPACITY            900              // Samples stored per body
#define TRAIL_SAMPLE_STEPS        2                // Physics steps between trail samples

#define PREDICT_MAX_STEPS         3600
#define PREDICT_STRIDE            4
#define PREDICT_CAPACITY          (PREDICT_MAX_STEPS / PREDICT_STRIDE + 2)

#define BODY_NAME_LEN             32
#define SPAWN_VELOCITY_SCALE      0.35f            // World units of drag -> units/s of launch speed
#define TOAST_DURATION            2.6f

#define BODY_PALETTE_COUNT        10
extern const Color BODY_PALETTE[BODY_PALETTE_COUNT];

// Types
typedef struct {
	char    name[BODY_NAME_LEN];
	bool    isStar;
	Vector3 trail[TRAIL_CAPACITY];
	int     trailHead;      // Next write index
	int     trailCount;
	int     trailTick;
} BodyInfo;

typedef enum {
	GRID_PALETTE_CLASSIC,
	GRID_PALETTE_NEON,
	GRID_PALETTE_EMBER,
	GRID_PALETTE_MONO,
	GRID_PALETTE_COUNT
} GridPalette;

typedef struct {
	bool  showGrid;
	bool  showTrails;
	bool  showPrediction;
	bool  showGlow;
	bool  showStarfield;
	bool  showLabels;
	bool  showVelocity;
	bool  autoRotate;

	float gridExtent;       // World size of the grid
	int   gridCells;        // Cells per side
	float warpScale;        // Visual depth of the gravity wells
	int   gridPalette;

	int   trailLength;      // Samples drawn
	int   predictionSteps;  // Physics steps simulated ahead
} VisualSettings;

typedef struct {
	float mass;
	float radius;
	Color color;
	bool  isStar;
	bool  randomColor;
} SpawnSettings;

typedef struct {
	Vector3 target;
	Vector3 targetGoal;
	float   yaw;
	float   pitch;
	float   distance;
	float   distanceGoal;
	bool    rotating;
	bool    panning;
} OrbitCamera;

typedef enum { DRAG_NONE, DRAG_SPAWN, DRAG_MOVE } DragMode;

typedef struct {
	DragMode mode;
	bool     dragging;      // Mouse moved past the drag threshold
	Vector2  pressMouse;
	Vector3  anchor;        // Spawn position
	Vector3  current;       // Current point on the drag plane
	int      bodyIndex;     // Body being moved
	float    planeY;
	Vector3  moveOffset;
} Interaction;

typedef struct {
	bool  showUI;
	bool  showHelp;
	bool  secSimulation;
	bool  secScenarios;
	bool  secSpawn;
	bool  secVisuals;
	bool  secGrid;
	float hiddenHintTimer;
} HudState;

struct Renderer;

typedef struct Engine {
	// Screen properties
	const char* title;
	int screenWidth;
	int screenHeight;

	// FPS to run the window at (physics runs at a fixed step independently)
	int targetFPS;

	// Engine camera
	Camera3D    camera;
	OrbitCamera orbit;

	// Celestial bodies
	CelestialBody* bodies;
	BodyInfo*      info;
	int            celestialBodyCount;
	Vector3        renderPos[MAX_CELESTIAL_BODY_COUNT];   // Interpolated draw positions

	// Simulation clock
	bool      paused;
	float     timeScale;
	float     accumulator;
	double    simTime;
	long long stepCount;
	int       pendingSteps;
	bool      mergeOnCollision;

	// Diagnostics
	double energyBaseline;
	double energyNow;
	bool   energyDirty;

	// Scenario
	int          scenario;
	unsigned int scenarioSeed;
	int          nameCounter;

	// Selection
	int selected;
	int hovered;
	int followed;

	Interaction input;

	// Trajectory prediction ([body][PREDICT_CAPACITY])
	Vector3* predictPaths;
	int      predictCount;
	int      predictLength;
	bool     predictHasGhost;

	VisualSettings vis;
	SpawnSettings  spawn;
	HudState       hud;

	char  toast[128];
	float toastTimer;

	struct Renderer* renderer;
} Engine;

Engine* EngineInit(const char* title, int screenWidth, int screenHeight, int targetFPS, bool fullscreen);
void    EngineUpdate(Engine* engine);
void    EngineRender(Engine* engine);
void    EngineDestroy(Engine* engine);

int     CreateBody(Engine* engine, float mass, float radius, Vector3 position, Color color);
int     EngineAddBody(Engine* engine, const char* name, float mass, float radius,
                      Vector3 position, Vector3 velocity, Color color, bool isStar);
void    EngineRemoveBody(Engine* engine, int index);
void    EngineClearBodies(Engine* engine);
void    EngineMoveBody(Engine* engine, int index, Vector3 position);
Vector3 EngineGetVelocity(const Engine* engine, int index);
void    EngineSetVelocity(Engine* engine, int index, Vector3 velocity);
int     EngineDominantBody(const Engine* engine, Vector3 position, int exclude);
Vector3 EngineCircularVelocity(const Engine* engine, Vector3 position, int exclude, int* outDominant);
void    EngineZeroMomentum(Engine* engine);

void    EngineStep(Engine* engine);
void    EngineChangeSpeed(Engine* engine, int direction);
void    EngineMarkEdited(Engine* engine);
void    EngineToast(Engine* engine, const char* fmt, ...);