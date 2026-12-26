#include "ui.h"
#include "../engine/vmath.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define UI_PAD         12.0f
#define UI_GAP         6.0f
#define UI_GAP_X       6.0f
#define UI_MAX_PANELS  24
#define UI_MAX_COLS    12
#define UI_ANIM_SLOTS  256

UiTheme uiTheme = {
	.panel = { 18,  18,  18, 242 },
	.panelBorder = { 72,  72,  72, 255 },
	.text = { 222, 222, 222, 255 },
	.textDim = { 142, 142, 142, 255 },
	.textFaint = { 94,  94,  94, 255 },
	.accent = { 205, 205, 205, 255 },
	.widget = { 30,  30,  30, 255 },
	.widgetHover = { 46,  46,  46, 255 },
	.widgetActive = { 66,  66,  66, 255 },
	.danger = { 255, 255, 255, 255 },
	.success = { 222, 222, 222, 255 },
	.warning = { 255, 255, 255, 255 },
};

typedef struct {
	unsigned int id;
	Rectangle    rect;
	float        contentHeight;
	float        scroll;
	bool         scrollable;
} PanelState;

typedef struct {
	unsigned int id;
	float        value;
} AnimSlot;

static struct {
	Font  font[UI_FONT_COUNT];
	bool  owned[UI_FONT_COUNT];
	float size[UI_FONT_COUNT];
	float spacing[UI_FONT_COUNT];

	PanelState  panels[UI_MAX_PANELS];
	int         panelCount;
	PanelState* panel;

	float x, y, w;
	int   rowCols, rowIdx;
	float rowY, rowH;
	float colX[UI_MAX_COLS], colW[UI_MAX_COLS];

	unsigned int active;
	unsigned int seed;
	bool  blocked, modal, wantMouse;
	bool  clipping;
	Rectangle clip;
	Vector2 mouse;

	Rectangle frameRects[UI_MAX_PANELS];
	int       frameRectCount;

	AnimSlot anim[UI_ANIM_SLOTS];

	unsigned int tooltipId;
	unsigned int tooltipSeen;
	float        tooltipTime;
	const char* tooltipText;
} g;

//
// Fonts
//
static const char* const FONT_REGULAR[] = {
	"C:/Windows/Fonts/consola.ttf",
	"C:/Windows/Fonts/cour.ttf",
	"/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
	"/System/Library/Fonts/Supplemental/Courier New.ttf",
	NULL
};

static const char* const FONT_BOLD[] = {
	"C:/Windows/Fonts/consolab.ttf",
	"C:/Windows/Fonts/courbd.ttf",
	"/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
	"/System/Library/Fonts/Supplemental/Courier New Bold.ttf",
	NULL
};

static Font LoadFirstFont(const char* const* paths, int size, bool* owned) {
	int codepoints[128];
	int count = 0;
	for (int c = 32; c < 127; c++) codepoints[count++] = c;
	static const int EXTRA[] = { 0x00B7, 0x00D7, 0x2022, 0x2013, 0x2014, 0x2190, 0x2191, 0x2192, 0x2193, 0x00B0, 0x0394, 0x2248 };
	for (int i = 0; i < (int)(sizeof(EXTRA) / sizeof(EXTRA[0])); i++) codepoints[count++] = EXTRA[i];

	for (int i = 0; paths[i]; i++) {
		if (!FileExists(paths[i])) continue;
		Font font = LoadFontEx(paths[i], size, codepoints, count);
		if (font.texture.id != 0 && font.glyphCount > 0) {
			SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
			*owned = true;
			return font;
		}
	}
	*owned = false;
	return GetFontDefault();
}

