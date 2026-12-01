#include "TrackerPopup.hpp"
#include "ImpossibleBoom.hpp"

using namespace geode::prelude;

namespace {
    constexpr float kWidth = 380.f;
    constexpr float kHeight = 280.f;
    // rows, top to bottom
    constexpr float kCardY = 64.f;
    constexpr float kCardH = 70.f;
    constexpr float kLevelY = 6.f;        // level name + status box
    constexpr float kSkipX = 118.f;       // Skip sits inside the level box, right side
    constexpr float kRewardY = -30.f;     // +1 Skip / +1 Practice, only when earned
    constexpr float kImpossibleY = -42.f; // the long "launch" button, centered in its gap
    constexpr float kImpossibleWithRewardY = -56.f;
    constexpr float kArmSeconds = 4.f;    // armed Impossible disarms after this
    constexpr float kStatsY = -80.f;      // run summary strip
    constexpr float kFooterY = -110.f;
    constexpr float kChipX[5] = {-140.f, -70.f, 0.f, 70.f, 140.f};
    constexpr float kBarW = 62.f;
    constexpr ccColor3B kGreen = {110, 240, 120};
    constexpr float kCardX[4] = {-135.f, -45.f, 45.f, 135.f};

    constexpr ccColor3B kDim = {175, 175, 195};
    constexpr ccColor3B kGold = {255, 214, 70};
    constexpr ccColor3B kRed = {255, 90, 90};
    constexpr ccColor3B kAmber = {255, 196, 80};

    CCLabelBMFont* label(char const* text, float scale, CCPoint anchor = {.5f, .5f}, char const* font = "bigFont.fnt") {
        auto l = CCLabelBMFont::create(text, font);
        l->setScale(scale);
        l->setAnchorPoint(anchor);
        return l;
    }

    NineSlice* panel(CCSize size, GLubyte opacity) {
        auto p = NineSlice::create("square02_small.png");
        p->setContentSize(size);
        p->setColor({0, 0, 0});
        p->setOpacity(opacity);
        return p;
    }

    CCNode* skipIcon(float scale) {
        auto node = CCNode::create();
        for (float dx : {-4.f, 4.f}) {
            auto arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
            arrow->setFlipX(true);
            arrow->setScale(scale);
            arrow->setPosition({dx, 0.f});
            node->addChild(arrow);
        }
        return node;
    }

    CCMenuItemSpriteExtra* button(
        CCMenu* menu, char const* text, char const* bg, float scale,
        CCObject* target, SEL_MenuHandler sel, CCPoint pos, bool enabled = true
    ) {
        auto spr = ButtonSprite::create(text, "bigFont.fnt", bg, scale);
        auto btn = CCMenuItemSpriteExtra::create(spr, target, sel);
        btn->setPosition(pos);
        if (!enabled) {
            btn->setEnabled(false);
            spr->setColor({110, 110, 110});
            spr->setOpacity(170);
        }
        menu->addChild(btn);
        return btn;
    }
}

