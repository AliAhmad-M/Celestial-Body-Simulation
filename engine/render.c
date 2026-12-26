#include "render.h"
#include "vmath.h"
#include "../ui/ui.h"
#include <rlgl.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define STAR_COUNT   1600
#define STAR_SHELL   480.0f
#define MAX_LIGHTS   4

struct Renderer {
	Shader   shader;
	bool     shaderOk;
	int      locViewPos, locEmissive, locLightCount, locLightPos, locLightColor;

	Mesh     sphere;
	Material material;

	Texture2D glow;

	Vector3  starDir[STAR_COUNT];
	float    starSize[STAR_COUNT];
	Color    starColor[STAR_COUNT];

	Vector3* gridPoints;
	float*   gridDepth;
	int      gridCapacity;
};

static const char* BODY_VS =
	"#version 330\n"
	"in vec3 vertexPosition;\n"
	"in vec3 vertexNormal;\n"
	"uniform mat4 mvp;\n"
	"uniform mat4 matModel;\n"
	"out vec3 fragPos;\n"
	"out vec3 fragNormal;\n"
	"void main() {\n"
	"    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));\n"
	"    fragNormal = normalize(mat3(matModel) * vertexNormal);\n"
	"    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
	"}\n";

static const char* BODY_FS =
	"#version 330\n"
	"in vec3 fragPos;\n"
	"in vec3 fragNormal;\n"
	"uniform vec4 colDiffuse;\n"
	"uniform vec3 viewPos;\n"
	"uniform float emissive;\n"
	"uniform int lightCount;\n"
	"uniform vec3 lightPos[4];\n"
	"uniform vec3 lightColor[4];\n"
	"out vec4 finalColor;\n"
	"void main() {\n"
	"    vec3 n = normalize(fragNormal);\n"
	"    vec3 v = normalize(viewPos - fragPos);\n"
	"    float ndv = clamp(dot(n, v), 0.0, 1.0);\n"
	"    vec3 base = colDiffuse.rgb;\n"
	"    if (emissive > 0.5) {\n"
	"        vec3 core = mix(base, vec3(1.0), 0.7);\n"
	"        vec3 c = mix(base * 1.1, core, pow(ndv, 1.4));\n"
	"        finalColor = vec4(c, 1.0);\n"
	"        return;\n"
	"    }\n"
	"    vec3 light = vec3(0.14);\n"
	"    vec3 rim = vec3(0.0);\n"
	"    if (lightCount == 0) {\n"
	"        vec3 l = normalize(vec3(0.35, 0.9, 0.25));\n"
	"        light += vec3(0.9) * max(dot(n, l), 0.0);\n"
	"        rim += vec3(0.5) * pow(1.0 - ndv, 3.0);\n"
	"    }\n"
	"    for (int i = 0; i < 4; i++) {\n"
	"        if (i >= lightCount) break;\n"
	"        vec3 l = normalize(lightPos[i] - fragPos);\n"
	"        float d = dot(n, l);\n"
	"        light += lightColor[i] * smoothstep(-0.12, 1.0, d);\n"
	"        rim += lightColor[i] * pow(1.0 - ndv, 3.0) * clamp(d + 0.35, 0.0, 1.0);\n"
	"    }\n"
	"    vec3 c = base * light + base * rim * 0.7;\n"
	"    finalColor = vec4(c, 1.0);\n"
	"}\n";

static unsigned int starRng = 0x9E3779B9u;
static float StarRandom(void) {
	starRng ^= starRng << 13;
	starRng ^= starRng >> 17;
	starRng ^= starRng << 5;
	return (starRng & 0xFFFFFF) / 16777216.0f;
}

