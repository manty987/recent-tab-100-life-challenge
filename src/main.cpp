#include <Geode/Geode.hpp>

#include "ChallengeHUD.hpp"
#include "ChallengeManager.hpp"
#include "TrackerPopup.hpp"

using namespace geode::prelude;

// True while the level browser was last opened on the Recent tab. Levels
// opened from there become part of the challenge when first played.
static bool s_recentTabActive = false;

static int levelIDOf(GJGameLevel* level) {
    return level ? level->m_levelID.value() : 0;
}

#include <Geode/modify/LevelBrowserLayer.hpp>
class $modify(LevelBrowserLayer) {
    bool init(GJSearchObject* object) {
        if (!LevelBrowserLayer::init(object)) return false;
        s_recentTabActive = object && object->m_searchType == SearchType::Recent;
        return true;
    }
};

// Level page: the HUD sits under the back button and opens the full
// tracker when tapped (that's also where a level is skipped).
#include <Geode/modify/LevelInfoLayer.hpp>
class $modify(ChallengeLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        int id = levelIDOf(level);
        auto mgr = ChallengeManager::get();
        if (s_recentTabActive && id > 0) mgr->lastRecentLevel = id;

        bool relevant = id > 0 && (s_recentTabActive || mgr->state().level(id));
        if (!relevant || !Mod::get()->getSettingValue<bool>("show-hud")) return true;

        auto hud = ChallengeHUD::create(false, true);
        hud->setLevel(id, level->m_coins);
        float scale = std::min(ChallengeHUD::scaleFromSettings(), 1.15f);
        hud->setScale(scale);

        // Plain CCMenuItem: its touch rect is exactly its content size, and
        // the HUD fills it from the bottom-left corner.
        auto btn = CCMenuItem::create(this, menu_selector(ChallengeLevelInfoLayer::onOpenTracker));
        btn->setID("challenge-hud-button"_spr);
        CCSize size = {ChallengeHUD::kWidth * scale, ChallengeHUD::kHeight * scale};
        btn->setContentSize(size);
        btn->setAnchorPoint({.5f, .5f});
        hud->setPosition({0.f, 0.f});
        btn->addChild(hud);

        auto menu = CCMenu::create();
        menu->setID("challenge-hud-menu"_spr);
        menu->addChild(btn);
        btn->setPosition({size.width / 2, -size.height / 2});
        // useAnchorLayout=false: LevelInfoLayer lays itself out by hand;
        // attaching an AnchorLayout would re-layout every child.
        this->addChildAtPosition(menu, Anchor::TopLeft, {8.f, -46.f}, false);
        return true;
    }

    void onOpenTracker(CCObject*) {
        TrackerPopup::create(levelIDOf(m_level), m_level ? std::string(m_level->m_levelName) : "", m_level ? m_level->m_coins : 0)->show();
    }
};

#include <Geode/modify/PlayLayer.hpp>
class $modify(ChallengePlayLayer, PlayLayer) {
    struct Fields {
        bool challenge = false;    // this level is part of the run
        bool deathCounted = false; // one life per attempt, even with 2 players
        bool inPractice = false;   // practice mode already seen (and charged)
    };

    int challengeLevelID() { return levelIDOf(m_level); }