void UiInit(void) {
	memset(&g, 0, sizeof(g));
	static const int SIZES[UI_FONT_COUNT] = { 13, 14, 14, 13, 16 };
	for (int i = 0; i < UI_FONT_COUNT; i++) {
		bool bold = (i == UI_FONT_BOLD || i == UI_FONT_HEADER || i == UI_FONT_TITLE);
		g.font[i] = LoadFirstFont(bold ? FONT_BOLD : FONT_REGULAR, SIZES[i], &g.owned[i]);
		g.size[i] = (float)SIZES[i];
		g.spacing[i] = g.owned[i] ? 0.0f : SIZES[i] / 10.0f;
	}
}

void UiShutdown(void) {
	for (int i = 0; i < UI_FONT_COUNT; i++) {
		if (g.owned[i]) UnloadFont(g.font[i]);
		g.owned[i] = false;
	}
}

float UiFontSize(UiFontStyle style) { return g.size[style]; }

void UiText(UiFontStyle style, const char* text, float x, float y, Color color) {
	DrawTextEx(g.font[style], text, (Vector2) { roundf(x), roundf(y) }, g.size[style], g.spacing[style], color);
}

float UiTextWidth(UiFontStyle style, const char* text) {
	return MeasureTextEx(g.font[style], text, g.size[style], g.spacing[style]).x;
}

//
// Drawing helpers (corners are always square; radius is kept for the API)
//
void UiRoundRect(Rectangle r, float radius, Color color) {
	(void)radius;
	DrawRectangleRec(r, color);
}

void UiRoundRectLines(Rectangle r, float radius, float thickness, Color color) {
	(void)radius;
	DrawRectangleLinesEx(r, thickness, color);
}

static void UiTriangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
	// raylib wants counter-clockwise winding; fix it up whatever the caller passed
	float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
	if (cross > 0.0f) { Vector2 t = b; b = c; c = t; }
	DrawTriangle(a, b, c, color);
}

static void TextCentered(UiFontStyle style, const char* text, Rectangle r, Color color) {
	float w = UiTextWidth(style, text);
	UiText(style, text, r.x + (r.width - w) * 0.5f, r.y + (r.height - g.size[style]) * 0.5f, color);
}

//
// Ids, hit testing, animation
//
static unsigned int Hash(const char* s, unsigned int seed) {
	unsigned int h = 2166136261u ^ seed;
	while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
	return h ? h : 1u;
}

static unsigned int HashInt(unsigned int base, int i) {
	unsigned int h = (base ^ ((unsigned int)(i + 1) * 2654435761u)) * 16777619u;
	return h ? h : 1u;
}

static unsigned int Id(const char* label) { return Hash(label, g.seed); }

// Strips the "##id" suffix used to disambiguate labels
static const char* Display(const char* label) {
	static char buffers[4][160];
	static int slot = 0;
	const char* p = strstr(label, "##");
	if (!p) return label;
	slot = (slot + 1) % 4;
	int n = (int)(p - label);
	if (n > 159) n = 159;
	memcpy(buffers[slot], label, n);
	buffers[slot][n] = '\0';
	return buffers[slot];
}

static bool Hover(unsigned int id, Rectangle r) {
	if (g.blocked || g.modal) return false;
	if (g.active != 0 && g.active != id) return false;
	if (!CheckCollisionPointRec(g.mouse, r)) return false;
	if (g.clipping && !CheckCollisionPointRec(g.mouse, g.clip)) return false;
	return true;
}

static float Anim(unsigned int id, float target, float speed) {
	int start = (int)(id % UI_ANIM_SLOTS);
	AnimSlot* slot = NULL;
	for (int k = 0; k < 8; k++) {
		AnimSlot* s = &g.anim[(start + k) % UI_ANIM_SLOTS];
		if (s->id == id) { slot = s; break; }
		if (s->id == 0 && !slot) slot = s;
	}
	if (!slot) slot = &g.anim[start];
	if (slot->id != id) { slot->id = id; slot->value = target; }
	slot->value += (target - slot->value) * (1.0f - expf(-speed * GetFrameTime()));
	return slot->value;
}

