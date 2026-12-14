#include "ui/app.h"

#include "ui/sound.h"
#include "ui/ui.h"
#include "ui/observatory.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ui {

using chess::Move;
using training::PuzzleRun;

namespace {
constexpr float M = 24;
constexpr float PanelL = 430;

void coach(Texture2D owl, Rectangle r, const std::string& message) {
    const Theme& t = theme();
    if (owl.id) DrawTexturePro(owl, {0, 0, float(owl.width), float(owl.height)}, {r.x, r.y, 68, 68}, {}, 0, WHITE);
    roundRect({r.x + 82, r.y, r.width - 82, r.height}, 12, t.panel2);
    DrawTriangle({r.x + 72, r.y + 34}, {r.x + 84, r.y + 41}, {r.x + 84, r.y + 27}, t.panel2);
    textWrapped(message, {r.x + 96, r.y + 12, r.width - 108, 0}, 17, t.text);
}
}

size_t App::lessonCount() const {
    size_t n = 0;
    for (const auto& s : lessons_) n += s.lessons.size();
    return n;
}

void App::openLesson(int sec, int idx) {
    lessonSec_ = sec;
    lessonIdx_ = idx;
    screen_ = Screen::Lessons;
    lessonLibrary_ = sec != 0;
    pathSelection_ = -1;
    lessonResume_ = 1;
    if (sec == 0 && lesson().steps.size() > 1 && !lessonsDone_.count(lesson().id))
        lessonResume_ = std::clamp(std::atoi(profile_.value("step:" + lesson().id).c_str()), 1, int(lesson().steps.size()) - 1);
    setLessonStep(0);
}

void App::setLessonStep(int step) {
    lessonStep_ = step;
    lessonAttempt_ = Move::none();
    board_.reset();
    puzzleHint_ = 0;
    const training::LessonStep& s = lesson().steps[step];
    training::Puzzle p;
    p.id = lesson().id;
    p.fen = s.fen;
    p.moves = s.solution;
    run_.start(p, false);
    puzzleState_ = s.solution.empty() ? PuzzleState::Solved : PuzzleState::Play;
}

void App::lessonMove(Move m) {
    lessonNotation_ = moveName(run_.position(), m);
    lessonAttempt_ = m;
    lessonFeedback_ = GetTime();
    const PuzzleRun::Result r = run_.play(m);
    if (r == PuzzleRun::Result::Wrong) {
        sound::play(sound::Id::Illegal);
        run_.position().makeMove(m);
        puzzleState_ = PuzzleState::Wrong;
        return;
    }
    puzzleHint_ = 0;
    sound::play(m.isCapture() ? sound::Id::Capture : sound::Id::Move);
    if (r == PuzzleRun::Result::Solved) {
        sound::play(sound::Id::Solved);
        if (lessonSec_ == 0 && !lessonsDone_.count(lesson().id) && lessonStep_ + 1 < int(lesson().steps.size())) {
            lessonResume_ = std::max(lessonResume_, lessonStep_ + 1);
            if (shotFile_.empty()) profile_.setValue("step:" + lesson().id, std::to_string(lessonResume_));
        }
        puzzleState_ = PuzzleState::Solved;
        return;
    }
    puzzleState_ = PuzzleState::Reply;
    puzzleTimer_ = GetTime() + 0.5;
}