static Texture2D MakeGlowTexture(int size) {
	Color* pixels = malloc((size_t)size * size * sizeof(Color));
	if (!pixels) return (Texture2D){ 0 };

	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			float dx = (x + 0.5f) / size * 2.0f - 1.0f;
			float dy = (y + 0.5f) / size * 2.0f - 1.0f;
			float d = sqrtf(dx * dx + dy * dy);
			float a = 0.0f;
			if (d < 1.0f) {
				float f = 1.0f - d;
				a = f * f * 0.75f + expf(-d * d * 22.0f) * 0.45f;
				if (a > 1.0f) a = 1.0f;
			}
			pixels[y * size + x] = (Color){ 255, 255, 255, (unsigned char)(a * 255.0f) };
		}
	}

	Image image = {
		.data = pixels,
		.width = size,
		.height = size,
		.mipmaps = 1,
		.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8
	};
	Texture2D texture = LoadTextureFromImage(image);
	free(pixels);

	GenTextureMipmaps(&texture);
	SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
	return texture;
}

Renderer* RendererCreate(void) {
	Renderer* r = calloc(1, sizeof(Renderer));
	if (!r) return NULL;

	r->shader = LoadShaderFromMemory(BODY_VS, BODY_FS);
	r->shaderOk = IsShaderValid(r->shader) && r->shader.id != rlGetShaderIdDefault();
	if (r->shaderOk) {
		r->locViewPos = GetShaderLocation(r->shader, "viewPos");
		r->locEmissive = GetShaderLocation(r->shader, "emissive");
		r->locLightCount = GetShaderLocation(r->shader, "lightCount");
		r->locLightPos = GetShaderLocation(r->shader, "lightPos");
		r->locLightColor = GetShaderLocation(r->shader, "lightColor");
	}
	else {
		TraceLog(LOG_WARNING, "Body shader unavailable, falling back to flat spheres");
	}

	r->sphere = GenMeshSphere(1.0f, 40, 40);
	r->material = LoadMaterialDefault();
	if (r->shaderOk) r->material.shader = r->shader;

	r->glow = MakeGlowTexture(128);

	for (int i = 0; i < STAR_COUNT; i++) {
		// Uniform direction on the sphere
		float z = StarRandom() * 2.0f - 1.0f;
		float a = StarRandom() * 2.0f * PI;
		float s = sqrtf(1.0f - z * z);
		r->starDir[i] = V3(s * cosf(a), z, s * sinf(a));

		float m = StarRandom();
		r->starSize[i] = 1.0f + m * m * m * 4.5f;
		float tint = StarRandom();
		Color c = tint < 0.15f ? (Color){ 255, 214, 170, 255 }
		        : tint < 0.35f ? (Color){ 170, 200, 255, 255 }
		        : (Color){ 235, 238, 255, 255 };
		c.a = (unsigned char)(70 + StarRandom() * 150);
		r->starColor[i] = c;
	}

	return r;
}

void RendererDestroy(Renderer* r) {
	if (!r) return;
	if (r->shaderOk) UnloadShader(r->shader);
	UnloadMesh(r->sphere);
	MemFree(r->material.maps);
	UnloadTexture(r->glow);
	free(r->gridPoints);
	free(r->gridDepth);
	free(r);
}

// Camera facing quad strip segment
static void Ribbon(Vector3 cam, Vector3 a, Vector3 b, float wa, float wb, Color ca, Color cb) {
	Vector3 dir = V3Sub(b, a);
	Vector3 mid = V3Scale(V3Add(a, b), 0.5f);
	Vector3 side = V3Normalize(V3Cross(dir, V3Sub(cam, mid)));
	if (side.x == 0.0f && side.y == 0.0f && side.z == 0.0f) return;

	Vector3 a0 = V3Sub(a, V3Scale(side, wa * 0.5f));
	Vector3 a1 = V3Add(a, V3Scale(side, wa * 0.5f));
	Vector3 b0 = V3Sub(b, V3Scale(side, wb * 0.5f));
	Vector3 b1 = V3Add(b, V3Scale(side, wb * 0.5f));

	rlBegin(RL_TRIANGLES);
	rlColor4ub(ca.r, ca.g, ca.b, ca.a); rlVertex3f(a0.x, a0.y, a0.z);
	rlColor4ub(ca.r, ca.g, ca.b, ca.a); rlVertex3f(a1.x, a1.y, a1.z);
	rlColor4ub(cb.r, cb.g, cb.b, cb.a); rlVertex3f(b1.x, b1.y, b1.z);

	rlColor4ub(ca.r, ca.g, ca.b, ca.a); rlVertex3f(a0.x, a0.y, a0.z);
	rlColor4ub(cb.r, cb.g, cb.b, cb.a); rlVertex3f(b1.x, b1.y, b1.z);
	rlColor4ub(cb.r, cb.g, cb.b, cb.a); rlVertex3f(b0.x, b0.y, b0.z);
	rlEnd();
}

