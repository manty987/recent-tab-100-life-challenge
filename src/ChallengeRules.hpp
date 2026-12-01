#pragma once

// Pure rules engine for EVW's "Recent Tab 100 Life Challenge".
// No Geode / cocos dependencies, so it can be unit tested on its own
// (see tests/rules_test.cpp).
//
// RULES
//  1) 100 lives to beat as many Recent tab levels (in order) as possible
//  2) 3 skips to skip levels that are too hard
//  3) 3 practice runs: practice a level without losing lives. Once a level
//     has been paid for, practicing it again is free forever (also after
//     beating it, e.g. for a coin replay)
//  4) +1 life per coin collected; collecting all 3 coins of ONE level earns
//     a skip OR a practice run (player's choice). Coins spread over several
//     levels only give lives. Nothing is capped.
//  5) out of skips -> a level can be skipped for 10 lives; with 10 or fewer
//     lives left the skip still works but leaves him on 1 life
//  6) a beaten level may be replayed if not all of its coins were collected
//     (only coins not collected before give rewards)
//
// EXTRA: "Impossible level" - a level that can't be beaten fairly is
// thrown out: no skip is used, and every life lost on it plus the practice
// run spent on it are given back.

#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace rtc {

struct Config {
    int startLives = 100;
    int startSkips = 3;
    int startPractices = 3;
    int livesPerSkip = 10;
};

enum class LevelStatus { Playing = 0, Beaten = 1, Skipped = 2, Impossible = 3 };

struct LevelRecord {
    int id = 0;
    int order = 0;     // 1-based position in the challenge
    LevelStatus status = LevelStatus::Playing;
    int coinMask = 0;  // bit i = coin i collected in a counted completion
    int coinCount = 0; // how many user coins the level has (0-3)
    int deaths = 0;    // lives lost on this level
    bool rewardGiven = false;   // all-coins bonus already paid out
    bool practicePaid = false;  // a practice run was spent here: practice is free
    std::string name;

    int coinsCollected() const {
        int n = 0;
        for (int i = 0; i < 3; i++) n += (coinMask >> i) & 1;
        return n;
    }
    bool allCoins() const { return coinsCollected() >= coinCount; }
};

enum class EventType {
    LifeLost,
    LivesGained,
    SkipUsed,
    SkipBoughtWithLives,
    PracticeUsed,
    LevelBeaten,
    LevelSkipped,
    RewardEarned,
    RewardClaimed,
    ChallengeOver,
    ImpossibleLevel, // amount = lives given back
    StateChanged, // undo / reset / manual edit: refresh without fanfare
};

struct Event {
    EventType type;
    int amount = 0;
};

enum class SkipKind { Token, Lives, None };
enum class PracticeResult { AlreadyActive, Used, NoneLeft, NotTracked };
enum class RewardChoice { Skip, Practice };

struct ImpossibleRefund {
    bool done = false;
    int lives = 0;     // lives lost on the level, given back
    int practices = 0; // practice run spent on it, given back
};

struct CompletionResult {
    bool counted = false;  // false if the level isn't part of the challenge
    bool firstBeat = false;
    int newCoins = 0;
    int livesGained = 0;
    int rewardsEarned = 0;
};

class Challenge {
public:
    Config cfg;

    int lives = 100;
    int skips = 3;
    int practices = 3;
    int pendingRewards = 0; // earned skip-or-practice picks not yet claimed
    int totalCoins = 0;     // new coins collected over the whole challenge
    int deaths = 0;
    int currentLevel = 0;   // last challenge level opened
    std::map<int, LevelRecord> levels;

    Challenge() { reset(); }
    explicit Challenge(Config c) : cfg(c) { reset(); }

    void reset() {
        lives = cfg.startLives;
        skips = cfg.startSkips;
        practices = cfg.startPractices;
        pendingRewards = totalCoins = deaths = 0;
        currentLevel = 0;
        levels.clear();
        m_undo.clear();
        emit(EventType::StateChanged);
    }

    // ---------- queries ----------

    bool isOver() const { return lives <= 0; }

    LevelRecord const* level(int id) const {
        auto it = levels.find(id);
        return it == levels.end() ? nullptr : &it->second;
    }

    int levelsBeaten() const { return countStatus(LevelStatus::Beaten); }
    int levelsSkipped() const { return countStatus(LevelStatus::Skipped); }
    int levelsImpossible() const { return countStatus(LevelStatus::Impossible); }

    // Only a level still being played can be declared impossible (works
    // even at 0 lives, since the lives lost there come back).
    bool canMarkImpossible(int id) const {
        auto l = level(id);
        return !l || l->status == LevelStatus::Playing;
    }

    // Deaths / completions on this level affect the challenge.
    // Skipped levels are done with; a beaten level is only live again
    // while it still has coins to collect (rule 6).
    bool isTracked(int id) const {
        auto l = level(id);
        if (!l || isOver()) return false;
        if (l->status == LevelStatus::Playing) return true;
        if (l->status == LevelStatus::Beaten) return !l->allCoins();
        return false;
    }