void App::drawLessonPath() {
    const Theme& t = theme();
    const auto& course = lessons_.front().lessons;
    const int count = int(course.size());
    const float h = screenH(), w = screenW();
    constexpr float phi = 1.618034f;
    const float side = std::max(390.0f, std::min((w - 3 * M) / (1 + phi), (h - 112) / phi));
    const float size = std::floor(std::min(w - side - 3 * M, h - 112) / 8) * 8;
    const float left = std::floor((w - side - size - M) / 2);
    const float x = left + size + M, y = (h - size) / 2;
    const Rectangle area{x, 154, side, h - 286};
    int next = 0, done = 0;
    for (int i = 0; i < count; ++i) {
        if (lessonsDone_.count(course[i].id)) {
            ++done;
            if (next == i) ++next;
        }
    }
    const float dx = (side - 32) / 4;
    const float step = dx * 0.75f;
    const float limit = std::max(0.0f, (count + 2.4f) * step - area.height);
    if (pathSelection_ < 0) {
        pathSelection_ = std::min(next, count - 1);
        pathScroll_ = std::max(0.0f, (pathSelection_ + 1.18f) * step - area.height / (phi * phi));
        board_.reset();
        board_.setHintArrows({});
    }
    if (button({left, y - 52, 110, 42}, "‹ В меню", Style::Ghost) || (inputEnabled() && IsKeyPressed(KEY_ESCAPE))) {
        screen_ = Screen::Menu;
        return;
    }
    if (button({left + size - 164, y - 52, 164, 42}, "Все уроки")) {
        lessonLibrary_ = true;
        return;
    }
    card({x, M, side, h - 2 * M});
    heading("Первые шаги", {x + 20, 40}, 27, t.text);
    const std::string score = std::to_string(done) + " из " + std::to_string(count);
    text(score, {x + side - 20 - measure(score, 17).x, 47}, 17, t.sub);
    drawProgressBar({x + 20, 84, side - 40, 6}, float(done) / count, t.good);
    text("Карта уроков", {x + 20, 110}, 16, t.accent, true);
    const std::string hint = "Прокрутка колёсиком";
    text(hint, {x+side-20-measure(hint,15).x, 111}, 15, t.sub);

    pathScroll_ += GetMouseWheelMove() * 62;
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) pathScroll_ += step;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) pathScroll_ -= step;
    const float thumb = area.height * area.height / (limit + area.height);
    const Rectangle track{x + side - 16, area.y, 16, area.height};
    if (hovered(track) && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && limit > 0)
        pathScroll_ = limit * (1 - (mouse().y - area.y - thumb / 2) / (area.height - thumb));
    pathScroll_ = std::clamp(pathScroll_, 0.0f, limit);
    const float mid = x + side / 2;
    const float scroll = approach(area, "lesson-path", pathScroll_, 18);
    const auto point = [&](int i) {
        constexpr float bends[] = {-1, 0, 1, 0};
        return Vector2{mid + bends[i % 4] * dx, area.y + area.height - step * 1.18f + scroll - i * step};
    };
    beginClip(area);
    const Color ground = mix(t.bg, t.panel, 0.3f);
    const Color cell = mix(ground, t.accent, 0.09f);
    DrawRectangleRec(area, ground);
    for (int i = -2; i < count + 4; ++i) {
        const float cy = point(0).y - i * step;
        for (int j = -1; j <= 1; ++j) {
            if ((i + j) % 2 == 0) continue;
            const float cx = mid + j * dx;
            DrawTriangle({cx, cy-step}, {cx-dx, cy}, {cx, cy+step}, cell);
            DrawTriangle({cx, cy-step}, {cx, cy+step}, {cx+dx, cy}, cell);
        }
    }

    for (int i = 1; i < count; ++i) {
        const Vector2 a = point(i-1), b = point(i);
        const Color ink = lessonsDone_.count(course[i-1].id) ? t.good : t.border;
        DrawLineEx(a,b,3,fade(ink,0.68f));
    }
    auto& pieces = pieces_.get(settings_.pieceSet);
    int hot = -1;
    const float depth = step * 0.13f;
    for (int i = 0; i < count; ++i) {
        const Vector2 p = point(i);
        if (p.y < area.y - step || p.y > area.y + area.height + 2 * step) continue;
        if (i % 2 == 0) {
            const float cx = 2*mid-p.x;
            star({cx-26,p.y-13},5,fade(t.accent,0.6f));
            star({cx+26,p.y-13},5,fade(t.accent,0.6f));
            textCentered(std::to_string(i+1),{cx-16,p.y-23,32,20},14,t.accent,true);
            textCentered(fitLabel(course[i].title,dx*1.72f,16,true),{cx-dx,p.y+1,2*dx,22},16,t.text,true);
        }

        const bool passed = lessonsDone_.count(course[i].id);
        const Vector2 cursor = mouse();
        const bool over = hovered(area) && std::abs(cursor.x - p.x) / dx + std::abs(cursor.y - p.y) / step < 0.83f;
        if (over) {
            hot = i;
            setHandCursor();
            if (clicked({p.x - dx, p.y - step, 2 * dx, 2 * step})) pathSelection_ = i;
        }
        const float lift = approach(area,"lesson:" + course[i].id,
                                    over && !IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? 5.0f : 0.0f, 20);
        Color face = passed ? t.good : i == next ? t.accent : mix(ground, t.accent, 0.29f);
        if (over) face = mix(face, t.text, 0.12f);
        const auto tile = [&](float offset, float scale, Color c) {
            rlPushMatrix();
            rlTranslatef(p.x, p.y + offset - lift, 0);
            rlScalef(1, step / dx, 1);
            rlRotatef(45, 0, 0, 1);
            const float half = dx * scale;
            roundRect({-half, -half, 2 * half, 2 * half}, half * 0.28f, c);
            rlPopMatrix();
        };
        tile(depth + lift + 3, 0.55f, fade(BLACK, 0.16f));
        tile(depth, 0.55f, mix(face, BLACK, 0.40f));
        if (i == pathSelection_ && i != next) tile(0, 0.59f, t.text);
        tile(0, 0.55f, face);
        const auto& icon = lessonIcons_[passed ? "done" : course[i].id];
        const float span = step * (passed ? 0.61f : 0.79f);
        const Rectangle dst{p.x - span / 2, p.y - lift - span / 2, span, span};
        if (icon.id) {
            const Color tint = passed ? t.bg : WHITE;
            DrawTexturePro(icon, {0, 0, float(icon.width), float(icon.height)}, dst, {}, 0, tint);
        } else textCentered(std::to_string(i + 1), dst, 24, t.text, true);
    }
    if (next < count) {
        const Vector2 p = point(next);
        const float tip = p.y - step * 0.62f - (hot == next ? 4 : 0);
        const float half = std::min(62.0f, dx * 0.49f);
        const Rectangle label{p.x - half, tip - 44, half * 2, 36};
        if (hovered(area) && hovered(label)) {
            setHandCursor();
            if (clicked(label)) pathSelection_ = next;
        }
        for (int i = 3; i > 0; --i) {
            const float b = i * 3.0f;
            roundRect({label.x-b, label.y-b, label.width+2*b, label.height+2*b}, 8+b, fade(t.accent, 0.1f));
        }
        roundRect(label, 8, t.text);
        DrawTriangle({p.x - 10, tip - 10}, {p.x, tip}, {p.x + 10, tip - 10}, t.text);
        textCentered("Далее", label, 18, t.bg, true);
    }
    const Color clear = fade(t.panel, 0);
    DrawRectangleGradientEx({x, area.y, side, 30}, t.panel, clear, clear, t.panel);
    DrawRectangleGradientEx({x, area.y + area.height - 36, side, 36}, clear, t.panel, t.panel, clear);
    if (limit > 0) roundRect({track.x + 6, area.y + (1 - scroll / limit) * (area.height - thumb), 4, thumb}, 2, t.sub);
    endClip();

    const auto& chosen = course[pathSelection_];
    chess::Position preview;
    preview.setFEN(chosen.steps.front().fen);
    BoardOptions opt;
    opt.flipped = preview.sideToMove() == chess::Black;
    opt.coords = true;
    board_.update({left, y, size, size}, preview, false, pieces, opt);
    if (owl_.id) DrawTexturePro(owl_, {0, 0, float(owl_.width), float(owl_.height)}, {left, y + size + 7, 42, 42}, {}, 0, WHITE);
    text(hot >= 0 ? course[hot].title : done == count ? "Все уроки пройдены!" : "Выбери урок на карте", {left + 54, y + size + 17}, 17, t.sub);
    text(chosen.title, {x + 20, h - 117}, 21, t.text, true);
    const std::string tasks = "Заданий " + std::to_string(chosen.steps.size() - 1);
    text(tasks, {x + side - 20 - measure(tasks, 15).x, h - 112}, 15, t.sub);
    const bool repeat = lessonsDone_.count(chosen.id);
    if (button({x + 18, h - 82, side - 36, 46}, repeat ? "Повторить урок" : pathSelection_ == next ? "Следующий урок" : "Открыть урок", Style::Primary)
        || (inputEnabled() && IsKeyPressed(KEY_ENTER))) openLesson(0, pathSelection_);
}

