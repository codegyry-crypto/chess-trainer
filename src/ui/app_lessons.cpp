#include "ui/app.h"

#include "ui/sound.h"
#include "ui/ui.h"

#include <raylib.h>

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
    if (sec == 0 && !lessonsDone_.count(lesson().id))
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
    const float side = std::clamp(w * 0.39f, 424.0f, 520.0f);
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
    const float step = 80;
    const float limit = std::max(0.0f, (count + 2) * step + 48 - area.height);
    if (pathSelection_ < 0) {
        pathSelection_ = std::min(next, count - 1);
        pathScroll_ = std::max(0.0f, pathSelection_ * step - area.height * 0.32f);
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
    text("Первые шаги", {x + 20, 40}, 26, t.text, true);
    const std::string score = std::to_string(done) + " из " + std::to_string(count);
    text(score, {x + side - 20 - measure(score, 17).x, 47}, 17, t.sub);
    drawProgressBar({x + 20, 84, side - 40, 6}, float(done) / count, t.good);
    text("Начальный", {x + 20, 111}, 16, t.accent, true);
    text("Средний", {x + side * 0.39f, 111}, 16, t.sub);
    text("Продвинутый", {x + side - 132, 111}, 16, t.sub);
    for (float lock : {x + side * 0.39f - 16, x + side - 148}) {
        DrawRing({lock, 118}, 3, 5, 180, 360, 20, t.sub);
        roundRect({lock - 6, 118, 12, 9}, 2, t.sub);
    }

    pathScroll_ += GetMouseWheelMove() * 62;
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP)) pathScroll_ += step;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN)) pathScroll_ -= step;
    const float thumb = area.height * area.height / (limit + area.height);
    const Rectangle track{x + side - 16, area.y, 16, area.height};
    if (hovered(track) && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && limit > 0)
        pathScroll_ = limit * (1 - (mouse().y - area.y - thumb / 2) / (area.height - thumb));
    pathScroll_ = std::clamp(pathScroll_, 0.0f, limit);
    const float mid = x + side / 2;
    const auto point = [&](int i) {
        constexpr float bends[] = {-1, 0, 1, 0};
        return Vector2{mid + bends[i % 4] * 78, area.y + area.height - 54 + pathScroll_ - i * step};
    };
    beginClip(area);
    DrawRectangleRec(area, mix(t.bg, t.panel, 0.34f));
    for (int i = 0; i < count; ++i)
        DrawLineEx(point(i), point(i + 1), 8, i < next ? t.good : t.border);
    auto& pieces = pieces_.get(settings_.pieceSet);
    constexpr chess::Piece icons[] = {chess::WPawn, chess::WRook, chess::WKnight, chess::WQueen, chess::WBishop,
                                      chess::WKing, chess::WRook, chess::WPawn, chess::WKnight, chess::WKing};
    for (int i = 0; i < count; ++i) {
        const Vector2 p = point(i);
        if (p.y < area.y - 44 || p.y > area.y + area.height + 44) continue;
        const bool passed = lessonsDone_.count(course[i].id);
        const bool selected = i == pathSelection_;
        const Rectangle row{x + 8, p.y - 38, side - 28, 76};
        const bool hot = hovered(area) && hovered(row);
        const Color col = passed ? t.good : selected || i == next ? t.accent : hot ? t.border : t.panel2;
        auto tile = [&](float dy, float width, Color color) {
            Vector2 v[] = {{p.x, p.y + dy - width * 0.7f}, {p.x - width, p.y + dy},
                           {p.x, p.y + dy + width * 0.7f}, {p.x + width, p.y + dy}};
            DrawTriangle(v[0], v[1], v[2], color);
            DrawTriangle(v[0], v[2], v[3], color);
        };
        if (selected) tile(0, 56, t.text);
        tile(6, 46, mix(col, BLACK, 0.38f));
        tile(0, 46, col);
        if (passed) {
            DrawLineEx({p.x - 12, p.y}, {p.x - 3, p.y + 9}, 5, t.bg);
            DrawLineEx({p.x - 4, p.y + 9}, {p.x + 13, p.y - 10}, 5, t.bg);
        } else pieces.draw(icons[i % std::size(icons)], {p.x - 19, p.y - 21, 38, 38});
        const float tw = measure(course[i].title, 16, true).x;
        const float tx = p.x >= mid ? p.x - 61 - tw : p.x + 61;
        text(course[i].title, {tx, p.y - 11}, 16, hot || selected ? t.text : t.sub, true);
        if (hot) {
            setHandCursor();
            if (clicked(row)) pathSelection_ = i;
        }
    }
    for (int i = count; i < count + 2; ++i) {
        const float cy = point(i).y;
        roundRect({mid - 135, cy - 25, 270, 50}, 8, t.panel2);
        textCentered(i == count ? "Средний · закрыто" : "Продвинутый · закрыто",
                     {mid - 135, cy - 25, 270, 50}, 17, t.sub, true);
    }
    if (limit > 0) roundRect({track.x + 6, area.y + (1 - pathScroll_ / limit) * (area.height - thumb), 4, thumb}, 2, t.sub);
    endClip();

    const auto& chosen = course[pathSelection_];
    chess::Position preview;
    preview.setFEN(chosen.steps.front().fen);
    BoardOptions opt;
    opt.flipped = preview.sideToMove() == chess::Black;
    opt.coords = true;
    board_.update({left, y, size, size}, preview, false, pieces, opt);
    if (owl_.id) DrawTexturePro(owl_, {0, 0, float(owl_.width), float(owl_.height)}, {left, y + size + 7, 42, 42}, {}, 0, WHITE);
    text(done == count ? "Все уроки пройдены!" : "Выбери урок на карте", {left + 54, y + size + 17}, 17, t.sub);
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

    text("Уроки", {left, top}, 34, t.text, true);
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

    beginClip(area);
    for (size_t s = 0; s < lessons_.size(); ++s) {
        const auto& sec = lessons_[s];
        Rectangle r = cards[s];
        r.y += area.y - lessonScroll_;
        card(r);
        int done = 0;
        for (const auto& l : sec.lessons) done += int(lessonsDone_.count(l.id));
        text(std::to_string(s + 1) + ". " + sec.title, {r.x + 18, r.y + 15}, 19, t.text, true);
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
            text(l.title, {rr.x + 38, rr.y + 7}, 16, t.text);
            if (hot && clicked(rr)) openLesson(int(s), int(i));
        }
    }
    endClip();
}

void App::drawLessons() {
    if (lessonIdx_ < 0) {
        if (lessonLibrary_ || lessons_.empty()) drawLessonList();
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
        arrows.push_back({e.from, first || puzzleHint_ >= 2 ? to : e.from, hex(0xfaad32, 196)});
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
    text(lessons_[lessonSec_].title, {px, 44}, 16, t.sub);
    text(l.title, {px, 70}, 24, t.text, true);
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
        drawProgressBar(bar, (number - 1 + earned) / total, t.good);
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
        puzzleHint_ = first ? 2 : puzzleHint_ + 1;
}

}