static float PixelWidth(Vector3 cam, Vector3 p, float pixels) {
	return fmaxf(0.01f, V3Distance(cam, p) * 0.00105f * pixels);
}

static void Arrow(Vector3 cam, Vector3 from, Vector3 to, Color color, float pixels) {
	Vector3 d = V3Sub(to, from);
	float len = V3Length(d);
	if (len < 0.05f) return;
	Vector3 dir = V3Scale(d, 1.0f / len);
	float w = PixelWidth(cam, to, pixels);
	float head = fminf(len * 0.35f, w * 7.0f);
	Vector3 base = V3Sub(to, V3Scale(dir, head));
	Ribbon(cam, from, base, w, w, color, color);
	DrawCylinderEx(base, to, w * 2.4f, 0.0f, 12, color);
}

static void BeginTransparentPass(int blendMode) {
	rlDrawRenderBatchActive();
	rlDisableDepthMask();
	rlDisableBackfaceCulling();
	BeginBlendMode(blendMode);
}

static void EndTransparentPass(void) {
	EndBlendMode();
	rlDrawRenderBatchActive();
	rlEnableBackfaceCulling();
	rlEnableDepthMask();
}

static bool IsStar(const Engine* e, int i) { return e->info[i].isStar; }

static void DrawStarfield(Engine* e, Renderer* r) {
	Vector3 cam = e->camera.position;
	BeginTransparentPass(BLEND_ADDITIVE);
	for (int i = 0; i < STAR_COUNT; i++) {
		Vector3 p = V3Add(cam, V3Scale(r->starDir[i], STAR_SHELL));
		DrawBillboard(e->camera, r->glow, p, r->starSize[i], r->starColor[i]);
	}
	EndTransparentPass();
}

static Color GridColor(int palette, float t, float fade) {
	Color c;
	float a;
	switch (palette) {
	case GRID_PALETTE_NEON:
		c = LerpColor((Color){ 40, 110, 255, 255 }, (Color){ 255, 70, 230, 255 }, t);
		a = 0.35f + 0.65f * t;
		break;
	case GRID_PALETTE_EMBER:
		c = t < 0.6f ? LerpColor((Color){ 110, 44, 26, 255 }, (Color){ 255, 128, 44, 255 }, t / 0.6f)
		             : LerpColor((Color){ 255, 128, 44, 255 }, (Color){ 255, 240, 205, 255 }, (t - 0.6f) / 0.4f);
		a = 0.35f + 0.65f * t;
		break;
	case GRID_PALETTE_MONO:
		c = LerpColor((Color){ 72, 84, 112, 255 }, (Color){ 236, 240, 255, 255 }, t);
		a = 0.3f + 0.7f * t;
		break;
	default:
		// Depth colouring
		c = (Color){ (unsigned char)(t * 255), 128, (unsigned char)((1.0f - t) * 255), 255 };
		a = 0.55f + 0.45f * t;
		break;
	}
	c.a = (unsigned char)(Clampf(a * fade, 0.0f, 1.0f) * 255.0f);
	return c;
}