void App::drawLessonList() {
    const Theme& t = theme();
    const float W = screenW(), H = screenH();
    const float left = 56, top = 40;

    heading("Все уроки", {left, top}, 34, t.text);
    const size_t total = lessonCount();
    text("Пройдено " + std::to_string(lessonsDone_.size()) + " из " + std::to_string(total), {left, top + 48}, 16, t.sub);
    roundRect({left, top + 76, 320, 8}, 4, t.panel2);
    if (total) roundRect({left, top + 76, 320.0f * float(lessonsDone_.size()) / float(total), 8}, 4, t.good);

    int nextSec = -1, nextIdx = -1;
    for (int s = 0; s < int(lessons_.size()) && nextSec < 0; ++s)
        for (int i = 0; i < int(lessons_[s].lessons.size()); ++i)
            if (!lessonsDone_.count(lessons_[s].lessons[i].id)) {
                nextSec = s, nextIdx = i;
                break;
            }
    const float bw = 380;
    if (nextSec >= 0 && button({W - left - bw, top + 6, bw, 46}, "Продолжить: " + lessons_[nextSec].lessons[nextIdx].title,
                               Style::Primary, true, 16))
        openLesson(nextSec, nextIdx);
    if (button({W - left - bw - 12 - 130, top + 6, 130, 46}, "‹ К карте", Style::Ghost) ||
        (inputEnabled() && IsKeyPressed(KEY_ESCAPE)))
        lessonLibrary_ = false;

    const Rectangle area{left - 8, top + 100, W - 2 * left + 16, H - top - 100};
    const bool inArea = CheckCollisionPointRec(mouse(), area);
    constexpr int Cols = 3;
    constexpr float Gap = 16, RowH = 34, HeadH = 48;
    const float colW = (area.width - 16 - (Cols - 1) * Gap) / Cols;
    float colY[Cols] = {0, 0, 0};
    std::vector<Rectangle> cards;
    for (const auto& sec : lessons_) {
        const int c = int(std::min_element(colY, colY + Cols) - colY);
        cards.push_back({area.x + 8 + c * (colW + Gap), colY[c], colW, HeadH + RowH * sec.lessons.size() + 10});
        colY[c] += cards.back().height + Gap;
    }
    const float contentH = *std::max_element(colY, colY + Cols);
    if (inArea) lessonScroll_ -= GetMouseWheelMove() * 60;
    lessonScroll_ = std::clamp(lessonScroll_, 0.0f, std::max(0.0f, contentH - area.height));

    const float offset = approach(area, "lesson-list", lessonScroll_, 16);
    beginClip(area);
    for (size_t s = 0; s < lessons_.size(); ++s) {
        const auto& sec = lessons_[s];
        Rectangle r = cards[s];
        r.y += area.y - offset;
        card(r);
        int done = 0;
        for (const auto& l : sec.lessons) done += int(lessonsDone_.count(l.id));
        text(fitLabel(std::to_string(s + 1) + ". " + sec.title, r.width - 80, 19, true), {r.x + 18, r.y + 15}, 19, t.text, true);
        const std::string cnt = std::to_string(done) + "/" + std::to_string(sec.lessons.size());
        text(cnt, {r.x + r.width - 18 - measure(cnt, 15).x, r.y + 18}, 15, done == int(sec.lessons.size()) ? t.good : t.sub);
        for (size_t i = 0; i < sec.lessons.size(); ++i) {
            const auto& l = sec.lessons[i];
            const Rectangle rr{r.x + 8, r.y + HeadH + i * RowH, r.width - 16, RowH - 2};
            const bool hot = inArea && hovered(rr);
            if (hot) {
                roundRect(rr, 8, mix(t.panel, t.text, 0.07f));
                setHandCursor();
            }
            const Vector2 c{rr.x + 18, rr.y + rr.height / 2};
            if (lessonsDone_.count(l.id)) {
                DrawCircleV(c, 9, t.good);
                DrawLineEx({c.x - 4.5f, c.y}, {c.x - 1, c.y + 3.5f}, 2.2f, t.bg);
                DrawLineEx({c.x - 1, c.y + 3.5f}, {c.x + 5, c.y - 3.5f}, 2.2f, t.bg);
            } else {
                DrawCircleLinesV(c, 8, t.sub);
            }
            text(fitLabel(l.title, rr.width - 48, 16), {rr.x + 38, rr.y + 7}, 16, t.text);
            if (hot && clicked(rr)) openLesson(int(s), int(i));
        }
    }
    endClip();
}