TrackerPopup* TrackerPopup::create(int levelID, std::string levelName, int levelCoins) {
    auto ret = new TrackerPopup();
    if (ret->init(levelID, std::move(levelName), levelCoins)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool TrackerPopup::init(int levelID, std::string levelName, int levelCoins) {
    if (!Popup::init(kWidth, kHeight)) return false;
    m_levelID = levelID;
    m_levelName = std::move(levelName);
    m_levelCoins = levelCoins;
    this->setTitle("100 Life Challenge", "goldFont.fnt", .8f, 18.f);

    m_menu = CCMenu::create();
    m_menu->setPosition({0.f, 0.f});
    m_mainLayer->addChildAtPosition(m_menu, Anchor::Center, {0.f, 0.f}, false);

    m_dynMenu = CCMenu::create();
    m_dynMenu->setPosition({0.f, 0.f});
    m_mainLayer->addChildAtPosition(m_dynMenu, Anchor::Center, {0.f, 0.f}, false);

    // ---- stat cards: icon, big number, caption, and a detail line ----
    char const* captions[4] = {"LIVES", "SKIPS", "PRACTICE", "BEATEN"};
    for (int i = 0; i < 4; i++) {
        float x = kCardX[i];
        m_mainLayer->addChildAtPosition(panel({82.f, kCardH}, 80), Anchor::Center, {x, kCardY}, false);

        CCNode* icon = nullptr;
        switch (i) {
            case 0: icon = CCSprite::createWithSpriteFrameName("gj_heartOn_001.png"); icon->setScale(.55f); break;
            case 1: icon = skipIcon(.3f); break;
            case 2: icon = CCSprite::createWithSpriteFrameName("GJ_practiceBtn_001.png"); icon->setScale(.24f); break;
            default: icon = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png"); icon->setScale(.6f); break;
        }
        m_mainLayer->addChildAtPosition(icon, Anchor::Center, {x, kCardY + 23.f}, false);

        m_values[i] = label("0", .6f);
        m_mainLayer->addChildAtPosition(m_values[i], Anchor::Center, {x, kCardY + 4.f}, false);

        auto cap = label(captions[i], .24f);
        cap->setColor(kDim);
        m_mainLayer->addChildAtPosition(cap, Anchor::Center, {x, kCardY - 12.f}, false);

        if (i == 0) {
            // health bar: track + fill (gold once above the starting 100)
            auto track = CCLayerColor::create({0, 0, 0, 120}, kBarW, 4.f);
            m_mainLayer->addChildAtPosition(track, Anchor::Center, {x - kBarW / 2, kCardY - 25.f}, false);
            m_livesBar = CCLayerColor::create({110, 240, 120, 255}, kBarW, 4.f);
            m_mainLayer->addChildAtPosition(m_livesBar, Anchor::Center, {x - kBarW / 2, kCardY - 25.f}, false);
            m_livesBonus = label("", .2f);
            m_livesBonus->setColor(kGold);
            m_mainLayer->addChildAtPosition(m_livesBonus, Anchor::Center, {x + 28.f, kCardY + 24.f}, false);
        }
        else {
            m_details[i] = label("", .22f);
            m_mainLayer->addChildAtPosition(m_details[i], Anchor::Center, {x, kCardY - 24.f}, false);
        }

        // manual correction steppers (Edit mode)
        if (i < 3) {
            for (int plus = 0; plus < 2; plus++) {
                auto txt = label(plus ? "+" : "-", .5f);
                auto spr = CircleButtonSprite::create(
                    txt, plus ? CircleBaseColor::Green : CircleBaseColor::Red, CircleBaseSize::Tiny
                );
                spr->setScale(.7f);
                auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(TrackerPopup::onAdjust));
                btn->setTag(i * 10 + plus);
                btn->setPosition({x + (plus ? 31.f : -31.f), kCardY + 4.f});
                m_menu->addChild(btn);
                m_editNodes.push_back(btn);
            }
        }
    }

    // ---- current level ----
    m_mainLayer->addChildAtPosition(panel({350.f, 40.f}, 80), Anchor::Center, {0.f, kLevelY}, false);
    m_levelTitle = label("", .38f, {0.f, .5f});
    m_mainLayer->addChildAtPosition(m_levelTitle, Anchor::Center, {-165.f, kLevelY + 7.f}, false);
    m_levelInfo = label("", .26f, {0.f, .5f});
    m_levelInfo->setColor(kDim);
    m_mainLayer->addChildAtPosition(m_levelInfo, Anchor::Center, {-165.f, kLevelY - 9.f}, false);

    // ---- run summary strip: icon + number + word per chip ----
    m_mainLayer->addChildAtPosition(panel({350.f, 20.f}, 60), Anchor::Center, {0.f, kStatsY}, false);
    char const* words[5] = {"DEATHS", "COINS", "SKIPPED", "IMPOSSIBLE", "LEVELS"};
    for (int i = 0; i < 5; i++) {
        CCNode* icon = nullptr;
        switch (i) {
            case 0: icon = CCSprite::createWithSpriteFrameName("miniSkull_001.png"); icon->setScale(.55f); break;
            case 1: icon = CCSprite::createWithSpriteFrameName("usercoin_small01_001.png"); icon->setScale(.8f); break;
            case 2: icon = skipIcon(.2f); break;
            case 3: {
                auto flame = CCSprite::createWithSpriteFrameName("fireShardSmall_001.png");
                flame->setScale(.5f);
                icon = flame;
                break;
            }
            default: icon = CCSprite::createWithSpriteFrameName("GJ_sRecentIcon_001.png"); icon->setScale(.6f); break;
        }
        m_mainLayer->addChildAtPosition(icon, Anchor::Center, {kChipX[i] - 26.f, kStatsY}, false);

        m_chipValues[i] = label("0", .3f, {0.f, .5f});
        m_mainLayer->addChildAtPosition(m_chipValues[i], Anchor::Center, {kChipX[i] - 18.f, kStatsY + .5f}, false);
        m_chipWords[i] = label(words[i], .17f, {0.f, .5f});
        m_chipWords[i]->setColor(kDim);
        m_mainLayer->addChildAtPosition(m_chipWords[i], Anchor::Center, {kChipX[i], kStatsY}, false);
    }


    // ---- footer ----
    button(m_menu, "Undo", "GJ_button_04.png", .55f, this, menu_selector(TrackerPopup::onUndo), {-110.f, kFooterY});
    button(m_menu, "Edit", "GJ_button_04.png", .55f, this, menu_selector(TrackerPopup::onToggleEdit), {0.f, kFooterY});
    button(m_menu, "Reset", "GJ_button_06.png", .55f, this, menu_selector(TrackerPopup::onReset), {110.f, kFooterY});

    m_cursor = ChallengeManager::get()->latestSeq();
    this->refresh();
    this->scheduleUpdate();
    return true;
}

void TrackerPopup::update(float dt) {
    auto mgr = ChallengeManager::get();
    if (mgr->latestSeq() != m_cursor) {
        m_cursor = mgr->latestSeq();
        m_armed = false;
        this->refresh();
        return;
    }
    if (m_armed) {
        m_armLeft -= dt;
        if (m_armLeft <= 0.f) {
            m_armed = false;
            m_actionsDirty = true;
        }
    }
    // Buttons are never rebuilt inside their own click handler.
    if (m_actionsDirty) {
        m_actionsDirty = false;
        this->rebuildActions();
    }
}

void TrackerPopup::refresh() {
    auto const& s = ChallengeManager::get()->state();

    // lives: number + health bar (gold overflow above the starting 100)
    auto livesColor = s.lives <= 10 ? kRed : s.lives <= 30 ? kAmber : kGreen;
    m_values[0]->setString(std::to_string(s.lives).c_str());
    m_values[0]->setColor(s.lives <= 10 ? kRed : s.lives <= 30 ? kAmber : ccColor3B{255, 255, 255});
    float frac = std::clamp(s.lives / static_cast<float>(s.cfg.startLives), 0.f, 1.f);
    m_livesBar->setContentSize({std::max(kBarW * frac, s.lives > 0 ? 1.f : 0.f), 4.f});
    m_livesBar->setColor(s.lives > s.cfg.startLives ? kGold : livesColor);
    int bonus = s.lives - s.cfg.startLives;
    m_livesBonus->setString(bonus > 0 ? fmt::format("+{}", bonus).c_str() : "");

    // skips: used so far, or the life price once they're gone
    m_values[1]->setString(std::to_string(s.skips).c_str());
    if (s.skips > 0) {
        m_details[1]->setString(fmt::format("{} USED", s.levelsSkipped()).c_str());
        m_details[1]->setColor(kDim);
    }
    else if (s.nextSkipKind() == rtc::SkipKind::Lives) {
        m_details[1]->setString(fmt::format("NEXT: -{} LIVES", s.skipLifeCost()).c_str());
        m_details[1]->setColor(kAmber);
    }
    else {
        m_details[1]->setString("NONE LEFT");
        m_details[1]->setColor(kRed);
    }

    // practice: how many levels are free to practice
    int freeLevels = 0;
    for (auto const& [id, l] : s.levels) freeLevels += l.practicePaid && s.isTracked(id);
    m_values[2]->setString(std::to_string(s.practices).c_str());
    m_details[2]->setString(freeLevels > 0
        ? fmt::format("FREE ON {} LVL{}", freeLevels, freeLevels == 1 ? "" : "S").c_str()
        : (s.practices > 0 ? "READY" : "NONE LEFT"));
    m_details[2]->setColor(freeLevels > 0 ? kGreen : s.practices > 0 ? kDim : kRed);

    // beaten: success rate over levels that are finished either way
    int beaten = s.levelsBeaten();
    int decided = beaten + s.levelsSkipped() + s.levelsImpossible();
    m_values[3]->setString(std::to_string(beaten).c_str());
    m_details[3]->setString(decided > 0
        ? fmt::format("{}% OF {}", beaten * 100 / decided, decided).c_str()
        : "NONE YET");
    m_details[3]->setColor(kDim);
    for (int i = 1; i < 4; i++) m_details[i]->limitLabelWidth(76.f, .22f, .1f);

    // run summary strip
    int chips[5] = {s.deaths, s.totalCoins, s.levelsSkipped(), s.levelsImpossible(), static_cast<int>(s.levels.size())};
    for (int i = 0; i < 5; i++) {
        m_chipValues[i]->setString(std::to_string(chips[i]).c_str());
        // the word follows right after the number, whatever its width
        m_chipWords[i]->setPositionX(m_chipValues[i]->getPositionX() + m_chipValues[i]->getScaledContentSize().width + 3.f);
        m_chipWords[i]->limitLabelWidth(36.f, .17f, .1f);
    }

    for (auto n : m_editNodes) n->setVisible(m_editMode);

    // current level box
    auto lvl = s.level(m_levelID);
    if (m_levelID <= 0) {
        m_levelTitle->setString("No level selected");
        m_levelInfo->setString("Open a level from the Recent tab");
    }
    else {
        auto name = lvl && !lvl->name.empty() ? lvl->name : m_levelName;
        auto num = lvl ? lvl->order : static_cast<int>(s.levels.size()) + 1;
        m_levelTitle->setString(fmt::format("#{}  {}", num, name).c_str());
        m_levelTitle->limitLabelWidth(220.f, .38f, .15f);

        std::string info;
        if (!lvl) {
            info = fmt::format("Not started  -  {} coin{}", m_levelCoins, m_levelCoins == 1 ? "" : "s");
        }
        else {
            auto coins = fmt::format("coins {}/{}", lvl->coinsCollected(), lvl->coinCount);
            switch (lvl->status) {
                case rtc::LevelStatus::Playing:
                    info = fmt::format("Playing  -  {} death{}  -  {}", lvl->deaths, lvl->deaths == 1 ? "" : "s", coins);
                    break;
                case rtc::LevelStatus::Beaten:
                    info = s.canReplay(lvl->id)
                        ? fmt::format("Beaten  -  {}  -  replay allowed", coins)
                        : fmt::format("Beaten  -  {}", lvl->coinCount ? "all coins" : "no coins");
                    break;
                case rtc::LevelStatus::Skipped:
                    info = "Skipped";
                    break;
                case rtc::LevelStatus::Impossible:
                    info = "Impossible  -  skipped for free, everything refunded";
                    break;
            }
            if (s.isPracticeActive(lvl->id)) info += "  -  practice free";
        }
        m_levelInfo->setString(info.c_str());
        m_levelInfo->limitLabelWidth(220.f, .26f, .1f);
    }


    this->rebuildActions();
}

void TrackerPopup::rebuildActions() {
    m_dynMenu->removeAllChildrenWithCleanup(true);
    auto const& s = ChallengeManager::get()->state();
    auto lvl = s.level(m_levelID);
    bool rewards = s.pendingRewards > 0;

    // Skip: always "Skip", says what it costs; greyed out when it can't be used
    if (m_levelID > 0) {
        bool playable = !lvl || lvl->status == rtc::LevelStatus::Playing;
        auto kind = s.nextSkipKind();
        std::string text = "Skip";
        if (kind == rtc::SkipKind::Token) text = fmt::format("Skip ({} left)", s.skips);
        else if (kind == rtc::SkipKind::Lives) text = fmt::format("Skip (-{} lives)", s.skipLifeCost());
        bool enabled = playable && kind != rtc::SkipKind::None;
        button(
            m_dynMenu, text.c_str(), kind == rtc::SkipKind::Lives ? "GJ_button_05.png" : "GJ_button_01.png", .42f,
            this, menu_selector(TrackerPopup::onSkipLevel), {kSkipX, kLevelY}, enabled
        );
    }

    // earned skip-or-practice picks sit on the same row
    if (rewards) {
        button(m_dynMenu, "+1 Skip", "GJ_button_02.png", .42f, this, menu_selector(TrackerPopup::onClaimSkip),
            {-55.f, kRewardY});
        button(m_dynMenu, "+1 Practice", "GJ_button_02.png", .42f, this, menu_selector(TrackerPopup::onClaimPractice),
            {55.f, kRewardY});
    }

    // Impossible: long "launch" button. First press arms it, second fires.
    if (m_levelID > 0) {
        bool enabled = s.canMarkImpossible(m_levelID);
        if (!enabled) m_armed = false;
        char const* caption = m_armed ? "!! CONFIRM IMPOSSIBLE !!" : "IMPOSSIBLE LEVEL";
        auto spr = ButtonSprite::create(caption, 300, 300, .5f, true, "goldFont.fnt", "GJ_button_06.png");
        spr->setScale(.85f);

        // flames on each end: a gentle flicker while safe, roaring when armed
        auto size = spr->getContentSize();
        for (int side = 0; side < 2; side++) {
            float x = side ? size.width - 18.f : 18.f;
            float base = m_armed ? .62f : .5f;
            float speed = m_armed ? .07f : .16f;
            auto flame = CCSprite::createWithSpriteFrameName("fireShardBig_001.png");
            flame->setScale(base);
            flame->setFlipX(side == 1);
            flame->setPosition({x, size.height / 2 + 2.f});
            spr->addChild(flame, 5);
            // flicker: uneven stretch + sway (mirrored per side)
            flame->runAction(CCRepeatForever::create(CCSequence::create(
                CCSpawn::create(CCScaleTo::create(speed, base * 1.08f, base * 1.18f), CCRotateTo::create(speed, side ? -6.f : 6.f), nullptr),
                CCSpawn::create(CCScaleTo::create(speed, base * .96f, base * .92f), CCRotateTo::create(speed, side ? 4.f : -4.f), nullptr),
                CCSpawn::create(CCScaleTo::create(speed, base * 1.03f, base * 1.1f), CCRotateTo::create(speed, 0.f), nullptr),
                nullptr
            )));
            if (m_armed) {
                flame->runAction(CCRepeatForever::create(CCSequence::create(
                    CCTintTo::create(speed * 2, 255, 255, 140), CCTintTo::create(speed * 2, 255, 255, 255), nullptr
                )));
            }
        }

        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(TrackerPopup::onImpossible));
        btn->setPosition({0.f, rewards ? kImpossibleWithRewardY : kImpossibleY});
        if (!enabled) {
            btn->setEnabled(false);
            spr->setColor({110, 110, 110});
            spr->setOpacity(150);
        }
        else if (m_armed) {
            // flashing warning while armed
            spr->runAction(CCRepeatForever::create(CCSequence::create(
                CCTintTo::create(.18f, 255, 120, 120), CCTintTo::create(.18f, 255, 255, 255), nullptr
            )));
            btn->runAction(CCRepeatForever::create(CCSequence::create(
                CCEaseSineInOut::create(CCScaleTo::create(.25f, 1.04f)),
                CCEaseSineInOut::create(CCScaleTo::create(.25f, 1.f)),
                nullptr
            )));
        }
        m_dynMenu->addChild(btn);
    }
}