static void DrawSpacetimeGrid(Engine* e, Renderer* r) {
	const VisualSettings* vs = &e->vis;
	const int cells = vs->gridCells;
	const int n = cells + 1;
	const float spacing = vs->gridExtent / cells;
	const float GRID_EXTENT = vs->gridExtent * 0.5f;
	const float MIN_GRID_Y = 0.0f;
	const float WARP_SCALE = vs->warpScale;
	const float FALLOFF = 1.0f;

	if (n * n > r->gridCapacity) {
		free(r->gridPoints);
		free(r->gridDepth);
		r->gridCapacity = n * n;
		r->gridPoints = malloc(sizeof(Vector3) * r->gridCapacity);
		r->gridDepth = malloc(sizeof(float) * r->gridCapacity);
		if (!r->gridPoints || !r->gridDepth) { r->gridCapacity = 0; return; }
	}

	float cx = roundf(e->orbit.target.x / spacing) * spacing;
	float cz = roundf(e->orbit.target.z / spacing) * spacing;

	float maxDepth = 0.0f;

	// Calculate all grid points and find maximum depth
	for (int i = 0; i < n; i++) {
		for (int j = 0; j < n; j++) {
			float x = cx - GRID_EXTENT + (i * spacing);
			float z = cz - GRID_EXTENT + (j * spacing);
			float y = 0.0f;

			// Apply gravitational bending from all celestial bodies
			for (int b = 0; b < e->celestialBodyCount; b++) {
				const CelestialBody* body = &e->bodies[b];
				float dx = x - e->renderPos[b].x;
				float dz = z - e->renderPos[b].z;
				float distance = sqrtf(dx * dx + dz * dz);
				if (distance < 0.1f) distance = 0.1f;

				// Warp effect: mass scaled by warpScale and distance falloff
				float effect = (body->mass * WARP_SCALE) / (FALLOFF == 1.0f ? distance : powf(distance, FALLOFF));

				// Limit depth to avoid extreme warping
				effect = fminf(effect, body->mass * WARP_SCALE * 1.5f);
				y -= effect;
			}

			// Clamp to minimum Y offset
			y = fmaxf(y, MIN_GRID_Y - 16.0f);

			r->gridPoints[i * n + j] = V3(x, y, z);
			r->gridDepth[i * n + j] = -y;
			maxDepth = fmaxf(maxDepth, -y);
		}
	}

	// Draw grid lines with colour based on depth and a soft circular fade
	const float invMax = maxDepth > 0.0f ? 1.0f / maxDepth : 0.0f;
	const float invHalf = 1.0f / GRID_EXTENT;

	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < n; i++) {
			for (int j = 0; j < cells; j++) {
				int ia = pass == 0 ? i * n + j : j * n + i;
				int ib = pass == 0 ? i * n + j + 1 : (j + 1) * n + i;
				Vector3 a = r->gridPoints[ia];
				Vector3 b = r->gridPoints[ib];

				float mx = (a.x + b.x) * 0.5f - cx;
				float mz = (a.z + b.z) * 0.5f - cz;
				float fade = 1.0f - Smoothstep(0.6f, 1.0f, sqrtf(mx * mx + mz * mz) * invHalf);
				if (fade <= 0.01f) continue;

				float t = (r->gridDepth[ia] + r->gridDepth[ib]) * 0.5f * invMax;
				DrawLine3D(a, b, GridColor(vs->gridPalette, t, fade));
			}
		}
	}
}