    // User coins of the level in GD's own order (left to right), so
    // "coin 2" means the same coin on every attempt (rule 6 replays).
    std::vector<GameObject*> challengeCoinObjects() {
        std::vector<GameObject*> coins;
        if (!m_objects) return coins;
        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (obj && obj->getType() == GameObjectType::UserCoin) coins.push_back(obj);
        }
        std::stable_sort(coins.begin(), coins.end(), [](GameObject* a, GameObject* b) {
            if (a->m_startPosition.x != b->m_startPosition.x) return a->m_startPosition.x < b->m_startPosition.x;
            return a->m_startPosition.y < b->m_startPosition.y;
        });
        return coins;
    }

    std::vector<int> collectedCoinIndices() {
        std::vector<int> out;
        if (!m_collectedItems) return out;
        auto coins = challengeCoinObjects();
        std::vector<GameObject*> unknown;
        // m_collectedItems is keyed by int (the object's unique id)
        for (auto [key, obj] : CCDictionaryExt<int, GameObject*>(m_collectedItems)) {
            if (!obj || obj->getType() != GameObjectType::UserCoin) continue;
            auto it = std::find(coins.begin(), coins.end(), obj);
            if (it != coins.end()) out.push_back(static_cast<int>(it - coins.begin()));
            else unknown.push_back(obj);
        }
        // Couldn't place a coin (shouldn't happen): give it a free slot so
        // it still counts.
        for (size_t i = 0; i < unknown.size(); i++) {
            for (int slot = 0; slot < 3; slot++) {
                if (std::find(out.begin(), out.end(), slot) == out.end()) { out.push_back(slot); break; }
            }
        }
        return out;
    }

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        int id = challengeLevelID();
        auto mgr = ChallengeManager::get();
        auto coins = static_cast<int>(challengeCoinObjects().size());
        if (coins == 0 && level) coins = level->m_coins;

        bool known = id > 0 && mgr->state().level(id);
        bool fromRecent = id > 0 && id == mgr->lastRecentLevel;
        if (known || fromRecent) {
            mgr->mutate([&](rtc::Challenge& s) {
                s.registerLevel(id, level ? std::string(level->m_levelName) : "", coins);
            });
        }
        m_fields->challenge = id > 0 && mgr->state().level(id);
        log::info("100LC: init levelID={} challenge={} coins={}", id, m_fields->challenge, coins);
        if (!m_fields->challenge) return true;

        if (Mod::get()->getSettingValue<bool>("show-hud")) {
            auto corner = ChallengeHUD::cornerFromSettings();
            bool top = corner == ChallengeHUD::Corner::TopLeft || corner == ChallengeHUD::Corner::TopRight;
            auto hud = ChallengeHUD::create(true, top);
            hud->setScale(ChallengeHUD::scaleFromSettings());
            hud->setLevel(id);
            // keep clear of GD's pause button
            hud->placeInCorner(corner, 34.f);
            if (m_uiLayer) m_uiLayer->addChild(hud, 100);
            else this->addChild(hud, 1000);
        }

        auto const& s = mgr->state();
        if (!s.isTracked(id)) {
            auto lvl = s.level(id);
            mgr->toast(
                s.isOver() ? "CHALLENGE OVER - NOT COUNTING"
                : lvl->status == rtc::LevelStatus::Skipped ? "SKIPPED LEVEL - NOT COUNTING"
                : lvl->status == rtc::LevelStatus::Impossible ? "IMPOSSIBLE LEVEL - NOT COUNTING"
                : "ALL COINS DONE - NOT COUNTING",
                {200, 200, 200}
            );
        }
        else if (s.canReplay(id)) {
            mgr->toast("COIN REPLAY - ONLY NEW COINS COUNT", {90, 220, 255});
        }

        // Starting from a start position is practicing too.
        if (m_isTestMode) this->onEnterPractice();
        this->syncPractice();
        this->schedule(schedule_selector(ChallengePlayLayer::onPracticeTick), .1f);
        return true;
    }

    void onEnterPractice() {
        if (!m_fields->challenge) return;
        auto mgr = ChallengeManager::get();
        auto result = mgr->mutate([&](rtc::Challenge& s) { return s.enterPractice(challengeLevelID()); });
        if (result == rtc::PracticeResult::NoneLeft) {
            mgr->toast("NO PRACTICE RUNS LEFT - DEATHS COST LIVES", {255, 90, 90});
        }
        else if (result == rtc::PracticeResult::AlreadyActive) {
            mgr->toast("PRACTICE FREE - ALREADY PAID FOR THIS LEVEL", {110, 240, 120});
        }
    }

    // GD can switch into practice mode without going through the
    // togglePracticeMode hook (seen in testing: practice deaths cost lives
    // and no practice run was taken). So instead of trusting one hook, the
    // practice flag is checked on a timer, on every reset and right before
    // any death is counted; the first time it's seen on, the run is charged.
    void syncPractice() {
        if (!m_fields->challenge) return;
        if (m_isPracticeMode && !m_fields->inPractice) {
            m_fields->inPractice = true;
            log::info("100LC: practice mode detected on levelID={}", challengeLevelID());
            this->onEnterPractice();
        }
        else if (!m_isPracticeMode) {
            m_fields->inPractice = false;
        }
    }

    void onPracticeTick(float) { this->syncPractice(); }

    void togglePracticeMode(bool practiceMode) {
        PlayLayer::togglePracticeMode(practiceMode);
        this->syncPractice();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->deathCounted = false;
        this->syncPractice();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        if (!m_fields->challenge || m_fields->deathCounted) return;
        // GD "kills" the player with a hidden anti-cheat spike at the start
        // of every attempt, and noclip calls this without dying: only a
        // player that is actually dead counts.
        if (object == m_anticheatSpike) return;
        if (!m_playerDied && !(player && player->m_isDead)) return;
        if (m_levelEndAnimationStarted || m_hasCompletedLevel) return;

        m_fields->deathCounted = true;
        // make sure a practice run is charged before judging this death
        this->syncPractice();
        bool practicing = m_isPracticeMode || m_isTestMode;
        bool lost = ChallengeManager::get()->mutate([&](rtc::Challenge& s) {
            return s.recordDeath(challengeLevelID(), practicing);
        });
        log::info("100LC: death levelID={} practicing={} lifeLost={}", challengeLevelID(), practicing, lost);
    }

    void levelComplete() {
        // read coins before GD starts tearing the run down
        auto coins = collectedCoinIndices();
        PlayLayer::levelComplete();
        m_fields->deathCounted = true; // ignore end-screen "deaths"

        if (!m_fields->challenge) return;
        if (m_isPracticeMode || m_isTestMode) {
            log::info("100LC: practice/start-pos completion - not counted");
            return;
        }
        auto res = ChallengeManager::get()->mutate([&](rtc::Challenge& s) {
            return s.recordCompletion(challengeLevelID(), coins);
        });
        log::info(
            "100LC: complete levelID={} counted={} firstBeat={} newCoins={} rewards={}",
            challengeLevelID(), res.counted, res.firstBeat, res.newCoins, res.rewardsEarned
        );
        if (res.rewardsEarned > 0) {
            // levelComplete fires mid-transition into the end screen, which
            // can steal touch priority from a popup made right now. Waiting a
            // frame lets the transition settle first.
            Loader::get()->queueInMainThread([] { showRewardPicker(); });
        }
    }
};

