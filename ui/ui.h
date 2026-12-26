#pragma once
#include <raylib.h>
#include <stdbool.h>

typedef enum {
	UI_FONT_SMALL,
	UI_FONT_BODY,
	UI_FONT_BOLD,
	UI_FONT_HEADER,
	UI_FONT_TITLE,
	UI_FONT_COUNT
} UiFontStyle;

typedef enum {
	UI_ICON_PLAY,
	UI_ICON_PAUSE,
	UI_ICON_STEP,
	UI_ICON_RESET,
	UI_ICON_MINUS,
	UI_ICON_PLUS
} UiIcon;

typedef enum {
	UI_BUTTON_NORMAL,
	UI_BUTTON_ACCENT,
	UI_BUTTON_DANGER
} UiButtonStyle;

typedef struct {
	Color panel;
	Color panelBorder;
	Color text;
	Color textDim;
	Color textFaint;
	Color accent;
	Color widget;
	Color widgetHover;
	Color widgetActive;
	Color danger;
	Color success;
	Color warning;
} UiTheme;

extern UiTheme uiTheme;

#define UI_DOT    "\xC2\xB7"
#define UI_TIMES  "\xC3\x97"
#define UI_DASH   "\xE2\x80\x94"
#define UI_ARROW  "\xE2\x86\x92"

void  UiInit(void);
void  UiShutdown(void);
void  UiBeginFrame(void);
void  UiEndFrame(void);

// True while the pointer is over the interface (or a widget is being dragged)
bool  UiWantsMouse(void);
// Blocks widget interaction (e.g. while dragging in the 3D view)
void  UiSetBlocked(bool blocked);
// A modal overlay is open
void  UiSetModal(bool modal);

// Text
float UiFontSize(UiFontStyle style);
void  UiText(UiFontStyle style, const char* text, float x, float y, Color color);
float UiTextWidth(UiFontStyle style, const char* text);

// Panels (auto-sized to their content; scroll when taller than maxHeight)
void  UiPanelBegin(const char* id, float x, float y, float width, float maxHeight);
float UiPanelEnd(void);   // Returns the bottom edge of the panel

// Layout
void  UiRow(int columns);
void  UiSpacing(float pixels);

// Widgets
bool  UiButton(const char* label);
bool  UiButtonEx(const char* label, UiButtonStyle style);
bool  UiIconButton(const char* id, UiIcon icon, bool highlighted, const char* tooltip);
bool  UiToggle(const char* label, bool* value);
bool  UiSliderFloat(const char* label, float* value, float min, float max, const char* format, bool logarithmic);
bool  UiSliderInt(const char* label, int* value, int min, int max);
bool  UiSegmented(const char* id, const char** options, int count, int* selected);
bool  UiColorSwatches(const char* id, Color* value, const Color* palette, int count);
bool  UiSelectable(const char* label, const char* detail, Color dot, bool selected);
void  UiLabel(const char* text, UiFontStyle style, Color color);
void  UiLabelWrapped(const char* text, UiFontStyle style, Color color);
void  UiKeyValue(const char* key, const char* value, Color valueColor);
void  UiSeparator(void);
void  UiTitleBlock(const char* title, const char* subtitle, Color dot);

// Drawing helpers shared with the HUD
void  UiRoundRect(Rectangle r, float radius, Color color);
void  UiRoundRectLines(Rectangle r, float radius, float thickness, Color color);