static bool ButtonBehavior(unsigned int id, Rectangle r, bool* hovered, bool* held) {
	bool h = Hover(id, r);
	bool clicked = false;
	if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) g.active = id;
	if (g.active == id && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
		clicked = h;
		g.active = 0;
	}
	if (hovered) *hovered = h;
	if (held) *held = (g.active == id);
	return clicked;
}

static void Tooltip(unsigned int id, bool hovered, const char* text) {
	if (!hovered || !text) return;
	if (g.tooltipId != id) { g.tooltipId = id; g.tooltipTime = 0.0f; }
	g.tooltipSeen = id;
	g.tooltipText = text;
	g.tooltipTime += GetFrameTime();
}

//
// Frame
//
void UiBeginFrame(void) {
	g.mouse = GetMousePosition();
	g.frameRectCount = 0;
	g.blocked = false;
	g.modal = false;
	g.tooltipSeen = 0;
}

void UiSetBlocked(bool blocked) { g.blocked = blocked; }
void UiSetModal(bool modal) { g.modal = modal; }

void UiEndFrame(void) {
	if (g.tooltipSeen == 0) {
		g.tooltipId = 0;
		g.tooltipTime = 0.0f;
	}
	else if (g.tooltipTime > 0.45f && g.tooltipText) {
		float w = UiTextWidth(UI_FONT_SMALL, g.tooltipText) + 16.0f;
		Rectangle box = { g.mouse.x + 14.0f, g.mouse.y + 20.0f, w, 22.0f };
		if (box.x + box.width > GetScreenWidth() - 4) box.x = GetScreenWidth() - 4 - box.width;
		DrawRectangleRec(box, uiTheme.panel);
		DrawRectangleLinesEx(box, 1.0f, uiTheme.panelBorder);
		TextCentered(UI_FONT_SMALL, g.tooltipText, box, uiTheme.text);
	}

	if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) g.active = 0;

	bool over = false;
	for (int i = 0; i < g.frameRectCount; i++) {
		if (CheckCollisionPointRec(g.mouse, g.frameRects[i])) { over = true; break; }
	}
	g.wantMouse = g.modal || g.active != 0 || (over && !g.blocked);
}

bool UiWantsMouse(void) { return g.wantMouse; }

//
// Layout
//
static void FinishRow(void) {
	if (g.rowCols > 1 && g.rowIdx > 0) g.y = g.rowY + g.rowH + UI_GAP;
	g.rowCols = 0;
	g.rowIdx = 0;
}

static Rectangle NextRect(float height) {
	if (g.rowCols > 1) {
		if (g.rowIdx == 0) { g.rowY = g.y; g.rowH = 0.0f; }
		Rectangle r = { g.colX[g.rowIdx], g.rowY, g.colW[g.rowIdx], height };
		if (height > g.rowH) g.rowH = height;
		if (++g.rowIdx >= g.rowCols) {
			g.y = g.rowY + g.rowH + UI_GAP;
			g.rowCols = 0;
			g.rowIdx = 0;
		}
		return r;
	}
	Rectangle r = { g.x, g.y, g.w, height };
	g.y += height + UI_GAP;
	return r;
}

void UiRow(int columns) {
	FinishRow();
	if (columns < 1) columns = 1;
	if (columns > UI_MAX_COLS) columns = UI_MAX_COLS;

	float w = (g.w - UI_GAP_X * (columns - 1)) / columns;
	for (int i = 0; i < columns; i++) {
		g.colX[i] = g.x + i * (w + UI_GAP_X);
		g.colW[i] = w;
	}
	g.rowCols = columns;
	g.rowIdx = 0;
	g.rowY = g.y;
	g.rowH = 0.0f;
}

void UiSpacing(float pixels) {
	FinishRow();
	g.y += pixels;
}