// Pause menu: heart button opens the tracker (claim rewards, skip, fix).
#include <Geode/modify/PauseLayer.hpp>
class $modify(ChallengePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_level || !ChallengeManager::get()->state().level(levelIDOf(pl->m_level))) return;

        auto spr = CircleButtonSprite::createWithSpriteFrameName(
            "gj_heartOn_001.png", .9f, CircleBaseColor::Pink, CircleBaseSize::Small
        );
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(ChallengePauseLayer::onOpenTracker));
        btn->setID("challenge-tracker-button"_spr);
        auto menu = CCMenu::create();
        menu->setID("challenge-menu"_spr);
        menu->addChild(btn);
        btn->setPosition({0.f, 0.f});
        this->addChildAtPosition(menu, Anchor::TopLeft, {32.f, -32.f}, false);

        if (ChallengeManager::get()->state().pendingRewards > 0) {
            spr->runAction(CCRepeatForever::create(CCSequence::create(
                CCEaseSineInOut::create(CCScaleTo::create(.5f, 1.12f)),
                CCEaseSineInOut::create(CCScaleTo::create(.5f, 1.f)),
                nullptr
            )));
        }
    }

    void onOpenTracker(CCObject*) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_level) return;
        TrackerPopup::create(levelIDOf(pl->m_level), std::string(pl->m_level->m_levelName), pl->m_level->m_coins)->show();
    }
};