void TrackerPopup::onAdjust(CCObject* sender) {
    int tag = sender->getTag();
    int field = tag / 10;
    int delta = (tag % 10) ? 1 : -1;
    ChallengeManager::get()->mutate([&](rtc::Challenge& s) {
        s.adjust(field == 0 ? s.lives : field == 1 ? s.skips : s.practices, delta);
    });
}

void TrackerPopup::onSkipLevel(CCObject*) {
    auto const& s = ChallengeManager::get()->state();
    auto kind = s.nextSkipKind();
    std::string body = kind == rtc::SkipKind::Token
        ? fmt::format("Use <cy>1 of your {} skips</c> on this level?", s.skips)
        : fmt::format(
            "You're out of skips. Skipping costs <cr>{} lives</c> ({} -> {}).",
            s.skipLifeCost(), s.lives, s.lives - s.skipLifeCost()
        );
    int id = m_levelID;
    auto name = m_levelName;
    int coins = m_levelCoins;
    createQuickPopup("Skip Level?", body, "Cancel", "Skip", [id, name, coins](FLAlertLayer*, bool yes) {
        if (!yes) return;
        ChallengeManager::get()->mutate([&](rtc::Challenge& s) {
            if (!s.level(id)) s.registerLevel(id, name, coins);
            s.skipLevel(id);
        });
    });
}