//
// Panels
//
void UiPanelBegin(const char* id, float x, float y, float width, float maxHeight) {
	unsigned int pid = Hash(id, 0);
	PanelState* p = NULL;
	for (int i = 0; i < g.panelCount; i++) if (g.panels[i].id == pid) { p = &g.panels[i]; break; }
	if (!p) {
		p = &g.panels[g.panelCount < UI_MAX_PANELS ? g.panelCount++ : UI_MAX_PANELS - 1];
		memset(p, 0, sizeof(*p));
		p->id = pid;
	}

	float full = p->contentHeight;
	float visible = (maxHeight > 0.0f && full > maxHeight) ? maxHeight : full;
	p->scrollable = full > visible + 0.5f;
	float maxScroll = p->scrollable ? full - visible : 0.0f;

	Rectangle rect = { x, y, width, visible };
	if (p->scrollable && !g.modal && CheckCollisionPointRec(g.mouse, rect)) {
		p->scroll -= GetMouseWheelMove() * 48.0f;
	}
	p->scroll = Clampf(p->scroll, 0.0f, maxScroll);
	p->rect = rect;

	if (visible > 1.0f) {
		DrawRectangleRec(rect, uiTheme.panel);
		DrawRectangleLinesEx(rect, 1.0f, uiTheme.panelBorder);
	}
	if (g.frameRectCount < UI_MAX_PANELS) g.frameRects[g.frameRectCount++] = rect;

	g.panel = p;
	g.seed = pid;
	g.x = x + UI_PAD;
	g.w = width - 2.0f * UI_PAD;
	g.y = y + UI_PAD - p->scroll;
	g.rowCols = 0;
	g.rowIdx = 0;

	g.clipping = p->scrollable;
	if (g.clipping) {
		g.clip = rect;
		BeginScissorMode((int)x, (int)y, (int)width, (int)visible);
	}
}

float UiPanelEnd(void) {
	PanelState* p = g.panel;
	if (!p) return 0.0f;
	FinishRow();

	float contentBottom = g.y - UI_GAP + UI_PAD;
	p->contentHeight = contentBottom + p->scroll - p->rect.y;

	if (g.clipping) {
		EndScissorMode();
		g.clipping = false;

		float maxScroll = p->contentHeight - p->rect.height;
		float track = p->rect.height - 16.0f;
		float thumb = fmaxf(24.0f, track * p->rect.height / fmaxf(p->contentHeight, 1.0f));
		float t = maxScroll > 0.0f ? p->scroll / maxScroll : 0.0f;
		Rectangle bar = { p->rect.x + p->rect.width - 6.0f, p->rect.y + 8.0f + (track - thumb) * t, 3.0f, thumb };
		DrawRectangleRec(bar, uiTheme.textFaint);
	}

	g.panel = NULL;
	return p->rect.y + p->rect.height;
}

//
// Widgets
//
bool UiButtonEx(const char* label, UiButtonStyle style) {
	Rectangle r = NextRect(26.0f);
	unsigned int id = Id(label);
	bool hovered, held;
	bool clicked = ButtonBehavior(id, r, &hovered, &held);
	float h = Anim(id, hovered ? 1.0f : 0.0f, 16.0f);

	Color bg = held ? uiTheme.widgetActive : LerpColor(uiTheme.widget, uiTheme.widgetHover, h);
	Color fg = uiTheme.text;
	if (style == UI_BUTTON_ACCENT) { bg = uiTheme.accent; fg = BLACK; }

	DrawRectangleRec(r, bg);
	// Danger buttons get a brighter outline instead of a red fill
	DrawRectangleLinesEx(r, 1.0f, style == UI_BUTTON_DANGER ? uiTheme.textDim : uiTheme.panelBorder);
	TextCentered(UI_FONT_BODY, Display(label), r, fg);
	return clicked;
}

bool UiButton(const char* label) { return UiButtonEx(label, UI_BUTTON_NORMAL); }

