#include "ui/ui.h"

#include "ui/sound.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

namespace ui {
namespace {
struct State {
    Theme theme;
    bool inputEnabled = true;
    bool wantHand = false;
    Vector2 pressPos{-1, -1};
    std::map<int, Font> regular, bold, display;
    bool animate = true;
    struct Tween { float value; unsigned lastDraw; };
    unsigned frame = 0;
    using Key = std::tuple<int, int, std::string>;
    std::map<Key, Tween> tweens;
    Font symbols{};
    std::vector<int> codepoints;
    std::string toastText;
    double toastUntil = 0;
};
State& S() {
    static State s;
    return s;
}

const char* RegularPath = "C:/Windows/Fonts/segoeui.ttf";
const char* BoldPath = "C:/Windows/Fonts/seguisb.ttf";

float dpiScale() {
    const float k = GetWindowScaleDPI().x;
    return k > 0.5f ? k : 1.0f;
}

Font& fontFor(float size, bool bold, bool display = false) {
    State& s = S();
    const int px = std::max(8, (int)std::lround(size * dpiScale()));
    auto& cache = display ? s.display : bold ? s.bold : s.regular;
    auto it = cache.find(px);
    if (it != cache.end()) return it->second;

    Font f{};
    const char* path = display && FileExists("C:/Windows/Fonts/georgia.ttf") ? "C:/Windows/Fonts/georgia.ttf"
                                                                           : bold ? BoldPath : RegularPath;
    if (FileExists(path)) {
        f = LoadFontEx(path, px, s.codepoints.data(), (int)s.codepoints.size());
        SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    } else {
        f = GetFontDefault();
    }
    return cache.emplace(px, f).first->second;
}

}

void init() {
    State& s = S();
    int icons[] = {0xe823, 0xe80f, 0xe734, 0xe7be, 0xe8f1, 0xe7c1, 0xe7b3, 0xe9d9, 0xe713, 0xe7e8,
                   0xe790, 0xe80a, 0xe7fc, 0xe767, 0xe946};
    if (FileExists("C:/Windows/Fonts/segmdl2.ttf")) {
        s.symbols = LoadFontEx("C:/Windows/Fonts/segmdl2.ttf", 48, icons, int(std::size(icons)));
        SetTextureFilter(s.symbols.texture, TEXTURE_FILTER_BILINEAR);
    }
    for (int c = 32; c < 127; ++c) s.codepoints.push_back(c);
    for (int c = 0x400; c < 0x460; ++c) s.codepoints.push_back(c);
    for (int c : {0xA0, 0xAB, 0xBB, 0xB0, 0xB1, 0xB7, 0xD7, 0x2013, 0x2014, 0x2026, 0x2116, 0x2190, 0x2192,
                  0x2191, 0x2193, 0x2212, 0x221E, 0x2022, 0x2713, 0x2715, 0x2039, 0x203A, 0x2190})
        s.codepoints.push_back(c);
}

void shutdown() {
    State& s = S();
    if (s.symbols.texture.id) UnloadFont(s.symbols);
    for (auto* cache : {&s.regular, &s.bold, &s.display})
        for (auto& [px, f] : *cache)
            if (f.texture.id != GetFontDefault().texture.id) UnloadFont(f);
    s.display.clear();
    s.tweens.clear();
    s.regular.clear();
    s.bold.clear();
}

void setTheme(const Theme& t) { S().theme = t; }
const Theme& theme() { return S().theme; }

void setMotion(bool enabled) {
    S().animate = enabled;
    if (!enabled) S().tweens.clear();
}
bool motion() { return S().animate; }

float approach(Rectangle r, const std::string& id, float target, float speed) {
    State& s = S();
    if (!s.animate) return target;
    auto& tw = s.tweens.try_emplace(State::Key{int(r.x), int(r.y), id}, State::Tween{target, s.frame}).first->second;
    if (tw.lastDraw != s.frame) {
        tw.value += (target - tw.value) * (1 - std::exp(-speed * std::clamp(GetFrameTime(), 0.0f, 0.1f)));
        if (std::abs(tw.value - target) < 0.002f) tw.value = target;
        tw.lastDraw = s.frame;
    }
    return tw.value;
}

void backdrop() {
    const Theme& t = theme();
    const float w = screenW(), h = screenH();
    const Color sky = mix(t.bg, t.good, t.id == "wood" ? 0.033f : 0.065f);
    DrawRectangleGradientEx({0, 0, w, h}, sky, t.bg, t.bg, mix(t.bg, t.accent, 0.035f));
}

void heading(const std::string& str, Vector2 pos, float size, Color ink) {
    const float k = dpiScale();
    DrawTextEx(fontFor(size, true, true), str.c_str(), {std::round(pos.x*k)/k, std::round(pos.y*k)/k},
               std::round(size*k)/k, 0, ink);
}

std::string fitLabel(std::string str, float width, float size, bool bold) {
    if (measure(str, size, bold).x <= width) return str;
    while (!str.empty()) {
        size_t cut = str.size() - 1;
        while (cut && (static_cast<unsigned char>(str[cut]) & 0xc0) == 0x80) --cut;
        str.resize(cut);
        if (measure(str + "…", size, bold).x <= width) return str + "…";
    }
    return {};
}

void beginFrame() {
    State& s = S();
    ++s.frame;
    s.wantHand = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) s.pressPos = mouse();
}