static void DrawBodies(Engine* e, Renderer* r) {
	// Up to four of the heaviest stars light the planets
	int lights[MAX_LIGHTS];
	int lightCount = 0;
	for (int i = 0; i < e->celestialBodyCount; i++) {
		if (!IsStar(e, i)) continue;
		if (lightCount < MAX_LIGHTS) { lights[lightCount++] = i; continue; }
		int weakest = 0;
		for (int k = 1; k < MAX_LIGHTS; k++) if (e->bodies[lights[k]].mass < e->bodies[lights[weakest]].mass) weakest = k;
		if (e->bodies[i].mass > e->bodies[lights[weakest]].mass) lights[weakest] = i;
	}

	if (r->shaderOk) {
		float lightPos[MAX_LIGHTS * 3] = { 0 };
		float lightColor[MAX_LIGHTS * 3] = { 0 };
		for (int k = 0; k < lightCount; k++) {
			Vector3 p = e->renderPos[lights[k]];
			Color c = LerpColor(e->bodies[lights[k]].color, WHITE, 0.55f);
			lightPos[k * 3 + 0] = p.x; lightPos[k * 3 + 1] = p.y; lightPos[k * 3 + 2] = p.z;
			lightColor[k * 3 + 0] = c.r / 255.0f;
			lightColor[k * 3 + 1] = c.g / 255.0f;
			lightColor[k * 3 + 2] = c.b / 255.0f;
		}
		SetShaderValue(r->shader, r->locViewPos, &e->camera.position, SHADER_UNIFORM_VEC3);
		SetShaderValue(r->shader, r->locLightCount, &lightCount, SHADER_UNIFORM_INT);
		if (lightCount > 0) {
			SetShaderValueV(r->shader, r->locLightPos, lightPos, SHADER_UNIFORM_VEC3, lightCount);
			SetShaderValueV(r->shader, r->locLightColor, lightColor, SHADER_UNIFORM_VEC3, lightCount);
		}
	}

	for (int i = 0; i < e->celestialBodyCount; i++) {
		const CelestialBody* body = &e->bodies[i];
		Vector3 p = e->renderPos[i];
		float s = body->radius;

		if (r->shaderOk) {
			float emissive = IsStar(e, i) ? 1.0f : 0.0f;
			SetShaderValue(r->shader, r->locEmissive, &emissive, SHADER_UNIFORM_FLOAT);
			r->material.maps[MATERIAL_MAP_DIFFUSE].color = body->color;
			Matrix transform = {
				s, 0, 0, p.x,
				0, s, 0, p.y,
				0, 0, s, p.z,
				0, 0, 0, 1
			};
			DrawMesh(r->sphere, r->material, transform);
		}
		else {
			DrawSphereEx(p, s, 24, 24, body->color);
		}
	}
}

static void DrawTrails(Engine* e) {
	Vector3 cam = e->camera.position;
	for (int i = 0; i < e->celestialBodyCount; i++) {
		const BodyInfo* info = &e->info[i];
		int count = info->trailCount < e->vis.trailLength ? info->trailCount : e->vis.trailLength;
		if (count < 2) continue;

		Color color = LerpColor(e->bodies[i].color, WHITE, 0.15f);
		float widthPx = (i == e->selected) ? 3.4f : 2.2f;
		float maxAlpha = (i == e->selected) ? 0.95f : 0.7f;

		int start = (info->trailHead - count + TRAIL_CAPACITY) % TRAIL_CAPACITY;
		Vector3 prev = info->trail[start];
		prev.y = fmaxf(prev.y, 0.0f);
		float prevT = 0.0f;

		for (int k = 1; k <= count; k++) {
			Vector3 p;
			if (k < count) {
				p = info->trail[(start + k) % TRAIL_CAPACITY];
				p.y = fmaxf(p.y, 0.0f);
			}
			else {
				p = e->renderPos[i];   // Close the gap to the body
			}
			float t = (float)k / count;
			Ribbon(cam, prev, p,
			       PixelWidth(cam, prev, widthPx * (0.3f + 0.7f * prevT)),
			       PixelWidth(cam, p, widthPx * (0.3f + 0.7f * t)),
			       WithAlpha(color, prevT * prevT * maxAlpha),
			       WithAlpha(color, t * t * maxAlpha));
			prev = p;
			prevT = t;
		}
	}
}