void TrackerPopup::onImpossible(CCObject*) {
    // step 1: arm
    if (!m_armed) {
        m_armed = true;
        m_armLeft = kArmSeconds;
        m_actionsDirty = true;
        FMODAudioEngine::sharedEngine()->playEffect("counter003.ogg");
        return;
    }
    // step 2: launch. Done next frame so this button isn't destroyed while
    // it's still handling its own click.
    m_armed = false;
    int id = m_levelID;
    auto name = m_levelName;
    int coins = m_levelCoins;
    Ref<TrackerPopup> self = this;
    Loader::get()->queueInMainThread([self, id, name, coins] {
        auto res = ChallengeManager::get()->mutate([&](rtc::Challenge& s) {
            return s.markImpossible(id, name, coins);
        });
        if (!res.done) return;
        // get the tracker out of the way so the boom is seen full screen
        self->onClose(nullptr);
        ImpossibleBoom::play(res.lives, res.practices);
    });
}

void TrackerPopup::onClaimSkip(CCObject*) {
    ChallengeManager::get()->mutate([](rtc::Challenge& s) { s.claimReward(rtc::RewardChoice::Skip); });
}

void TrackerPopup::onClaimPractice(CCObject*) {
    ChallengeManager::get()->mutate([](rtc::Challenge& s) { s.claimReward(rtc::RewardChoice::Practice); });
}