void endFrame() {
    State& s = S();
    std::erase_if(s.tweens, [&](const auto& pair) { return pair.second.lastDraw != s.frame; });
    if (!IsWindowHidden()) SetMouseCursor(S().wantHand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
}

void setInputEnabled(bool on) { S().inputEnabled = on; }
bool inputEnabled() { return S().inputEnabled; }
void setHandCursor() { S().wantHand = true; }

float scale() { return dpiScale(); }
float screenW() { return GetScreenWidth() / dpiScale(); }
float screenH() { return GetScreenHeight() / dpiScale(); }
Vector2 mouse() {
    if (IsWindowHidden()) return {-100, -100};
    const Vector2 m = GetMousePosition();
    return {m.x / dpiScale(), m.y / dpiScale()};
}

void beginScaled() {
    Camera2D cam{};
    cam.zoom = dpiScale();
    BeginMode2D(cam);
}
void endScaled() { EndMode2D(); }

void beginClip(Rectangle r) {
    const float k = dpiScale();
    BeginScissorMode(int(r.x * k), int(r.y * k), int(r.width * k), int(r.height * k));
}
void endClip() { EndScissorMode(); }

void text(const std::string& str, Vector2 pos, float size, Color c, bool bold) {
    Font& f = fontFor(size, bold);
    const float k = dpiScale();
    DrawTextEx(f, str.c_str(), {std::round(pos.x * k) / k, std::round(pos.y * k) / k}, std::round(size * k) / k, 0, c);
}

Vector2 measure(const std::string& str, float size, bool bold) {
    Font& f = fontFor(size, bold);
    return MeasureTextEx(f, str.c_str(), std::round(size * dpiScale()) / dpiScale(), 0);
}

void textCentered(const std::string& str, Rectangle r, float size, Color c, bool bold) {
    const Vector2 m = measure(str, size, bold);
    text(str, {r.x + (r.width - m.x) / 2, r.y + (r.height - m.y) / 2}, size, c, bold);
}

void symbol(int code, Vector2 center, Color color) {
    const Font& f = S().symbols;
    if (!f.texture.id) return;
    const Rectangle src = GetGlyphAtlasRec(f, code);
    DrawTexturePro(f.texture, src, {center.x - 10, center.y - 10, 20, 20}, {}, 0, color);
}

float textWrapped(const std::string& str, Rectangle r, float size, Color c, bool bold, float lineGap) {
    const float lineH = size * lineGap;
    float y = r.y;
    std::string line, word;
    auto flush = [&] {
        if (!line.empty()) text(line, {r.x, y}, size, c, bold);
        y += lineH;
        line.clear();
    };
    auto addWord = [&] {
        if (word.empty()) return;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(candidate, size, bold).x > r.width) {
            flush();
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (char ch : str) {
        if (ch == ' ') addWord();
        else if (ch == '\n') addWord(), flush();
        else word += ch;
    }
    addWord();
    if (!line.empty()) flush();
    return y - r.y;
}

void drawProgressBar(Rectangle r, float k, Color fill) {
    roundRect(r, r.height / 2, mix(theme().bg, theme().text, 0.08f));
    if (k > 0) roundRect({r.x, r.y, std::max(r.height, r.width * k), r.height}, r.height / 2, fill);
}

void roundRect(Rectangle r, float radius, Color c) {
    const float m = std::min(r.width, r.height);
    if (m <= 0) return;
    DrawRectangleRounded(r, std::min(1.0f, 2 * radius / m), 8, c);
}

void roundRectLines(Rectangle r, float radius, float thick, Color c) {
    const float m = std::min(r.width, r.height);
    if (m <= 0) return;
    DrawRectangleRoundedLinesEx(r, std::min(1.0f, 2 * radius / m), 8, thick, c);
}

void card(Rectangle r, float radius) {
    const Theme& t = theme();
    roundRect({r.x, r.y + 3, r.width, r.height}, radius, fade(BLACK, t.id == "wood" ? 0.035f : 0.11f));
    roundRect(r, radius, t.panel);
    roundRectLines(r, radius, 1, fade(t.border, 0.64f));
}

bool hovered(Rectangle r) {
    return S().inputEnabled && CheckCollisionPointRec(mouse(), r);
}

static bool rawClicked(Rectangle r) {
    return hovered(r) && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(S().pressPos, r);
}

bool clicked(Rectangle r) {
    if (!rawClicked(r)) return false;
    sound::play(sound::Id::Click);
    return true;
}

bool button(Rectangle r, const std::string& label, Style style, bool enabled, float fontSize) {
    const Theme& t = theme();
    const bool hot = enabled && hovered(r);
    const bool down = hot && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const float h = approach(r, label, hot ? 1.0f : 0.0f);
    const float press = approach(r, "press:" + label, down ? 1.0f : 0.0f, 32);
    const bool primary = style == Style::Primary;
    const bool ghost = style == Style::Ghost;
    Color bg = primary ? t.accent : t.panel2;
    Color fg = primary ? t.accentText : t.text;
    bg = mix(bg, primary ? t.accentText : t.accent, 0.085f * h);
    bg = mix(bg, BLACK, 0.10f * press);
    if (ghost) bg = fade(bg, h);
    if (!enabled) {
        bg = fade(bg, 0.45f);
        fg = t.sub;
    }
    const float radius = std::min(r.height * 0.25f, 11.0f);
    Rectangle paint = r;
    paint.y += press * 1.4f - h * 0.9f;
    if (enabled && primary)
        roundRect({r.x, r.y + 2.5f, r.width, r.height}, radius, fade(t.accent, 0.20f + 0.16f*h));
    if (bg.a) roundRect(paint, radius, bg);
    if (!ghost && !primary && enabled)
        roundRectLines(paint, radius, 1, mix(t.border, t.accent, h * 0.65f));
    if (enabled && primary)
        roundRectLines(paint, radius, 1, fade(WHITE, 0.12f + h * 0.18f));
    textCentered(fitLabel(label, r.width - 10, fontSize, primary), paint, fontSize, fg, primary);
    if (hot) setHandCursor();
    return enabled && clicked(r);
}

bool chip(Rectangle r, const std::string& label, bool selected, bool enabled, float fontSize) {
    const Theme& t = theme();
    const bool hot = enabled && hovered(r);
    const float h = approach(r, label, selected ? 1.0f : hot ? 0.33f : 0.0f);
    roundRect(r, 10, mix(t.panel2, t.accent, 0.15f * h));
    roundRectLines(r, 10, 1, mix(t.border, t.accent, h));
    const Color ink = enabled ? selected ? t.accent : t.text : t.sub;
    if (measure(label, fontSize, selected).x > r.width - 8) fontSize = std::max(12.0f, fontSize - 1);
    textCentered(fitLabel(label, r.width - 8, fontSize, selected), r, fontSize, ink, selected);
    if (hot) setHandCursor();
    return enabled && clicked(r);
}

bool toggle(Rectangle r, const std::string& label, bool& value) {
    const Theme& t = theme();
    const bool hot = hovered(r);
    const float amount = approach(r, "sw:" + label, value ? 1.0f : 0.0f, 21);
    const float light = approach(r, label, hot ? 1.0f : 0.0f);
    roundRect(r, 10, fade(t.panel2, light * 0.65f));
    if (hot) setHandCursor();
    text(fitLabel(label, r.width - 72, 17), {r.x + 12, r.y + (r.height - 20) / 2}, 17, t.text);
    const Rectangle sw{r.x + r.width - 56, r.y + (r.height - 26) / 2, 44, 26};
    roundRect(sw, 13, mix(t.border, t.accent, amount));
    DrawCircleV({sw.x + 13 + 18*amount, sw.y + 13}, 9, mix(t.text, t.accentText, amount));
    if (rawClicked(r)) {
        value = !value;
        sound::play(sound::Id::Toggle);
        return true;
    }
    return false;
}

bool slider(Rectangle r, float& value) {
    const Theme& t = theme();
    const float cy = r.y + r.height / 2;
    roundRect({r.x, cy - 3, r.width, 6}, 3, t.panel2);
    roundRect({r.x, cy - 3, r.width * value, 6}, 3, t.accent);
    DrawCircleV({r.x + r.width * value, cy}, 9, t.accentText);
    DrawCircleLinesV({r.x + r.width * value, cy}, 9, t.accent);
    if (hovered({r.x - 10, r.y, r.width + 20, r.height})) setHandCursor();
    if (S().inputEnabled && IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(S().pressPos, {r.x - 10, r.y, r.width + 20, r.height})) {
        const float v = std::clamp((mouse().x - r.x) / r.width, 0.0f, 1.0f);
        if (v != value) {
            value = v;
            return true;
        }
    }
    return false;
}

void badge(Vector2 pos, const std::string& label, Color bg, Color fg, float size) {
    const Vector2 m = measure(label, size, true);
    const Rectangle r{pos.x, pos.y, m.x + 14, m.y + 6};
    roundRect(r, 6, bg);
    textCentered(label, r, size, fg, true);
}

void streakFlame(Vector2 topRight, int days, float size) {
    const std::string n = std::to_string(days);
    const float x = topRight.x - measure(n, size, true).x;
    text(n, {x, topRight.y}, size, days ? theme().text : theme().sub, true);
    auto drop = [](Vector2 tip, float h, Color c) {
        const Vector2 o{tip.x, tip.y + h * 0.68f};
        const float r = h * 0.32f;
        DrawCircleV(o, r, c);
        DrawTriangle(tip, {o.x - r, o.y}, {o.x + r, o.y}, c);
    };
    const float h = size * 1.25f;
    const Vector2 tip{x - h * 0.5f, topRight.y + size * 0.55f - h * 0.5f};
    drop(tip, h, days ? Color{255, 122, 26, 255} : mix(theme().sub, theme().bg, 0.4f));
    if (days) drop({tip.x, tip.y + h * 0.38f}, h * 0.6f, Color{255, 210, 63, 255});
}

void toast(const std::string& message) {
    S().toastText = message;
    S().toastUntil = GetTime() + 2.8;
}

void drawToast() {
    State& s = S();
    if (s.toastText.empty() || GetTime() > s.toastUntil) return;
    const float left = float(s.toastUntil - GetTime());
    const float alpha = !motion() ? 1.0f : std::clamp(std::min(left / 0.28f, (2.8f - left) / 0.18f), 0.0f, 1.0f);
    const Vector2 m = measure(s.toastText, 17);
    const Rectangle r{(screenW() - m.x) / 2 - 20, screenH() - 80.0f + 12*(1-alpha)*(1-alpha), m.x + 40, 44};
    roundRect(r, 10, fade(s.theme.panel2, alpha));
    roundRectLines(r, 10, 1, fade(s.theme.accent, alpha));
    textCentered(s.toastText, r, 17, fade(s.theme.text, alpha));
}

}