void App::drawLessons() {
    if (lessonIdx_ < 0) {
        if (lessonLibrary_ || lessons_.empty() || lessons_.front().lessons.empty()) drawLessonList();
        else drawLessonPath();
        return;
    }
    const Theme& t = theme();
    const float W = screenW(), H = screenH();
    const training::Lesson& l = lesson();
    const training::LessonStep& st = l.steps[lessonStep_];
    const bool task = !st.solution.empty();
    const bool last = lessonStep_ + 1 == int(l.steps.size());

    if (puzzleState_ == PuzzleState::Reply && GetTime() >= puzzleTimer_) {
        const chess::Position before = run_.position();
        const Move m = run_.expected();
        run_.applyReply();
        if (settings_.animate) board_.animate(before, m);
        sound::play(m.isCapture() ? sound::Id::Capture : sound::Id::Move);
        puzzleState_ = PuzzleState::Play;
    }
    const bool solved = puzzleState_ == PuzzleState::Solved;
    if (solved && last && lessonsDone_.insert(l.id).second) {
        if (shotFile_.empty()) profile_.setValue("lesson:" + l.id, "1");
        progress("lesson", l.id);
    }

    const bool wrong = puzzleState_ == PuzzleState::Wrong;
    const bool active = task && puzzleState_ == PuzzleState::Play;
    const bool first = lessonSec_ == 0 && lessonStep_ == 1 && !run_.setupDone();
    const float size = std::floor(std::min(W - PanelL - 3 * M, H - 96) / 8) * 8;
    const Rectangle boardRect{std::floor((W - size - PanelL - M) / 2), (H - size + 48) / 2, size, size};
    const Color mark = wrong ? hex(0xdd4545) : hex(0x39985f);
    BoardOptions opt;
    opt.flipped = run_.playerColor() == chess::Black;
    opt.coords = !lessonSec_ || settings_.showCoords;
    opt.legalMoves = !lessonSec_ || settings_.showLegalMoves;
    opt.animate = settings_.animate;
    if (task && (wrong || solved)) opt.lastMoveTint = fade(mark, 0.48f);
    std::vector<BoardView::Arrow> arrows;
    if (!task || solved)
        for (const auto& a : st.arrows)
            arrows.push_back({chess::parseSquare(a.substr(0, 2)), chess::parseSquare(a.substr(2, 2)), Color{60, 170, 90, 210}});
    if (active && (first || puzzleHint_ > 0)) {
        const Move e = run_.expected();
        const int to = e.isCastle() ? chess::castleKingTo(e) : e.to;
        const bool showMove = first || puzzleHint_ >= 2 || e.isEnPassant();
        if (e.isEnPassant()) {
            const int captured = chess::makeSquare(chess::fileOf(e.to), chess::rankOf(e.from));
            arrows.push_back({captured, captured, hex(0xfaad32, 196)});
        }
        arrows.push_back({e.from, showMove ? to : e.from, hex(0xfaad32, 196)});
    }
    board_.setHintArrows(std::move(arrows));
    const Move m = board_.update(boardRect, run_.position(), active, pieces_.get(settings_.pieceSet), opt);
    if (!m.isNone()) lessonMove(m);
    if (button({boardRect.x, boardRect.y - 54, 138, 40}, lessonLibrary_ ? "‹ К урокам" : "‹ К карте", Style::Ghost)
        || (inputEnabled() && IsKeyPressed(KEY_ESCAPE))) {
        lessonIdx_ = -1;
        return;
    }
    if (lessonStep_ && button({boardRect.x + 146, boardRect.y - 54, 114, 40}, "‹ Назад", Style::Ghost)) {
        setLessonStep(lessonStep_ - 1);
        return;
    }
    if (task) text(run_.playerColor() == chess::White ? "Ход белых" : "Ход чёрных",
                   {boardRect.x + size - 132, boardRect.y - 48}, 20, t.text, true);

    const float x = boardRect.x + size + M, px = x + 20, width = PanelL - 40;
    card({x, M, PanelL, H - 2 * M});
    text(lessons_[lessonSec_].title, {px, 44}, 16, t.accent, true);
    heading(l.title, {px, 70}, l.title.size() > 42 ? 22.0f : 27.0f, t.text);
    const auto exercise = [](const auto& step) { return !step.solution.empty(); };
    const int total = int(std::count_if(l.steps.begin(), l.steps.end(), exercise));
    const int number = int(std::count_if(l.steps.begin(), l.steps.begin() + lessonStep_ + 1, exercise));
    const float age = settings_.animate ? float(GetTime() - lessonFeedback_) : 2;
    const Rectangle bar{px, 294, width, 12};
    std::string message = "Посмотри на доску. Давай разберём позицию.";
    if (task) {
        message = st.text;
        if (wrong) message = lessonNotation_ + " — не тот ход. " + (l.id == "start-take" && number == 1
            ? "Ладья остановилась перед конём. Займи его поле." : "Попробуй ещё раз.");
        if (solved) message = lessonNotation_ + " — верно!";
        if (puzzleState_ == PuzzleState::Reply) message = "Верно! Посмотри на ответ соперника.";
        if (first && puzzleHint_) message = "Перемести фигуру по стрелке. Можно нажать по очереди на оба поля.";
    }
    coach(owl_, {px, 122, width, task ? 112.0f : 80.0f}, message);
    if (task) {
        text("Задание " + std::to_string(number) + " из " + std::to_string(total), {px, 256}, 19, t.text, true);
        const float earned = solved ? std::clamp((age - 0.65f) * 5, 0.0f, 1.0f) : 0;
        const float span = (width+4)/total;
        for (int i=0; i<total; ++i) {
            const bool current = i+1 == number;
            const Rectangle part{bar.x+span*i,bar.y,span-4,9};
            roundRect(part,4,current ? mix(t.border,t.accent,0.57f) : t.border);
            if (i+1 < number) roundRect(part,4,t.good);
            if (current && earned > 0) roundRect({part.x,part.y,part.width*earned,9},4,t.good);
        }
        if (active) {
            const float top = H-246;
            const Rectangle tip{px,top,width,128};
            roundRect(tip,14,mix(t.panel,t.accent,0.055f));
            star({px+26,top+28},7,t.accent);
            text("Как сделать ход", {px+46,top+16},18,t.accent,true);
            const char* help = first || puzzleHint_ > 1
                ? "Нажми на фигуру у начала стрелки, затем на поле, на которое она указывает."
                : puzzleHint_ ? "Фигура уже отмечена. Попробуй найти для неё лучшее поле."
                : "Перетащи фигуру или нажми сначала на неё, затем на поле назначения.";
            textWrapped(help,{px+18,top+50,width-36,0},17,t.text);
        }
        if (solved || wrong) {
            textWrapped(solved ? st.after : st.text, {px, 330, width, 0}, 17, t.text);
            const Move a = lessonAttempt_;
            const Rectangle sq = board_.squareRect(a.isCastle() ? chess::castleKingTo(a) : a.to);
            const float r = sq.width * 0.18f;
            const Vector2 p{sq.x + sq.width - r * 0.65f, sq.y + r * 0.65f};
            DrawCircleV(p, r, mark);
            const float d = r * 0.47f;
            if (wrong) {
                DrawLineEx({p.x-d, p.y-d}, {p.x+d, p.y+d}, 4, WHITE);
                DrawLineEx({p.x+d, p.y-d}, {p.x-d, p.y+d}, 4, WHITE);
            } else {
                DrawLineEx({p.x-d, p.y}, {p.x-d/4, p.y+d}, 4, WHITE);
                DrawLineEx({p.x-d/4-1, p.y+d}, {p.x+d, p.y-d}, 4, WHITE);
                const Vector2 goal{px + width * number / total, bar.y + 6};
                if (age < 0.65f) {
                    const float k = std::clamp((age - 0.16f) / 0.49f, 0.0f, 1.0f);
                    const Vector2 coin{p.x + (goal.x - p.x) * k, p.y + (goal.y - p.y) * k - 240 * k * (1-k)};
                    DrawCircleV(coin, 23, mark);
                    textCentered("+1", {coin.x-23, coin.y-23, 46, 46}, 22, WHITE, true);
                } else if (age < 0.95f) DrawCircleV(goal, 24 + 220 * (age - 0.65f), fade(t.good, (0.95f-age)*0.8f));
            }
        }
    } else textWrapped(st.text, {px, 226, width, 0}, 18, t.text);

    if (!m.isNone()) return;
    float py = H - 96;
    if (last && solved) {
        if (!l.practiceFen.empty()) {
            if (button({px, py, width, 46}, "Практика с ботом")) {
                startGame(timeControls()[0], l.practiceFen, engine::botById(l.practiceBot),
                          l.practiceBlack ? chess::Black : chess::White);
                return;
            }
            py -= 58;
        }
        textWrapped(l.practiceFen.empty() ? "Урок пройден!" : l.practiceGoal, {px, py - 64, width, 0}, 16, t.good, true);
    }
    const Rectangle action{px, py, width, 50};
    if (wrong) {
        const bool show = button({px, py, 185, 50}, "Решение");
        if (button({px + 195, py, 195, 50}, "Исправить", Style::Primary) || show) {
            run_.position().unmakeMove();
            board_.reset();
            if (settings_.animate) board_.animateBack(run_.position(), lessonAttempt_);
            puzzleState_ = PuzzleState::Play;
            puzzleHint_ = show ? 2 : 0;
        }
    } else if (solved) {
        int sec = lessonSec_, idx = lessonIdx_ + 1;
        if (idx >= int(lessons_[sec].lessons.size())) ++sec, idx = 0;
        const bool end = sec >= int(lessons_.size()) || (!lessonSec_ && sec > 0);
        const char* label = last ? (end ? "К урокам" : "Следующий урок") :
                            lessonStep_ ? "Далее" : lessonResume_ > 1 ? "Продолжить" : "Начать";
        if (button(action, label, Style::Primary) || (inputEnabled() && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_RIGHT)))) {
            if (!last) setLessonStep(lessonStep_ ? lessonStep_ + 1 : lessonResume_);
            else if (end) lessonIdx_ = -1;
            else openLesson(sec, idx);
            return;
        }
    } else if (button(action, puzzleHint_ ? "Показать ход" : "Подсказка", Style::Secondary, active && puzzleHint_ < 2))
        puzzleHint_ = first || run_.expected().isEnPassant() ? 2 : puzzleHint_ + 1;
}

}
