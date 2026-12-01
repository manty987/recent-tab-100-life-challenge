// Unit tests for the challenge rules (src/ChallengeRules.hpp).
// Build & run with any C++20 compiler, e.g.:
//   c++ -std=c++20 -I src tests/rules_test.cpp -o rules_test && ./rules_test
#include "ChallengeRules.hpp"

#include <cstdio>
#include <functional>

using namespace rtc;

static int g_failed = 0, g_passed = 0;

#define CHECK(cond) do { \
    if (cond) g_passed++; \
    else { g_failed++; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void test(char const* name, std::function<void()> fn) {
    int before = g_failed;
    fn();
    std::printf("%s %s\n", g_failed == before ? "[ok]  " : "[FAIL]", name);
}

static bool hasEvent(std::vector<Event> const& ev, EventType t) {
    for (auto& e : ev) if (e.type == t) return true;
    return false;
}

int main() {
    test("starts with 100 lives, 3 skips, 3 practices", [] {
        Challenge c;
        CHECK(c.lives == 100);
        CHECK(c.skips == 3);
        CHECK(c.practices == 3);
        CHECK(c.levelsBeaten() == 0);
    });

    test("rule 1: a death on a challenge level costs one life", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        CHECK(c.recordDeath(1, false));
        CHECK(c.lives == 99);
        CHECK(c.level(1)->deaths == 1);
    });

    test("deaths on levels not from the Recent tab are ignored", [] {
        Challenge c;
        CHECK(!c.recordDeath(42, false));
        CHECK(c.lives == 100);
    });

    test("rule 3: practice run makes practice-mode deaths free", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        CHECK(c.enterPractice(1) == PracticeResult::Used);
        CHECK(c.practices == 2);
        CHECK(!c.recordDeath(1, true));
        CHECK(!c.recordDeath(1, true));
        CHECK(c.lives == 100);
        // re-entering practice on the same level is free
        CHECK(c.enterPractice(1) == PracticeResult::AlreadyActive);
        CHECK(c.practices == 2);
        // a normal-mode death still costs a life
        CHECK(c.recordDeath(1, false));
        CHECK(c.lives == 99);
    });

    test("rule 3: practicing with no runs left costs lives", [] {
        Challenge c;
        c.practices = 0;
        c.registerLevel(1, "A", 0);
        CHECK(c.enterPractice(1) == PracticeResult::NoneLeft);
        CHECK(c.recordDeath(1, true));
        CHECK(c.lives == 99);
    });

    test("practice stays free on a level after beating it (coin replay)", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        CHECK(c.enterPractice(1) == PracticeResult::Used);
        CHECK(c.practices == 2);
        c.recordCompletion(1, {0});
        CHECK(c.isPracticeActive(1));
        CHECK(c.enterPractice(1) == PracticeResult::AlreadyActive);
        CHECK(c.practices == 2);
        CHECK(!c.recordDeath(1, true));
        CHECK(c.lives == 101);
    });

    test("each level needs its own practice run, old ones stay free", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.registerLevel(2, "B", 0);
        c.enterPractice(1);
        CHECK(c.enterPractice(2) == PracticeResult::Used);
        CHECK(c.practices == 1);
        CHECK(c.isPracticeActive(1));
        CHECK(c.enterPractice(1) == PracticeResult::AlreadyActive);
        CHECK(c.practices == 1);
    });

    test("rule 4: each new coin gives a life back", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.recordDeath(1, false);
        c.recordDeath(1, false);
        auto r = c.recordCompletion(1, {0, 2});
        CHECK(r.firstBeat);
        CHECK(r.newCoins == 2);
        CHECK(c.lives == 100);
        CHECK(c.levelsBeaten() == 1);
        CHECK(c.pendingRewards == 0);
    });

    test("rule 4: all 3 coins earns a skip-or-practice pick", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.skips = 1;
        auto r = c.recordCompletion(1, {0, 1, 2});
        CHECK(r.rewardsEarned == 1);
        CHECK(c.lives == 103);
        CHECK(c.pendingRewards == 1);
        CHECK(c.claimReward(RewardChoice::Skip));
        CHECK(c.skips == 2);
        CHECK(c.pendingRewards == 0);
        CHECK(!c.claimReward(RewardChoice::Practice));
    });

    test("rule 4: 3 coins spread over levels only give lives", [] {
        Challenge c;
        c.registerLevel(1, "A", 2);
        c.registerLevel(2, "B", 1);
        c.recordCompletion(1, {0, 1});
        c.recordCompletion(2, {0});
        CHECK(c.pendingRewards == 0);
        CHECK(c.lives == 103);
    });

    test("rule 5: out of skips, a skip costs 10 lives", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.registerLevel(2, "B", 0);
        c.registerLevel(3, "C", 0);
        c.registerLevel(4, "D", 0);
        CHECK(c.skipLevel(1) == SkipKind::Token);
        CHECK(c.skipLevel(2) == SkipKind::Token);
        CHECK(c.skipLevel(3) == SkipKind::Token);
        CHECK(c.skips == 0);
        CHECK(c.nextSkipKind() == SkipKind::Lives);
        CHECK(c.skipLevel(4) == SkipKind::Lives);
        CHECK(c.lives == 90);
        CHECK(c.levelsSkipped() == 4);
    });

    test("rule 5: with 10 or fewer lives a skip leaves him on 1", [] {
        Challenge c;
        c.skips = 0;
        c.lives = 7;
        c.registerLevel(1, "A", 0);
        CHECK(c.nextSkipKind() == SkipKind::Lives);
        CHECK(c.skipLifeCost() == 6);
        CHECK(c.skipLevel(1) == SkipKind::Lives);
        CHECK(c.lives == 1);
        c.lives = 10;
        c.registerLevel(2, "B", 0);
        CHECK(c.skipLevel(2) == SkipKind::Lives);
        CHECK(c.lives == 1);
        c.registerLevel(3, "C", 0);
        CHECK(c.skipLevel(3) == SkipKind::Lives);
        CHECK(c.lives == 1);
        CHECK(!c.isOver());
    });

    test("rule 5: with 11+ lives a skip costs exactly 10", [] {
        Challenge c;
        c.skips = 0;
        c.lives = 11;
        c.registerLevel(1, "A", 0);
        c.skipLevel(1);
        CHECK(c.lives == 1);
    });

    test("skips are not spent while tokens remain, even with lives", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.skipLevel(1);
        CHECK(c.lives == 100);
        CHECK(c.skips == 2);
    });

    test("can't skip a level that's already beaten or skipped", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.recordCompletion(1, {});
        CHECK(c.skipLevel(1) == SkipKind::None);
        c.registerLevel(2, "B", 0);
        c.skipLevel(2);
        CHECK(c.skipLevel(2) == SkipKind::None);
        CHECK(c.skips == 2);
    });

    test("skipped level stops counting deaths", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.skipLevel(1);
        CHECK(!c.recordDeath(1, false));
        CHECK(c.lives == 100);
    });

    test("rule 6: replay for missing coins pays only for new coins", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.recordCompletion(1, {0, 1});
        CHECK(c.lives == 102);
        CHECK(c.canReplay(1));
        CHECK(c.isTracked(1));
        // replay deaths still cost lives
        CHECK(c.recordDeath(1, false));
        // collects coin 0 again plus the missing coin 2
        auto r = c.recordCompletion(1, {0, 2});
        CHECK(!r.firstBeat);
        CHECK(r.newCoins == 1);
        CHECK(r.rewardsEarned == 1); // now all 3 over two runs
        CHECK(c.lives == 102);
        CHECK(c.levelsBeaten() == 1);
        CHECK(!c.canReplay(1));
        CHECK(!c.isTracked(1));
    });

    test("rule 6: replaying with no new coins gives nothing", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.recordCompletion(1, {0});
        auto r = c.recordCompletion(1, {0});
        CHECK(r.newCoins == 0);
        CHECK(c.lives == 101);
        CHECK(c.totalCoins == 1);
    });

    test("level with all coins (or none) is finished after beating it", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.recordCompletion(1, {});
        CHECK(!c.canReplay(1));
        CHECK(!c.recordDeath(1, false));
    });

    test("all-coins reward is only paid once per level", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.recordCompletion(1, {0, 1, 2});
        c.levels[1].status = LevelStatus::Beaten;
        c.levels[1].coinMask = 0; // pretend something re-opened it
        c.recordCompletion(1, {0, 1, 2});
        CHECK(c.pendingRewards == 1);
    });

    test("nothing is capped: lives and rewards can go over the start", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.recordCompletion(1, {0, 1, 2});
        CHECK(c.lives == 103);
        CHECK(c.claimReward(RewardChoice::Skip));
        CHECK(c.skips == 4);
        c.registerLevel(2, "B", 3);
        c.recordCompletion(2, {0, 1, 2});
        CHECK(c.claimReward(RewardChoice::Practice));
        CHECK(c.practices == 4);
        CHECK(c.lives == 106);
    });

    test("old v1 saves load and keep their practiced level", [] {
        Challenge c;
        CHECK(c.load("v 1\nlives 80\npracticeLevel 5\nL 5 1 0 0 3 2 0 Old Level\n"));
        CHECK(c.lives == 80);
        CHECK(c.isPracticeActive(5));
        CHECK(c.level(5)->name == "Old Level");
    });

    test("impossible level refunds lives and the practice run, no skip used", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.recordDeath(1, false);
        c.recordDeath(1, false);
        c.recordDeath(1, false);
        c.enterPractice(1);
        c.recordDeath(1, true); // free
        CHECK(c.lives == 97);
        CHECK(c.practices == 2);
        auto r = c.markImpossible(1);
        CHECK(r.done);
        CHECK(r.lives == 3);
        CHECK(r.practices == 1);
        CHECK(c.lives == 100);
        CHECK(c.practices == 3);
        CHECK(c.skips == 3);
        CHECK(c.deaths == 0);
        CHECK(c.level(1)->status == LevelStatus::Impossible);
        CHECK(c.levelsSkipped() == 0);
        CHECK(c.levelsImpossible() == 1);
        CHECK(!c.isTracked(1));
        CHECK(!c.recordDeath(1, false));
    });

    test("impossible only refunds that level, not others", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.registerLevel(2, "B", 0);
        c.recordDeath(1, false);
        c.recordDeath(2, false);
        c.recordDeath(2, false);
        c.markImpossible(2);
        CHECK(c.lives == 99);
        CHECK(c.deaths == 1);
    });

    test("impossible brings him back from 0 lives", [] {
        Challenge c;
        c.lives = 2;
        c.registerLevel(1, "A", 0);
        c.recordDeath(1, false);
        c.recordDeath(1, false);
        CHECK(c.isOver());
        CHECK(c.markImpossible(1).done);
        CHECK(c.lives == 2);
        CHECK(!c.isOver());
    });

    test("impossible works on a level never played, but not on beaten/skipped", [] {
        Challenge c;
        auto r = c.markImpossible(9, "Unplayed", 1);
        CHECK(r.done && r.lives == 0);
        CHECK(c.level(9)->status == LevelStatus::Impossible);
        CHECK(c.level(9)->name == "Unplayed");
        c.registerLevel(1, "A", 0);
        c.recordCompletion(1, {});
        CHECK(!c.markImpossible(1).done);
        c.registerLevel(2, "B", 0);
        c.skipLevel(2);
        CHECK(!c.markImpossible(2).done);
    });

    test("impossible can be undone in one step", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.recordDeath(1, false);
        c.markImpossible(1);
        CHECK(c.undo());
        CHECK(c.lives == 99);
        CHECK(c.level(1)->status == LevelStatus::Playing);
        Challenge d;
        d.markImpossible(5, "X", 0);
        CHECK(d.undo());
        CHECK(d.level(5) == nullptr);
        Challenge e;
        CHECK(e.load(d.serialize()));
    });

    test("impossible status survives save/load", [] {
        Challenge c;
        c.markImpossible(3, "Nope", 0);
        Challenge d;
        d.load(c.serialize());
        CHECK(d.level(3)->status == LevelStatus::Impossible);
    });

    test("reaching 0 lives ends the challenge", [] {
        Challenge c;
        c.lives = 1;
        c.registerLevel(1, "A", 0);
        c.takeEvents();
        CHECK(c.recordDeath(1, false));
        CHECK(c.isOver());
        CHECK(hasEvent(c.takeEvents(), EventType::ChallengeOver));
        CHECK(!c.recordDeath(1, false));
        CHECK(c.lives == 0);
        CHECK(c.nextSkipKind() == SkipKind::None);
    });

    test("undo restores the previous state", [] {
        Challenge c;
        c.registerLevel(1, "A", 0);
        c.recordDeath(1, false);
        c.recordDeath(1, false);
        CHECK(c.lives == 98);
        CHECK(c.undo());
        CHECK(c.lives == 99);
        c.skipLevel(1);
        CHECK(c.undo());
        CHECK(c.skips == 3);
        CHECK(c.level(1)->status == LevelStatus::Playing);
        CHECK(c.undo());
        CHECK(c.lives == 100);
        CHECK(!c.undo());
    });

    test("save/load round-trips the whole state", [] {
        Challenge c;
        c.registerLevel(111, "Some Level Name", 3);
        c.registerLevel(222, "Other", 1);
        c.recordDeath(111, false);
        c.recordCompletion(111, {0, 2});
        c.enterPractice(222);
        c.skipLevel(222);
        Challenge d;
        CHECK(d.load(c.serialize()));
        CHECK(d.serialize() == c.serialize());
        CHECK(d.level(111)->name == "Some Level Name");
        CHECK(d.level(111)->coinMask == 0b101);
        CHECK(d.level(222)->status == LevelStatus::Skipped);
        CHECK(d.levelsBeaten() == 1);
    });

    test("load rejects garbage and keeps a fresh challenge", [] {
        Challenge c;
        c.lives = 5;
        CHECK(!c.load("not a save"));
        CHECK(c.lives == 100);
    });

    test("level names with newlines can't corrupt the save", [] {
        Challenge c;
        c.registerLevel(1, "bad\nlives 999", 0);
        Challenge d;
        d.load(c.serialize());
        CHECK(d.lives == 100);
    });

    test("events fire for the HUD", [] {
        Challenge c;
        c.registerLevel(1, "A", 3);
        c.takeEvents();
        c.recordDeath(1, false);
        auto ev = c.takeEvents();
        CHECK(ev.size() == 1 && ev[0].type == EventType::LifeLost);
        c.recordCompletion(1, {0, 1, 2});
        ev = c.takeEvents();
        CHECK(hasEvent(ev, EventType::LevelBeaten));
        CHECK(hasEvent(ev, EventType::LivesGained));
        CHECK(hasEvent(ev, EventType::RewardEarned));
    });

    std::printf("\n%d checks passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