    bool canReplay(int id) const {
        auto l = level(id);
        return l && l->status == LevelStatus::Beaten && !l->allCoins();
    }

    // Rule 3: a level that has had a practice run spent on it stays free
    // to practice for the rest of the challenge.
    bool isPracticeActive(int id) const {
        auto l = level(id);
        return l && l->practicePaid;
    }

    SkipKind nextSkipKind() const {
        if (isOver()) return SkipKind::None;
        if (skips > 0) return SkipKind::Token;
        return SkipKind::Lives;
    }

    // Lives a skip would take right now: 10, but never below 1 life left.
    int skipLifeCost() const {
        return std::clamp(lives - 1, 0, cfg.livesPerSkip);
    }

    bool canSkipLevel(int id) const {
        auto l = level(id);
        return l && l->status == LevelStatus::Playing && nextSkipKind() != SkipKind::None;
    }

    bool canClaim(RewardChoice) const { return pendingRewards > 0; }

    // ---------- actions ----------

    // A level was opened from the Recent tab. Idempotent.
    void registerLevel(int id, std::string const& name, int coinCount) {
        if (id <= 0) return;
        auto it = levels.find(id);
        if (it == levels.end()) {
            LevelRecord r;
            r.id = id;
            r.order = static_cast<int>(levels.size()) + 1;
            r.name = sanitize(name);
            r.coinCount = std::clamp(coinCount, 0, 3);
            levels[id] = r;
        }
        else {
            it->second.coinCount = std::clamp(coinCount, 0, 3);
            if (!name.empty()) it->second.name = sanitize(name);
        }
        currentLevel = id;
        emit(EventType::StateChanged);
    }

    // Rule 1 / 3. Returns true if a life was taken.
    bool recordDeath(int id, bool inPracticeMode) {
        if (!isTracked(id)) return false;
        if (inPracticeMode && isPracticeActive(id)) return false;
        snapshot();
        lives = std::max(0, lives - 1);
        deaths++;
        levels[id].deaths++;
        emit(EventType::LifeLost, 1);
        if (isOver()) emit(EventType::ChallengeOver);
        return true;
    }

    // Rule 3: entering GD practice mode on a challenge level spends a
    // practice run the first time; after that the level is free to practice.
    PracticeResult enterPractice(int id) {
        if (!isTracked(id)) return PracticeResult::NotTracked;
        if (isPracticeActive(id)) return PracticeResult::AlreadyActive;
        if (practices <= 0) return PracticeResult::NoneLeft;
        snapshot();
        practices--;
        levels[id].practicePaid = true;
        emit(EventType::PracticeUsed, 1);
        return PracticeResult::Used;
    }

    // Rules 1, 4, 6. coinIndices = which of the level's coins (0-2) were
    // collected on this run.
    CompletionResult recordCompletion(int id, std::vector<int> const& coinIndices) {
        CompletionResult res;
        if (!isTracked(id)) return res;
        snapshot();
        auto& l = levels[id];
        res.counted = true;

        if (l.status == LevelStatus::Playing) {
            l.status = LevelStatus::Beaten;
            res.firstBeat = true;
            emit(EventType::LevelBeaten, 1);
        }

        int runMask = 0;
        for (int i : coinIndices) {
            if (i >= 0 && i < 3) runMask |= 1 << i;
        }
        // A level can report fewer coins than were picked up (old data, odd
        // levels); trust what was actually collected.
        int runCount = 0;
        for (int i = 0; i < 3; i++) runCount += (runMask >> i) & 1;
        l.coinCount = std::max(l.coinCount, runCount);

        int newMask = runMask & ~l.coinMask;
        for (int i = 0; i < 3; i++) res.newCoins += (newMask >> i) & 1;
        l.coinMask |= runMask;

        if (res.newCoins > 0) {
            lives += res.newCoins;
            res.livesGained = res.newCoins;
            totalCoins += res.newCoins;
            emit(EventType::LivesGained, res.livesGained);

            // Only all 3 coins of this one level count (replays included).
            if (!l.rewardGiven && l.coinsCollected() >= 3) {
                l.rewardGiven = true;
                res.rewardsEarned = 1;
                pendingRewards++;
                emit(EventType::RewardEarned, 1);
            }
        }
        return res;
    }

    // Rules 2 and 5. Returns what paid for it (None = not allowed).
    SkipKind skipLevel(int id) {
        if (!canSkipLevel(id)) return SkipKind::None;
        snapshot();
        auto kind = nextSkipKind();
        if (kind == SkipKind::Token) {
            skips--;
            emit(EventType::SkipUsed, 1);
        }
        else {
            int cost = skipLifeCost();
            lives -= cost;
            emit(EventType::SkipBoughtWithLives, cost);
        }
        levels[id].status = LevelStatus::Skipped;
        emit(EventType::LevelSkipped, 1);
        return kind;
    }