static void DrawIcon(UiIcon icon, Vector2 c, Color color) {
	switch (icon) {
	case UI_ICON_PLAY:
		UiTriangle((Vector2) { c.x + 6.0f, c.y }, (Vector2) { c.x - 4.5f, c.y - 7.0f }, (Vector2) { c.x - 4.5f, c.y + 7.0f }, color);
		break;
	case UI_ICON_PAUSE:
		DrawRectangleRec((Rectangle) { c.x - 5.5f, c.y - 7.0f, 4.0f, 14.0f }, color);
		DrawRectangleRec((Rectangle) { c.x + 1.5f, c.y - 7.0f, 4.0f, 14.0f }, color);
		break;
	case UI_ICON_STEP:
		UiTriangle((Vector2) { c.x + 2.5f, c.y }, (Vector2) { c.x - 6.0f, c.y - 6.5f }, (Vector2) { c.x - 6.0f, c.y + 6.5f }, color);
		DrawRectangleRec((Rectangle) { c.x + 3.5f, c.y - 6.5f, 3.0f, 13.0f }, color);
		break;
	case UI_ICON_RESET: {
		DrawRing(c, 5.0f, 7.0f, 60.0f, 340.0f, 24, color);
		float a = 60.0f * DEG2RAD;
		Vector2 p = { c.x + cosf(a) * 6.0f, c.y + sinf(a) * 6.0f };
		Vector2 tangent = { sinf(a), -cosf(a) };     // Direction of decreasing angle
		Vector2 radial = { cosf(a), sinf(a) };
		UiTriangle((Vector2) { p.x + tangent.x * 5.0f, p.y + tangent.y * 5.0f },
			(Vector2) {
			p.x + radial.x * 4.0f - tangent.x, p.y + radial.y * 4.0f - tangent.y
		},
			(Vector2) {
			p.x - radial.x * 4.0f - tangent.x, p.y - radial.y * 4.0f - tangent.y
		}, color);
		break;
	}
	case UI_ICON_MINUS:
		DrawRectangleRec((Rectangle) { c.x - 6.0f, c.y - 1.0f, 12.0f, 2.0f }, color);
		break;
	case UI_ICON_PLUS:
		DrawRectangleRec((Rectangle) { c.x - 6.0f, c.y - 1.0f, 12.0f, 2.0f }, color);
		DrawRectangleRec((Rectangle) { c.x - 1.0f, c.y - 6.0f, 2.0f, 12.0f }, color);
		break;
	}
}

bool UiIconButton(const char* id, UiIcon icon, bool highlighted, const char* tooltip) {
	Rectangle r = NextRect(28.0f);
	unsigned int wid = Id(id);
	bool hovered, held;
	bool clicked = ButtonBehavior(wid, r, &hovered, &held);
	float h = Anim(wid, hovered ? 1.0f : 0.0f, 16.0f);

	Color bg = highlighted ? LerpColor(uiTheme.accent, WHITE, h)
		: (held ? uiTheme.widgetActive : LerpColor(uiTheme.widget, uiTheme.widgetHover, h));
	DrawRectangleRec(r, bg);
	DrawRectangleLinesEx(r, 1.0f, uiTheme.panelBorder);
	DrawIcon(icon, (Vector2) { r.x + r.width * 0.5f, r.y + r.height * 0.5f }, highlighted ? BLACK : uiTheme.text);
	Tooltip(wid, hovered, tooltip);
	return clicked;
}

bool UiToggle(const char* label, bool* value) {
	Rectangle r = NextRect(22.0f);
	bool hovered;
	bool clicked = ButtonBehavior(Id(label), r, &hovered, NULL);
	if (clicked) *value = !*value;

	UiText(UI_FONT_BODY, Display(label), r.x, r.y + 4.0f, hovered ? uiTheme.text : uiTheme.textDim);
	Rectangle box = { r.x + r.width - 14.0f, r.y + 4.0f, 14.0f, 14.0f };
	DrawRectangleLinesEx(box, 1.0f, hovered ? uiTheme.text : uiTheme.textDim);
	if (*value) DrawRectangleRec((Rectangle) { box.x + 3.0f, box.y + 3.0f, 8.0f, 8.0f }, uiTheme.accent);
	return clicked;
}

