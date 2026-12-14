#include "core/notation.h"
#include "storage/profile.h"
#include "engine/bots.h"
#include "training/endgames.h"
#include "training/lessons.h"
#include "training/openings.h"
#include "training/puzzles.h"
#include "training/update.h"
#include "training/vision.h"

#include <zstd.h>

#include <bit>
#include <cstdio>
#include <fstream>
#include <filesystem>
#include <iostream>

using namespace chess;
using namespace training;

static int failures = 0, checks = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        ++checks;                                                                  \
        if (!(cond)) {                                                             \
            std::cout << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

static Move uci(Position& p, const char* s) { return parseUCI(p, s); }

static void testRun() {
    PuzzleRun r;
    CHECK(r.start(parsePuzzle("a", "5rk1/pQ4bp/6p1/1P4B1/3p2P1/8/P5PP/2R2q1K w - - 5 29", "c1f1 f8f1", 400, "mateIn1")));
    CHECK(r.playerColor() == Black);
    r.applySetup();
    CHECK(r.play(uci(r.position(), "g8h8")) == PuzzleRun::Result::Wrong);
    CHECK(r.play(uci(r.position(), "f8f1")) == PuzzleRun::Result::Solved);

    CHECK(r.start(parsePuzzle("b", "8/p5kp/r5p1/2r5/8/4P3/5PPP/2R3K1 w - - 0 31", "c1c5 a6a1 c5c1 a1c1", 400, "")));
    r.applySetup();
    CHECK(r.play(uci(r.position(), "a6a1")) == PuzzleRun::Result::Continue);
    r.applyReply();
    CHECK(r.play(uci(r.position(), "a1c1")) == PuzzleRun::Result::Solved);
}

static void testDatabase() {
    namespace fs = std::filesystem;
    const auto all = loadPuzzles(fs::path(CHESS_SOURCE_DIR) / "assets" / "puzzles" / "puzzles.csv");
    CHECK(all.size() > 30000);
    int bad = 0;
    for (const Puzzle& p : all) {
        Position pos;
        if (!pos.setFEN(p.fen)) {
            ++bad;
            continue;
        }
        for (const std::string& m : p.moves) {
            const Move mv = parseUCI(pos, m);
            if (mv.isNone()) {
                ++bad;
                break;
            }
            pos.makeMove(mv);
        }
    }
    CHECK(bad == 0);
    std::printf("  задач в базе: %zu, с ошибками: %d\n", all.size(), bad);
}

static void testSrs() {
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / "chess_trainer_srs_test.db";
    fs::remove(file);
    storage::Profile p;
    CHECK(p.open(file));
    CHECK(p.puzzleRating() == 1000);
    CHECK(p.recordPuzzle(1000, true) == 20 && p.puzzleRating() == 1020);

    const int day = 20000;
    p.srsAdd({"k", "fen", "a b", "fork", "lichess", 1200}, day);
    CHECK(p.srsItems(day, true, "").empty());
    CHECK(p.srsItems(day + 1, true, "").size() == 1);
    p.srsResult("k", true, day + 1);
    CHECK(p.srsItems(day + 3, true, "").empty() && p.srsItems(day + 4, true, "").size() == 1);
    p.srsResult("k", false, day + 4);
    CHECK(p.srsItems(day + 5, true, "").size() == 1);
    for (int i = 0; i < 4; ++i) p.srsResult("k", true, day + 100);
    CHECK(p.srsItems(day + 999, false, "").empty());
    std::error_code ec;
    fs::remove(file, ec);
}

static void testImport() {
    namespace fs = std::filesystem;
    const std::string csv =
        "PuzzleId,FEN,Moves,Rating,RatingDeviation,Popularity,NbPlays,Themes,GameUrl,OpeningTags\n"
        "a,5rk1/pQ4bp/6p1/1P4B1/3p2P1/8/P5PP/2R2q1K w - - 5 29,c1f1 f8f1,900,75,95,1000,mateIn1 short,u,\n"
        "b,8/p5kp/r5p1/2r5/8/4P3/5PPP/2R3K1 w - - 0 31,c1c5 a6a1 c5c1 a1c1,1500,75,95,1000,endgame,u,\n"
        "c,8/p5kp/r5p1/2r5/8/4P3/5PPP/2R3K1 w - - 0 31,c1c5 a6a1,1500,200,95,1000,endgame,u,\n"
        "d,8/p5kp/r5p1/2r5/8/4P3/5PPP/2R3K1 w - - 0 31,e2e4 a6a1,1500,75,95,1000,endgame,u,\n"
        "e,8/p5kp/r5p1/2r5/8/4P3/5PPP/2R3K1 w - - 0 31,c1c5 a6a1,1600,75,95,1000,endgame,u,Opening\n";
    std::string z(ZSTD_compressBound(csv.size()), '\0');
    z.resize(ZSTD_compress(z.data(), z.size(), csv.data(), csv.size(), 3));
    const fs::path zst = fs::temp_directory_path() / "chess_trainer_import.zst";
    const fs::path out = fs::temp_directory_path() / "chess_trainer_import.csv";
    std::ofstream(zst, std::ios::binary).write(z.data(), z.size());
    fs::remove(out);
    ImportProgress prog;
    std::vector<Puzzle> got;
    CHECK(importPuzzles(zst, out, {"b"}, 10, got, prog));
    CHECK(got.size() == 2 && got[0].id == "a" && got[1].id == "e" && got[0].themes.size() == 2);
    CHECK(prog.done == prog.total);
    got.clear();
    CHECK(importPuzzles(zst, out, {}, 1, got, prog) && got.size() == 1);
    const auto saved = loadPuzzles(out);
    CHECK(saved.size() == 3 && saved[1].moves.size() == 2 && saved[1].rating == 1600);
    fs::remove(zst);
    fs::remove(out);
}

static bool legalFen(Position& p, const std::string& fen) {
    return p.setFEN(fen) && !p.isAttacked(p.kingSquare(~p.sideToMove()), p.sideToMove());
}

static void testLessons() {
    const auto sections = loadLessons(std::filesystem::path(CHESS_SOURCE_DIR) / "assets" / "lessons" / "lessons.txt");
    CHECK(sections.size() == 13);
    CHECK(sections.front().lessons.size() == 10);
    CHECK(sections.front().lessons[4].steps.size() == 11);
    std::unordered_set<std::string> ids;
    for (const auto& sec : sections) {
        CHECK(!sec.lessons.empty());
        for (const auto& l : sec.lessons) {
            CHECK(ids.insert(l.id).second);
            CHECK(!l.steps.empty());
            for (const auto& st : l.steps) {
                Position p;
                const bool ok = legalFen(p, st.fen);
                if (!ok) std::cout << "bad fen in " << l.id << ": " << st.fen << '\n';
                CHECK(ok);
                CHECK(!st.text.empty());
                for (const auto& a : st.arrows) CHECK(a.size() == 4 && parseSquare(a.substr(0, 2)) != NoSquare && parseSquare(a.substr(2)) != NoSquare);
                PuzzleRun run;
                if (st.solution.empty()) continue;
                CHECK(run.start(parsePuzzle(l.id, st.fen, joinMoves(st.solution), 0, ""), false));
                if (l.id == "start-take" && st.solution.front() == "c5f5") {
                    const Move wrong = run.position().findLegal(parseSquare("c5"), parseSquare("e5"));
                    CHECK(!wrong.isNone());
                    CHECK(run.play(wrong) == PuzzleRun::Result::Wrong);
                    run.position().makeMove(wrong);
                    run.position().unmakeMove();
                    CHECK(run.expected().from == parseSquare("c5") && run.expected().to == parseSquare("f5"));
                }
                PuzzleRun::Result r = PuzzleRun::Result::Continue;
                for (size_t i = 0; i < st.solution.size(); i += 2) {
                    const Move m = run.expected();
                    if (m.isNone()) std::cout << "bad move in " << l.id << ": " << st.solution[i] << '\n';
                    CHECK(!m.isNone());
                    if (m.isNone()) break;
                    r = run.play(m);
                    if (r == PuzzleRun::Result::Continue) {
                        CHECK(!run.expected().isNone());
                        run.applyReply();
                    }
                }
                CHECK(r == PuzzleRun::Result::Solved);
                if (l.id == "start-special" && (st.solution.front() == "d5e6" || st.solution.front() == "c4d3")) {
                    const bool white = st.solution.front() == "d5e6";
                    CHECK(run.position().lastMove().isEnPassant());
                    CHECK(run.position().at(parseSquare(white ? "e6" : "d3")) == (white ? WPawn : BPawn));
                    CHECK(run.position().at(parseSquare(white ? "e5" : "d4")) == NoPiece);
                }
                if (l.id == "start-mate") CHECK(run.position().inCheck() && run.position().legalMoves().empty());
                CHECK(!st.after.empty());
            }
            if (l.practiceFen.empty()) continue;
            Position p;
            CHECK(legalFen(p, l.practiceFen));
            CHECK(engine::botById(l.practiceBot) != nullptr);
        }
    }
    CHECK(ids.size() >= 20);
}

static void testEndgames() {
    std::unordered_set<std::string> ids;
    CHECK(endgames().size() >= 7);
    for (const auto& e : endgames()) {
        Position p;
        CHECK(ids.insert(e.id).second);
        CHECK(legalFen(p, e.fen));
        CHECK(e.moves > 0 && e.moves < 50 && !e.text.empty());
    }
    CHECK(judge(Goal::Mate, 10, 3, 9950, false) == Verdict::Continue);
    CHECK(judge(Goal::Mate, 10, 10, 9950, false) == Verdict::Lost);
    CHECK(judge(Goal::Mate, 10, 3, 0, false) == Verdict::Lost);
    CHECK(judge(Goal::Promote, 10, 3, 9000, true) == Verdict::Won);
    CHECK(judge(Goal::Promote, 10, 3, 100, true) == Verdict::Lost);
    CHECK(judge(Goal::Draw, 15, 5, -50, false) == Verdict::Continue);
    CHECK(judge(Goal::Draw, 15, 15, -50, false) == Verdict::Won);
    CHECK(judge(Goal::Draw, 15, 5, -9990, false) == Verdict::Lost);
}

static void testUpdate() {
    CHECK(update::isNewer("v1.0.1", "1.0.0"));
    CHECK(update::isNewer("v1.10.0", "1.9.9"));
    CHECK(update::isNewer("v2.0.0", "1.99.99"));
    CHECK(!update::isNewer("v1.0.0", "1.0.0"));
    CHECK(!update::isNewer("v0.9.9", "1.0.0"));
    CHECK(!update::isNewer("", "1.0.0"));
    CHECK(!update::isNewer("v1.0", "1.0.0"));
    CHECK(update::isNewer("v1.1", "1.0.0"));
}

static void testOpenings() {
    namespace fs = std::filesystem;
    const auto reps = parseRepertoires(
        "# t | Тест | b\nОписание\nв две строки\n= Первая\ne4\nc6 Идея хода\nd4\nd5 Центр\n"
        "= Вторая | e4 c6\nNc3\nd5 Тоже центр\n= Плохая | e4 c6 d4 d5\nNc3\nKe4\n# w | Белые | w\n= Линия\ne4 Центр\ne5\n");
    CHECK(reps.size() == 2);
    CHECK(reps[0].id == "t" && reps[0].title == "Тест" && reps[0].black && reps[0].text == "Описание\nв две строки");
    CHECK(!reps[1].black && reps[1].lines.size() == 1);
    CHECK(reps[0].lines.size() == 3);
    CHECK(reps[0].lines[0].moves.size() == 4 && reps[0].lines[0].notes[1] == "Идея хода" && reps[0].lines[0].notes[0].empty());
    CHECK(reps[0].lines[1].moves.size() == 4 && reps[0].lines[1].moves[1] == "c6" && reps[0].lines[1].notes[3] == "Тоже центр");
    CHECK(lineMoves(reps[0].lines[2]).size() == 5);

    const OpeningTree tree = buildTree(reps[0]);
    Position p;
    CHECK(tree.at(p) && tree.at(p)->size() == 1);
    p.makeMove(parseSAN(p, "e4"));
    CHECK(tree.at(p)->size() == 1 && (*tree.at(p))[0].note == "Идея хода");
    p.makeMove(parseSAN(p, "c6"));
    CHECK(tree.at(p)->size() == 2);
    p.makeMove(parseSAN(p, "h4"));
    CHECK(!tree.at(p));
    {
        const auto line = lineMoves(reps[0].lines[0]);
        CHECK(repertoireExit(tree, line).ply == -1);
        auto longer = lineMoves(reps[0].lines[2]);
        Position e;
        for (const Move m : longer) e.makeMove(m);
        longer.push_back(parseSAN(e, "dxe4"));
        CHECK(repertoireExit(tree, longer).ply == 5 && !repertoireExit(tree, longer).deviated);
        Position q;
        std::vector<Move> dev;
        for (const char* m : {"e4", "e5"}) dev.push_back(parseSAN(q, m)), q.makeMove(dev.back());
        const auto ex = repertoireExit(tree, dev);
        CHECK(ex.ply == 1 && ex.deviated && ex.expected == line[1]);
        Position r;
        r.makeMove(line[0]);
        r.makeMove(line[1]);
        CHECK((*tree.at(r))[0].weight == 2 && (*tree.at(r))[1].weight == 1);
        std::mt19937 rng(1);
        int first = 0;
        for (int i = 0; i < 300; ++i) first += pickTreeMove(tree, r, rng)->move == line[2];
        CHECK(first > 150 && first < 250);
        r.makeMove(parseSAN(r, "h4"));
        CHECK(!pickTreeMove(tree, r, rng));
    }
    const auto errors = checkRepertoire(reps[0]);
    CHECK(errors.size() == 1 && errors[0].find("Ke4") != std::string::npos);
    CHECK(checkRepertoire(reps[1]).size() == 1);

    Position a, b;
    for (const char* m : {"d4", "d5", "c4", "e6", "Nc3", "Nf6", "Nf3"}) a.makeMove(parseSAN(a, m));
    for (const char* m : {"d4", "d5", "c4", "e6", "Nf3", "Nf6", "Nc3"}) b.makeMove(parseSAN(b, m));
    CHECK(positionKey(a) == positionKey(b));

    const auto pgn = linesFromPGN("[Event \"x\"]\n\n1. e4 {Центр} c6 2. d4 (2. Nc3 d5 {Тоже\nтут} 3. Nf3) 2... d5 3. e5 $1 Bf5 *\n"
                                  "[Event \"y\"]\n1.d4 d5 2.c4 e6 1/2-1/2");
    CHECK(pgn.size() == 3);
    if (pgn.size() == 3) {
        CHECK(pgn[0].moves == (std::vector<std::string>{"e4", "c6", "Nc3", "d5", "Nf3"}) && pgn[0].notes[3] == "Тоже тут");
        CHECK(pgn[1].moves.size() == 6 && pgn[1].moves[5] == "Bf5" && pgn[1].notes[0] == "Центр" && pgn[1].custom);
        CHECK(pgn[2].moves.size() == 4 && pgn[2].title.find("c4") != std::string::npos);
    }

    const fs::path builtin = fs::path(CHESS_SOURCE_DIR) / "assets" / "openings" / "openings.txt";
    const fs::path user = fs::temp_directory_path() / "chess_trainer_openings_test.txt";
    auto all = loadRepertoires(builtin, {});
    CHECK(all.size() == 6);
    size_t lines = 0;
    for (const auto& r : all) {
        for (const auto& e : checkRepertoire(r)) std::cout << e << '\n';
        CHECK(checkRepertoire(r).empty());
        CHECK(!r.text.empty());
        lines += r.lines.size();
    }
    CHECK(lines >= 80);
    all[0].lines.push_back(pgn[1]);
    all[5].lines.push_back(pgn[0]);
    saveCustomLines(all, user);
    const auto merged = loadRepertoires(builtin, user);
    CHECK(merged.size() == 6 && merged[0].lines.size() == all[0].lines.size() && merged[5].lines.size() == 1);
    CHECK(merged[0].lines.back().custom && merged[0].lines.back().notes[0] == "Центр" && !merged[0].lines[0].custom);
    CHECK(merged[5].lines[0].moves == pgn[0].moves && merged[5].lines[0].title == pgn[0].title);
    std::error_code ec;
    fs::remove(user, ec);

    OpeningCard c = reviewCard({}, true, 100);
    CHECK(c.step == 1 && c.due == 101);
    c = reviewCard(c, true, 101);
    CHECK(c.step == 2 && c.due == 104);
    c = reviewCard(c, false, 104);
    CHECK(c.step == 0 && c.due == 104);
    c = reviewCard(c, true, 104);
    CHECK(c.due == 105);
    int last = 0;
    for (int i = 0; i < 10; ++i) {
        const OpeningCard n = reviewCard(c, true, 200);
        CHECK(n.due - 200 >= last);
        last = n.due - 200;
        c = n;
    }
    CHECK(last == 60);

    const fs::path db = fs::temp_directory_path() / "chess_trainer_opening_test.db";
    fs::remove(db, ec);
    {
        storage::Profile prof;
        CHECK(prof.open(db));
        CHECK(prof.openingReviews().empty());
        prof.setOpeningReview({"caro|k1", 1, 101});
        prof.setOpeningReview({"caro|k2", 0, 100});
        prof.setOpeningReview({"caro|k1", 2, 104});
    }
    {
        storage::Profile prof;
        CHECK(prof.open(db));
        const auto r = prof.openingReviews();
        CHECK(r.size() == 2);
        for (const auto& x : r) CHECK(x.key == "caro|k1" ? x.step == 2 && x.due == 104 : x.step == 0 && x.due == 100);
    }
    fs::remove(db, ec);
}

static void testVision() {
    namespace fs = std::filesystem;
    auto sq = [](const char* n) { return parseSquare(n); };
    auto bit = [&](const char* n) { return 1ull << sq(n); };
    CHECK(visionReach(VisionMode::Knight, sq("b1")) == (bit("a3") | bit("c3") | bit("d2")));
    CHECK(std::popcount(visionReach(VisionMode::Knight, sq("e4"))) == 8);
    CHECK(std::popcount(visionReach(VisionMode::Knight, sq("h8"))) == 2);
    CHECK(visionReach(VisionMode::Bishop, sq("a1")) == (bit("b2") | bit("c3") | bit("d4") | bit("e5") | bit("f6") | bit("g7") | bit("h8")));
    CHECK(std::popcount(visionReach(VisionMode::Bishop, sq("d4"))) == 13);
    CHECK(!(visionReach(VisionMode::Bishop, sq("c1")) & bit("c1")));
    CHECK(visionReach(VisionMode::Square, sq("f6")) == bit("f6"));
    std::mt19937 rng(1);
    for (int i = 0; i < 200; ++i) {
        const VisionTask t = visionTask(VisionMode::Knight, rng, 10);
        CHECK(t.square != 10 && t.targets == visionReach(VisionMode::Knight, t.square));
    }
    VisionRound round;
    round.start(VisionMode::Knight, rng);
    round.task = {VisionMode::Knight, sq("b1"), visionReach(VisionMode::Knight, sq("b1"))};
    CHECK(round.click(sq("a3")) == VisionRound::Click::Hit);
    CHECK(round.click(sq("a3")) == VisionRound::Click::Ignored);
    CHECK(round.click(sq("c3")) == VisionRound::Click::Hit);
    CHECK(round.click(sq("d2")) == VisionRound::Click::Done);
    CHECK(round.score == 1 && round.click(sq("e4")) == VisionRound::Click::Ignored);
    round.next(rng);
    CHECK(round.task.square != sq("b1") && round.marked == 0 && !round.finished);
    round.task = {VisionMode::Square, sq("f6"), bit("f6")};
    CHECK(round.click(sq("f5")) == VisionRound::Click::Wrong);
    CHECK(round.errors == 1 && round.score == 1 && round.finished);
    round.next(rng);
    round.task = {VisionMode::Square, sq("f6"), bit("f6")};
    CHECK(round.click(sq("f6")) == VisionRound::Click::Done && round.score == 2);
    {
        const fs::path db = fs::temp_directory_path() / "chess_vision_test.db";
        std::error_code ec;
        fs::remove(db, ec);
        storage::Profile prof;
        CHECK(prof.open(db));
        prof.setBest("vision_best_0", 7);
        prof.setBest("vision_best_0", 3);
        CHECK(prof.counter("vision_best_0") == 7);
    }
    std::error_code ec;
    fs::remove(fs::temp_directory_path() / "chess_vision_test.db", ec);
}

int main() {
    testVision();
    testOpenings();
    testUpdate();
    testEndgames();
    testLessons();
    testRun();
    testDatabase();
    testSrs();
    testImport();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
