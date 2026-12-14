#pragma once
#include "ui/theme.h"

#include <raylib.h>

#include <string>

namespace ui {
enum class Style { Primary, Secondary, Ghost };

void init();
void shutdown();

void setTheme(const Theme& t);
const Theme& theme();

float scale();
float screenW();
float screenH();
Vector2 mouse();
void beginScaled();
void endScaled();
void drawProgressBar(Rectangle r, float k, Color fill);
void beginClip(Rectangle r);
void endClip();

void setMotion(bool enabled);
bool motion();
// A stateful spring owned by its control, with invisible controls retired every frame.
float approach(Rectangle bounds, const std::string& id, float target, float speed = 16);
void backdrop();
void heading(const std::string& str, Vector2 pos, float size, Color ink);
std::string fitLabel(std::string str, float width, float size, bool bold = false);
void beginFrame();
void endFrame();

void setInputEnabled(bool on);
bool inputEnabled();

void text(const std::string& s, Vector2 pos, float size, Color c, bool bold = false);
Vector2 measure(const std::string& s, float size, bool bold = false);
void textCentered(const std::string& s, Rectangle r, float size, Color c, bool bold = false);
void symbol(int code, Vector2 center, Color color);
float textWrapped(const std::string& s, Rectangle r, float size, Color c, bool bold = false, float lineGap = 1.35f);

void roundRect(Rectangle r, float radius, Color c);
void roundRectLines(Rectangle r, float radius, float thick, Color c);
void card(Rectangle r, float radius = 12);

bool hovered(Rectangle r);
bool clicked(Rectangle r);
void setHandCursor();

bool button(Rectangle r, const std::string& label, Style style = Style::Secondary, bool enabled = true,
            float fontSize = 17);
bool chip(Rectangle r, const std::string& label, bool selected, bool enabled = true, float fontSize = 16);
bool toggle(Rectangle r, const std::string& label, bool& value);
bool slider(Rectangle r, float& value);
void badge(Vector2 pos, const std::string& label, Color bg, Color fg, float size = 13);
void streakFlame(Vector2 topRight, int days, float size);

void toast(const std::string& message);
void drawToast();

}