    // Throws the level out and refunds everything it cost. Registers the
    // level first if it was never played.
    ImpossibleRefund markImpossible(int id, std::string const& name = "", int coinCount = 0) {
        ImpossibleRefund res;
        if (id <= 0 || !canMarkImpossible(id)) return res;
        snapshot();
        if (!level(id)) {
            auto keepUndo = std::move(m_undo);
            registerLevel(id, name, coinCount);
            m_undo = std::move(keepUndo);
        }
        auto& l = levels[id];
        res.done = true;
        res.lives = l.deaths;
        res.practices = l.practicePaid ? 1 : 0;
        lives += res.lives;
        deaths = std::max(0, deaths - l.deaths);
        practices += res.practices;
        l.deaths = 0;
        l.practicePaid = false;
        l.status = LevelStatus::Impossible;
        emit(EventType::ImpossibleLevel, res.lives);
        return res;
    }

    // Rule 4 reward pick. Not capped: more coins, more stuff.
    bool claimReward(RewardChoice c) {
        if (!canClaim(c)) return false;
        snapshot();
        pendingRewards--;
        if (c == RewardChoice::Skip) skips++;
        else practices++;
        emit(EventType::RewardClaimed, 1);
        return true;
    }

    // Manual correction from the tracker (undoable).
    void adjust(int& field, int delta) {
        snapshot();
        field = std::max(0, field + delta);
        emit(EventType::StateChanged);
    }

    bool canUndo() const { return !m_undo.empty(); }
    bool undo() {
        if (m_undo.empty()) return false;
        auto prev = m_undo.back();
        m_undo.pop_back();
        auto stack = std::move(m_undo);
        load(prev);
        m_undo = std::move(stack);
        emit(EventType::StateChanged);
        return true;
    }

    std::vector<Event> takeEvents() {
        std::vector<Event> out;
        out.swap(m_events);
        return out;
    }

    // ---------- persistence ----------

    std::string serialize() const {
        std::ostringstream o;
        o << "v 2\n"
          << "lives " << lives << "\n"
          << "skips " << skips << "\n"
          << "practices " << practices << "\n"
          << "pending " << pendingRewards << "\n"
          << "coins " << totalCoins << "\n"
          << "deaths " << deaths << "\n"
          << "current " << currentLevel << "\n";
        for (auto const& [id, l] : levels) {
            o << "L " << l.id << " " << l.order << " " << static_cast<int>(l.status) << " "
              << l.coinMask << " " << l.coinCount << " " << l.deaths << " "
              << (l.rewardGiven ? 1 : 0) << " " << (l.practicePaid ? 1 : 0) << " " << l.name << "\n";
        }
        return o.str();
    }

    // Returns false (and leaves a fresh challenge) if the text is unusable.
    bool load(std::string const& text) {
        Challenge fresh(cfg);
        std::istringstream in(text);
        std::string line;
        int version = 0;
        int legacyPracticeLevel = 0;
        while (std::getline(in, line)) {
            std::istringstream ls(line);
            std::string key;
            ls >> key;
            if (key == "v") ls >> version;
            else if (key == "lives") ls >> fresh.lives;
            else if (key == "skips") ls >> fresh.skips;
            else if (key == "practices") ls >> fresh.practices;
            else if (key == "pending") ls >> fresh.pendingRewards;
            else if (key == "coins") ls >> fresh.totalCoins;
            else if (key == "deaths") ls >> fresh.deaths;
            else if (key == "practiceLevel") ls >> legacyPracticeLevel; // v1
            else if (key == "current") ls >> fresh.currentLevel;
            else if (key == "L") {
                LevelRecord r;
                int status = 0, reward = 0, practice = 0;
                if (!(ls >> r.id >> r.order >> status >> r.coinMask >> r.coinCount >> r.deaths >> reward)) continue;
                if (version >= 2) ls >> practice;
                r.status = static_cast<LevelStatus>(std::clamp(status, 0, 3));
                r.rewardGiven = reward != 0;
                r.practicePaid = practice != 0;
                std::getline(ls >> std::ws, r.name);
                fresh.levels[r.id] = r;
            }
        }
        if (version <= 0) {
            *this = Challenge(cfg);
            return false;
        }
        if (auto it = fresh.levels.find(legacyPracticeLevel); it != fresh.levels.end()) {
            it->second.practicePaid = true;
        }
        lives = std::max(0, fresh.lives);
        skips = std::max(0, fresh.skips);
        practices = std::max(0, fresh.practices);
        pendingRewards = std::max(0, fresh.pendingRewards);
        totalCoins = std::max(0, fresh.totalCoins);
        deaths = std::max(0, fresh.deaths);
        currentLevel = fresh.currentLevel;
        levels = std::move(fresh.levels);
        return true;
    }

private:
    static constexpr size_t kUndoDepth = 40;
    std::vector<std::string> m_undo;
    std::vector<Event> m_events;

    void snapshot() {
        m_undo.push_back(serialize());
        if (m_undo.size() > kUndoDepth) m_undo.erase(m_undo.begin());
    }
    void emit(EventType t, int amount = 0) { m_events.push_back({t, amount}); }

    int countStatus(LevelStatus s) const {
        int n = 0;
        for (auto const& [id, l] : levels) n += l.status == s;
        return n;
    }
    static std::string sanitize(std::string s) {
        for (auto& c : s) if (c == '\n' || c == '\r') c = ' ';
        return s;
    }
};

} // namespace rtc