static void DrawPath(Vector3 cam, const Vector3* path, int length, Color color, float alpha, float widthPx, bool dashed) {
	for (int k = 1; k < length; k++) {
		if (dashed && ((k / 3) % 2 == 1)) continue;
		float t0 = 1.0f - (float)(k - 1) / length;
		float t1 = 1.0f - (float)k / length;
		Ribbon(cam, path[k - 1], path[k],
		       PixelWidth(cam, path[k - 1], widthPx), PixelWidth(cam, path[k], widthPx),
		       WithAlpha(color, t0 * alpha), WithAlpha(color, t1 * alpha));
	}
}

static void DrawPredictions(Engine* e) {
	if (e->predictLength < 2) return;
	Vector3 cam = e->camera.position;

	int realCount = e->predictHasGhost ? e->predictCount - 1 : e->predictCount;
	if (e->vis.showPrediction) {
		for (int b = 0; b < realCount && b < e->celestialBodyCount; b++) {
			DrawPath(cam, &e->predictPaths[b * PREDICT_CAPACITY], e->predictLength,
			         LerpColor(e->bodies[b].color, WHITE, 0.3f), b == e->selected ? 0.8f : 0.45f, 1.8f, true);
		}
	}
	if (e->predictHasGhost) {
		DrawPath(cam, &e->predictPaths[realCount * PREDICT_CAPACITY], e->predictLength,
		         LerpColor(e->spawn.color, WHITE, 0.35f), 0.95f, 2.6f, true);
	}
}

static void DrawSelection(Engine* e) {
	Vector3 cam = e->camera.position;
	float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);

	for (int pass = 0; pass < 2; pass++) {
		int i = pass == 0 ? e->selected : e->hovered;
		if (i < 0 || i >= e->celestialBodyCount) continue;
		if (pass == 1 && i == e->selected) continue;

		Vector3 c = e->renderPos[i];
		float radius = e->bodies[i].radius * 1.45f + 0.25f + (pass == 0 ? pulse * 0.08f : 0.0f);
		Color color = pass == 0 ? WithAlpha(LerpColor(e->bodies[i].color, WHITE, 0.6f), 0.55f + 0.35f * pulse)
		                        : WithAlpha(WHITE, 0.35f);
		const int SEG = 72;
		for (int s = 0; s < SEG; s++) {
			float a0 = (float)s / SEG * 2.0f * PI;
			float a1 = (float)(s + 1) / SEG * 2.0f * PI;
			Vector3 p0 = V3(c.x + cosf(a0) * radius, c.y, c.z + sinf(a0) * radius);
			Vector3 p1 = V3(c.x + cosf(a1) * radius, c.y, c.z + sinf(a1) * radius);
			float w = PixelWidth(cam, p0, pass == 0 ? 2.4f : 1.6f);
			Ribbon(cam, p0, p1, w, w, color, color);
		}
	}
}

static void DrawVelocityVectors(Engine* e) {
	Vector3 cam = e->camera.position;
	for (int i = 0; i < e->celestialBodyCount; i++) {
		Vector3 v = EngineGetVelocity(e, i);
		Vector3 from = e->renderPos[i];
		Vector3 to = V3Add(from, V3Scale(v, 1.5f));
		Arrow(cam, from, to, WithAlpha(LerpColor(e->bodies[i].color, WHITE, 0.6f), 0.85f), 2.0f);
	}
}

static void DrawSpawnPreview(Engine* e, Renderer* r) {
	const Interaction* in = &e->input;
	if (in->mode != DRAG_SPAWN) return;

	DrawSphereEx(in->anchor, e->spawn.radius, 20, 20, WithAlpha(e->spawn.color, 0.55f));
	(void)r;
}

