#include "ui/app.h"

#include "ui/fx.h"
#include "ui/ui.h"

#include <raylib.h>

#include <algorithm>

namespace ui {
namespace {
constexpr float M = 24;

void checkMark(Vector2 c, float r, ::Color col) {
    DrawLineEx({c.x - r * 0.45f, c.y}, {c.x - r * 0.1f, c.y + r * 0.35f}, 3, col);
    DrawLineEx({c.x - r * 0.1f, c.y + r * 0.35f}, {c.x + r * 0.5f, c.y - r * 0.35f}, 3, col);
}
}

std::vector<storage::PlanItem>& App::todayPlan() {
    const int day = storage::Profile::today();
    if (planDay_ == day) return plan_;
    planDay_ = day;
    plan_ = profile_.plan(day);
    if (!plan_.empty()) return plan_;
    storage::PlanInput in;
    const auto& themes = training::pickerThemes();
    const auto weak = storage::weakThemes(profile_.srsItems(day, false, ""), themes);
    in.theme = weak.empty() ? themes[size_t(day) % themes.size()] : weak[0].first;
    in.themeName = training::themeName(in.theme);
    in.weakTheme = analysis::weakestTheme(weaknessReport());
    in.weakThemeName = training::themeName(in.weakTheme);
    for (const auto& sec : lessons_)
        for (const auto& l : sec.lessons)
            if (in.lesson.empty() && !lessonsDone_.count(l.id)) in.lesson = l.id, in.lessonTitle = l.title;
    const auto& egs = training::endgames();
    const training::Endgame* eg = nullptr;
    for (const auto& e : egs)
        if (!eg && !egDone_.count(e.id)) eg = &e;
    if (!eg && !egs.empty()) eg = &egs[size_t(day) % egs.size()];
    if (eg) in.endgame = eg->id, in.endgameTitle = eg->title;
    plan_ = storage::buildPlan(in);
    if (profile_.isOpen()) profile_.setPlan(day, plan_);
    return plan_;
}

void App::progress(const std::string& kind, const std::string& arg) {
    if (!profile_.isOpen()) return;
    const int day = storage::Profile::today();
    profile_.markActivity(day);
    auto& plan = todayPlan();
    const bool wasDone = storage::planComplete(plan);
    const auto before = plan;
    if (storage::advancePlan(plan, kind, arg)) {
        profile_.setPlan(day, plan);
        if (!wasDone && storage::planComplete(plan)) {
            profile_.bump("plans_done");
            toast("План дня выполнен! Серия: " + std::to_string(profile_.streak().current) + " дн.");
        } else {
            for (size_t i = 0; i < plan.size(); ++i)
                if (plan[i].complete() && !before[i].complete()) toast("План дня: «" + plan[i].title + "» — готово");
        }
    }
    checkAchievements();
}

void App::checkAchievements() {
    storage::AchievementStats s;
    s.wins = profile_.stats().wins;
    s.rating = profile_.rating();
    s.calibrated = profile_.calibrated();
    s.puzzlesSolved = profile_.counter("puzzles_solved");
    s.puzzleRating = profile_.puzzleRating();
    s.stormBest = profile_.stormBest();
    s.lessonsDone = int(lessonsDone_.size());
    s.lessonsTotal = int(lessonCount());
    s.endgamesDone = int(egDone_.size());
    s.endgamesTotal = int(training::endgames().size());
    s.bestStreak = profile_.streak().best;
    s.plansDone = profile_.counter("plans_done");
    const int day = storage::Profile::today();
    for (const auto& id : storage::earnedAchievements(s))
        if (profile_.unlock(id, day))
            for (const auto& a : storage::achievements())
                if (id == a.id) {
                    if (!settings_.animate) toast(std::string("Новое достижение: «") + a.title + "»");
                    fx::celebrate(fx::Kind::Achievement, {screenW() / 2, 150}, a.title);
                }
}

void App::openLastReview(Screen returnTo) {
    const auto last = profile_.recentGames(1);
    std::string err;
    const auto games = last.empty() ? std::vector<chess::Game>{} : chess::parsePGN(last[0].pgn, &err);
    if (!games.empty() && !games[0].moves.empty()) {
        openReview(games[0], last[0].color == "w" ? 0 : 1, returnTo);
        return;
    }
    review_ = Review{};
    reviewReturn_ = returnTo;
    screen_ = Screen::Analysis;
}

void App::startPlanItem(const storage::PlanItem& item) {
    if (item.kind == "puzzles") {
        puzzleTheme_ = item.arg;
        openPuzzles(PuzzleMode::Theme);
    }
    if (item.kind == "lesson")
        for (size_t s = 0; s < lessons_.size(); ++s)
            for (size_t i = 0; i < lessons_[s].lessons.size(); ++i)
                if (lessons_[s].lessons[i].id == item.arg) openLesson(int(s), int(i));
    if (item.kind == "endgame")
        for (size_t i = 0; i < training::endgames().size(); ++i)
            if (training::endgames()[i].id == item.arg) openEndgame(int(i));
    if (item.kind == "opening") reviewOpenings();
    if (item.kind == "rated") openRated();
    if (item.kind == "review") openLastReview(Screen::Plan);
}

void App::drawMenuPlan(Rectangle r) {
    const Theme& t = theme();
    const auto& plan = todayPlan();
    const int count = int(plan.size());
    if (!count) return;
    const int done = int(std::count_if(plan.begin(), plan.end(), [](const auto& item) { return item.complete(); }));
    card(r, 16);
    r = {r.x+14, r.y+12, r.width-28, r.height-24};
    const Rectangle header{r.x, r.y, r.width, 40};
    heading("План дня", {r.x, r.y}, 25, hovered(header) ? t.accent : t.text);
    streakFlame({r.x + r.width, r.y + 4}, storage::liveStreak(profile_.streak(), storage::Profile::today()), 22);
    if (hovered(header)) setHandCursor();
    if (clicked(header)) screen_ = Screen::Plan;
    const float segment = (r.width + 5) / count;
    for (int i = 0; i < count; ++i) {
        const auto& it = plan[i];
        const Rectangle bar{r.x + i * segment, r.y + 42, segment - 5, 5};
        roundRect(bar, 2, t.border);
        const float k = approach(bar, it.kind, std::clamp(float(it.done) / std::max(1, it.target), 0.0f, 1.0f), 12);
        if (k > 0) roundRect({bar.x,bar.y,std::max(4.0f,bar.width*k),bar.height},2,it.complete() ? t.good : t.accent);
    }
    const float listH = r.height - 98;
    const int rows = std::clamp(int(listH / 38), 1, count);
    const float rowH = std::min(62.0f, listH / rows);
    int start = 0;
    while (start + rows < count && plan[start].complete()) ++start;
    for (int i = start; i < start + rows; ++i) {
        const auto& item = plan[i];
        const Rectangle row{r.x, r.y + 54 + (i - start) * rowH, r.width, rowH};
        const bool locked = item.needsPrev && i > 0 && !plan[i - 1].complete();
        const bool hot = !locked && hovered(row);
        const float cy = row.y + rowH / 2;
        const float focus = approach(row, "plan:" + item.kind, hot ? 1.0f : 0.0f);
        if (hot) setHandCursor();
        if (focus > 0) roundRect(row, 8, fade(t.panel2,focus));
        const Vector2 c{row.x + 12, cy};
        if (item.complete()) {
            DrawCircleV(c, 9, t.good);
            checkMark(c, 9, t.bg);
        } else if (locked) {
            DrawRing({c.x, cy-1},3,5,180,360,18,t.sub);
            roundRect({c.x-6,cy-1,12,9},2,t.sub);
        } else {
            DrawRing(c,7,9,0,360,32,mix(t.sub,t.accent,focus));
            if (item.done > 0) DrawRing(c,6,9,-90,-90+360.0f*item.done/std::max(1,item.target),32,t.accent);
        }
        const std::string time = std::to_string(item.minutes) + " мин";
        const float xTime = row.x + row.width - measure(time,15).x - 3;
        const float f = row.width < 286 ? 15.0f : 16.0f;
        const float room = xTime - row.x - 39;
        const std::string title = fitLabel(item.title, room, f);
        text(title, {row.x + 30 + focus*2, cy - 10}, f, item.complete() || locked ? t.sub : t.text);
        text(time, {xTime, cy - 9}, 15, t.sub);
        if (hot && clicked(row)) {
            if (item.complete()) screen_ = Screen::Plan;
            else startPlanItem(item);
            return;
        }
    }
    const Rectangle footer{r.x, r.y + 54 + rows * rowH, r.width, 44};
    if (hovered(footer)) setHandCursor();
    text("Весь план  ›", {r.x, footer.y + 10}, 17, hovered(footer) ? t.text : t.accent, true);
    const std::string score = std::to_string(done) + " из " + std::to_string(count);
    text(score, {r.x + r.width - measure(score, 16).x, footer.y + 11}, 16, t.sub);
    if (clicked(footer)) screen_ = Screen::Plan;
}

void App::drawPlan() {
    const Theme& t = theme();
    const float W = (float)screenW(), H = (float)screenH();
    if (button({M + 8, M + 4, 120, 42}, "‹ Назад", Style::Ghost) || (inputEnabled() && IsKeyPressed(KEY_ESCAPE)))
        screen_ = Screen::Menu;
    const auto plan = todayPlan();
    const float w = std::min(900.0f, W - 2 * M - 32), left = std::floor((W - w) / 2);
    float y = M + 60;
    heading("План дня", {left, y}, 32, t.text);
    text("Около " + std::to_string(storage::planMinutes(plan)) + " мин   ·   Выполненные задания отмечаются автоматически",
         {left, y + 44}, 16, t.sub);
    const int streak = storage::liveStreak(profile_.streak(), storage::Profile::today());
    streakFlame({left + w, y + 4}, streak, 24);

    y += 90;
    const float rowH = std::min(88.0f, (H - y - M - 90) / std::max<float>(1, float(plan.size())) - 10);
    bool firstOpen = true;
    for (size_t i = 0; i < plan.size(); ++i) {
        const storage::PlanItem& it = plan[i];
        const Rectangle r{left, y, w, rowH};
        card(r);
        const float k = approach(r, it.kind, hovered(r) ? 1.0f : 0.0f);
        if (k > 0) roundRectLines(r, 12, 1, fade(t.accent,0.65f*k));
        const Vector2 c{r.x + 36, r.y + rowH / 2};
        if (it.complete()) {
            DrawCircleV(c, 16, t.good);
            checkMark(c, 16, t.bg);
        } else {
            DrawRing(c, 14, 16, 0, 360, 40, t.border);
            if (it.done>0) DrawRing(c, 13, 16, -90, -90+360.0f*it.done/std::max(1,it.target), 40, t.accent);
            textCentered(std::to_string(i+1),{c.x-14,c.y-14,28,28},15,t.sub,true);
        }
        text(fitLabel(it.title,w-250,20,true), {r.x + 68, r.y + rowH / 2 - 24}, 20, it.complete() ? t.sub : t.text, true);
        const std::string sub = it.target > 1 ? std::to_string(std::min(it.done, it.target)) + " из " +
                                                    std::to_string(it.target) + " · около " + std::to_string(it.minutes) + " мин"
                                              : "Около " + std::to_string(it.minutes) + " мин";
        text(sub, {r.x + 68, r.y + rowH / 2 + 4}, 15, t.sub);
        const Rectangle br{r.x + w - 170, r.y + (rowH - 42) / 2, 150, 42};
        const bool locked = it.needsPrev && i > 0 && !plan[i - 1].complete();
        if (it.complete()) {
            textCentered("Готово", br, 17, t.good, true);
        } else if (button(br, locked ? "После партии" : "Начать", firstOpen ? Style::Primary : Style::Secondary, !locked)) {
            startPlanItem(it);
        }
        if (!it.complete()) firstOpen = false;
        y += rowH + 10;
    }
    if (storage::planComplete(plan)) {
        const Rectangle r{left, y + 6, w, 64};
        roundRect(r, 12, fade(t.good, 0.15f));
        textCentered("План на сегодня выполнен! Завтра будет новый.", r, 19, t.good, true);
    }
}

void App::drawProfileAchievements(float top) {
    const Theme& t = theme();
    const float W = (float)screenW(), x0 = M + 16, inner = W - 2 * x0;
    const auto& all = storage::achievements();
    int got = 0;
    for (const auto& a : all) got += !profile_.value(std::string("ach:") + a.id).empty();
    text("Открыто " + std::to_string(got) + " из " + std::to_string(all.size()), {x0, top}, 17, t.sub);
    const int cols = std::max(1, int(inner / 300));
    const float gap = 12, cw = (inner - (cols - 1) * gap) / cols, ch = 84;
    for (size_t i = 0; i < all.size(); ++i) {
        const bool on = !profile_.value(std::string("ach:") + all[i].id).empty();
        const Rectangle r{x0 + (i % cols) * (cw + gap), top + 36 + (i / cols) * (ch + gap), cw, ch};
        card(r);
        if (on) roundRectLines(r, 12, 2, t.accent);
        const Vector2 c{r.x + 40, r.y + ch / 2};
        DrawCircleV(c, 22, on ? t.accent : t.panel2);
        if (on) checkMark(c, 22, t.accentText);
        text(all[i].title, {r.x + 76, r.y + 18}, 18, on ? t.text : t.sub, true);
        text(all[i].desc, {r.x + 76, r.y + 46}, 14, t.sub);
    }
}
}