bool UiSliderFloat(const char* label, float* value, float min, float max, const char* format, bool logarithmic) {
	Rectangle r = NextRect(34.0f);
	unsigned int id = Id(label);
	bool hovered = Hover(id, r);
	bool changed = false;
	Rectangle track = { r.x + 2.0f, r.y + 25.0f, r.width - 4.0f, 4.0f };

	if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) g.active = id;
	if (g.active == id) {
		if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
			float t = Clampf((g.mouse.x - track.x) / track.width, 0.0f, 1.0f);
			float v = logarithmic ? min * powf(max / min, t) : min + (max - min) * t;
			if (v != *value) { *value = v; changed = true; }
		}
		else {
			g.active = 0;
		}
	}

	float t = logarithmic ? logf(*value / min) / logf(max / min) : (*value - min) / (max - min);
	t = Clampf(t, 0.0f, 1.0f);

	char text[48];
	snprintf(text, sizeof(text), format, *value);
	UiText(UI_FONT_BODY, Display(label), r.x, r.y + 2.0f, uiTheme.textDim);
	UiText(UI_FONT_BODY, text, r.x + r.width - UiTextWidth(UI_FONT_BODY, text), r.y + 2.0f, uiTheme.text);

	DrawRectangleRec(track, uiTheme.widgetHover);
	DrawRectangleRec((Rectangle) { track.x, track.y, track.width* t, track.height }, uiTheme.textDim);
	DrawRectangleRec((Rectangle) { track.x + track.width * t - 2.0f, track.y - 4.0f, 4.0f, 12.0f },
		(hovered || g.active == id) ? WHITE : uiTheme.accent);
	return changed;
}

bool UiSliderInt(const char* label, int* value, int min, int max) {
	float v = (float)*value;
	bool changed = UiSliderFloat(label, &v, (float)min, (float)max, "%.0f", false);
	if (changed) *value = (int)roundf(v);
	return changed;
}

bool UiSegmented(const char* id, const char** options, int count, int* selected) {
	Rectangle r = NextRect(24.0f);
	unsigned int base = Id(id);
	bool changed = false;
	DrawRectangleRec(r, uiTheme.widget);

	float sw = r.width / count;
	for (int i = 0; i < count; i++) {
		Rectangle s = { r.x + i * sw, r.y, sw, r.height };
		bool hovered;
		if (ButtonBehavior(HashInt(base, i), s, &hovered, NULL) && *selected != i) {
			*selected = i;
			changed = true;
		}
		if (i == *selected) DrawRectangleRec(s, uiTheme.accent);
		else if (hovered) DrawRectangleRec(s, uiTheme.widgetHover);
		TextCentered(UI_FONT_SMALL, options[i], s, i == *selected ? BLACK : uiTheme.textDim);
	}
	DrawRectangleLinesEx(r, 1.0f, uiTheme.panelBorder);
	return changed;
}