void TrackerPopup::onUndo(CCObject*) {
    bool undone = ChallengeManager::get()->mutate([](rtc::Challenge& s) { return s.undo(); });
    if (!undone) {
        Notification::create("Nothing to undo", NotificationIcon::Info, 1.2f)->show();
    }
}

void TrackerPopup::onToggleEdit(CCObject*) {
    m_editMode = !m_editMode;
    for (auto n : m_editNodes) n->setVisible(m_editMode);
}

void TrackerPopup::onReset(CCObject*) {
    createQuickPopup(
        "Reset Challenge?",
        "Back to <cr>100 lives</c>, <cy>3 skips</c>, <cg>3 practice runs</c> and no levels. "
        "This can't be undone.",
        "Cancel", "Reset",
        [](FLAlertLayer*, bool yes) {
            if (yes) ChallengeManager::get()->mutate([](rtc::Challenge& s) { s.reset(); });
        }
    );
}

void showRewardPicker() {
    auto mgr = ChallengeManager::get();
    auto const& s = mgr->state();
    if (s.pendingRewards <= 0) return;

    // If the popup is closed without picking, the reward stays pending and
    // can be claimed later from the tracker.
    createQuickPopup(
        "All 3 Coins!",
        "You earned a reward. Take a <cy>skip</c> or a <cg>practice run</c>?",
        "+1 Skip", "+1 Practice",
        [](FLAlertLayer*, bool practice) {
            ChallengeManager::get()->mutate([&](rtc::Challenge& s) {
                s.claimReward(practice ? rtc::RewardChoice::Practice : rtc::RewardChoice::Skip);
            });
        }
    );
}