static void DrawGlows(Engine* e, Renderer* r) {
	BeginTransparentPass(BLEND_ADDITIVE);
	for (int i = 0; i < e->celestialBodyCount; i++) {
		const CelestialBody* body = &e->bodies[i];
		Vector3 p = e->renderPos[i];
		if (IsStar(e, i)) {
			DrawBillboard(e->camera, r->glow, p, body->radius * 11.0f, WithAlpha(body->color, 0.45f));
			DrawBillboard(e->camera, r->glow, p, body->radius * 4.2f, WithAlpha(LerpColor(body->color, WHITE, 0.5f), 0.85f));
		}
		else {
			DrawBillboard(e->camera, r->glow, p, body->radius * 3.4f, WithAlpha(body->color, 0.28f));
		}
	}
	if (e->input.mode == DRAG_SPAWN) {
		float size = e->spawn.radius * (e->spawn.isStar ? 8.0f : 3.4f);
		DrawBillboard(e->camera, r->glow, e->input.anchor, size, WithAlpha(e->spawn.color, 0.5f));
	}
	EndTransparentPass();
}

void RenderWorld(Engine* e, Renderer* r) {
	if (!r) return;

	// Subtle vertical gradient behind everything
	DrawRectangleGradientV(0, 0, e->screenWidth, e->screenHeight, (Color){ 6, 8, 18, 255 }, (Color){ 12, 10, 24, 255 });

	BeginMode3D(e->camera);

	if (e->vis.showStarfield) DrawStarfield(e, r);

	DrawBodies(e, r);
	DrawSpawnPreview(e, r);

	if (e->vis.showGrid) DrawSpacetimeGrid(e, r);

	BeginTransparentPass(BLEND_ALPHA);
	if (e->vis.showTrails) DrawTrails(e);
	DrawPredictions(e);
	DrawSelection(e);
	if (e->vis.showVelocity) DrawVelocityVectors(e);
	if (e->input.mode == DRAG_SPAWN && e->input.dragging) {
		Arrow(e->camera.position, e->input.anchor, e->input.current, WithAlpha(WHITE, 0.9f), 2.4f);
	}
	EndTransparentPass();

	if (e->vis.showGlow) DrawGlows(e, r);

	EndMode3D();
}

static bool ToScreen(const Engine* e, Vector3 p, Vector2* out) {
	Vector3 forward = V3Normalize(V3Sub(e->camera.target, e->camera.position));
	if (V3Dot(V3Sub(p, e->camera.position), forward) <= 0.1f) return false;
	*out = GetWorldToScreen(p, e->camera);
	return true;
}

void RenderOverlay(Engine* e, Renderer* r) {
	(void)r;

	if (e->vis.showLabels && e->hud.showUI) {
		for (int i = 0; i < e->celestialBodyCount; i++) {
			Vector3 p = e->renderPos[i];
			p.y += e->bodies[i].radius + 0.25f;
			Vector2 s;
			if (!ToScreen(e, p, &s)) continue;

			bool highlight = (i == e->selected || i == e->hovered);
			const char* name = e->info[i].name;
			float w = UiTextWidth(UI_FONT_SMALL, name);
			float x = s.x - w * 0.5f;
			float y = s.y - UiFontSize(UI_FONT_SMALL) - 6.0f;
			UiText(UI_FONT_SMALL, name, x + 1, y + 1, (Color){ 0, 0, 0, 160 });
			UiText(UI_FONT_SMALL, name, x, y, highlight ? WHITE : (Color){ 200, 208, 228, 200 });
		}
	}

	// Launch speed readout while dragging
	if (e->input.mode == DRAG_SPAWN && e->input.dragging) {
		Vector3 v = V3Scale(V3Sub(e->input.current, e->input.anchor), SPAWN_VELOCITY_SCALE);
		char text[64];
		snprintf(text, sizeof(text), "v = %.2f", V3Length(v));
		Vector2 m = GetMousePosition();
		float w = UiTextWidth(UI_FONT_BODY, text) + 16;
		Rectangle box = { m.x + 18, m.y + 10, w, 24 };
		DrawRectangleRounded(box, 0.5f, 8, (Color){ 14, 17, 27, 220 });
		UiText(UI_FONT_BODY, text, box.x + 8, box.y + (box.height - UiFontSize(UI_FONT_BODY)) * 0.5f, WHITE);
	}
}