static bool ColorEquals(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

bool UiColorSwatches(const char* id, Color* value, const Color* palette, int count) {
	const float d = 20.0f, gap = 5.0f;
	int perRow = (int)((g.w + gap) / (d + gap));
	if (perRow < 1) perRow = 1;
	int rows = (count + perRow - 1) / perRow;
	Rectangle r = NextRect(rows * d + (rows - 1) * gap);
	unsigned int base = Id(id);
	bool changed = false;

	for (int i = 0; i < count; i++) {
		int col = i % perRow, row = i / perRow;
		Rectangle s = { r.x + col * (d + gap), r.y + row * (d + gap), d, d };
		bool hovered;
		if (ButtonBehavior(HashInt(base, i), s, &hovered, NULL)) {
			*value = palette[i];
			changed = true;
		}
		bool picked = ColorEquals(*value, palette[i]);
		float in = picked ? 4.0f : (hovered ? 1.0f : 2.0f);
		if (picked) DrawRectangleLinesEx(s, 1.0f, WHITE);
		DrawRectangleRec((Rectangle) { s.x + in, s.y + in, d - 2.0f * in, d - 2.0f * in }, palette[i]);
	}
	return changed;
}

bool UiSelectable(const char* label, const char* detail, Color dot, bool selected) {
	Rectangle r = NextRect(24.0f);
	bool hovered;
	bool clicked = ButtonBehavior(Id(label), r, &hovered, NULL);

	if (selected) DrawRectangleRec(r, uiTheme.accent);
	else if (hovered) DrawRectangleRec(r, uiTheme.widgetHover);

	DrawRectangle((int)r.x + 8, (int)r.y + 9, 6, 6, selected ? BLACK : dot);
	UiText(UI_FONT_BODY, Display(label), r.x + 24.0f, r.y + 5.0f, selected ? BLACK : uiTheme.text);
	if (detail) {
		float w = UiTextWidth(UI_FONT_SMALL, detail);
		UiText(UI_FONT_SMALL, detail, r.x + r.width - 8.0f - w, r.y + 5.5f, selected ? BLACK : uiTheme.textDim);
	}
	return clicked;
}

void UiLabel(const char* text, UiFontStyle style, Color color) {
	Rectangle r = NextRect(g.size[style] + 2.0f);
	UiText(style, text, r.x, r.y, color);
}

void UiLabelWrapped(const char* text, UiFontStyle style, Color color) {
	enum { MAX_LINES = 8, LINE_LEN = 256 };
	char lines[MAX_LINES][LINE_LEN];
	char current[LINE_LEN] = "";
	char candidate[LINE_LEN];
	int count = 0;
	const char* p = text;

	while (*p && count < MAX_LINES - 1) {
		while (*p == ' ') p++;
		const char* word = p;
		while (*p && *p != ' ') p++;
		int len = (int)(p - word);
		if (len == 0) break;

		if (current[0]) snprintf(candidate, sizeof(candidate), "%s %.*s", current, len, word);
		else snprintf(candidate, sizeof(candidate), "%.*s", len, word);

		if (current[0] && UiTextWidth(style, candidate) > g.w) {
			snprintf(lines[count++], LINE_LEN, "%s", current);
			snprintf(current, sizeof(current), "%.*s", len, word);
		}
		else {
			snprintf(current, sizeof(current), "%s", candidate);
		}
	}
	if (current[0]) snprintf(lines[count++], LINE_LEN, "%s", current);
	if (count == 0) return;

	float lineH = g.size[style] + 3.0f;
	Rectangle r = NextRect(count * lineH - 3.0f);
	for (int i = 0; i < count; i++) UiText(style, lines[i], r.x, r.y + i * lineH, color);
}

void UiKeyValue(const char* key, const char* value, Color valueColor) {
	Rectangle r = NextRect(16.0f);
	UiText(UI_FONT_BODY, key, r.x, r.y, uiTheme.textDim);
	UiText(UI_FONT_BODY, value, r.x + r.width - UiTextWidth(UI_FONT_BODY, value), r.y, valueColor);
}

void UiSeparator(void) {
	FinishRow();
	Rectangle r = NextRect(1.0f);
	DrawRectangleRec(r, uiTheme.panelBorder);
}

void UiTitleBlock(const char* title, const char* subtitle, Color dot) {
	(void)dot;
	Rectangle r = NextRect(34.0f);
	UiText(UI_FONT_TITLE, title, r.x, r.y, uiTheme.text);
	if (subtitle) UiText(UI_FONT_SMALL, subtitle, r.x, r.y + 19.0f, uiTheme.textDim);
}