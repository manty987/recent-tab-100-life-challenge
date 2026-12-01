#include "ChallengeHUD.hpp"

using namespace geode::prelude;

namespace {
    constexpr float kRow1 = 29.f;
    constexpr float kRow2 = 12.f;
    constexpr float kLivesScale = .5f;
    constexpr float kSmallValueScale = .42f;
    constexpr float kRow2Scale = .3f;
    constexpr int kPunchTag = 0x100c;
    constexpr int kPulseTag = 0x100d;

    constexpr ccColor3B kWhite = {255, 255, 255};
    constexpr ccColor3B kDim = {150, 150, 170};
    constexpr ccColor3B kRed = {255, 80, 80};
    constexpr ccColor3B kAmber = {255, 196, 80};
    constexpr ccColor3B kGreen = {110, 240, 120};
    constexpr ccColor3B kGold = {255, 214, 70};
    constexpr ccColor3B kCyan = {90, 220, 255};
    constexpr ccColor3B kGray = {170, 170, 170};
    constexpr ccColor3B kCoinOff = {55, 55, 65};

    CCLabelBMFont* makeLabel(char const* text, float scale, CCPoint anchor) {
        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(scale);
        l->setAnchorPoint(anchor);
        return l;
    }

    void cascade(CCNodeRGBA* n) {
        n->setCascadeOpacityEnabled(true);
        n->setCascadeColorEnabled(false);
    }
}

ChallengeHUD* ChallengeHUD::create(bool gameplay, bool pillsBelow) {
    auto ret = new ChallengeHUD();
    if (ret->init(gameplay, pillsBelow)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

ChallengeHUD::Corner ChallengeHUD::cornerFromSettings() {
    auto v = Mod::get()->getSettingValue<std::string>("hud-position");
    if (v == "Top Right") return Corner::TopRight;
    if (v == "Bottom Left") return Corner::BottomLeft;
    if (v == "Bottom Right") return Corner::BottomRight;
    return Corner::TopLeft;
}

float ChallengeHUD::scaleFromSettings() {
    return static_cast<float>(Mod::get()->getSettingValue<double>("hud-scale"));
}

bool ChallengeHUD::init(bool gameplay, bool pillsBelow) {
    if (!CCNodeRGBA::init()) return false;
    m_gameplay = gameplay;
    m_pillsBelow = pillsBelow;
    this->setID("challenge-hud"_spr);
    this->setContentSize({kWidth, kHeight});
    this->setAnchorPoint({0.f, 0.f});
    cascade(this);

    m_bg = NineSlice::create("square02_small.png");
    m_bg->setContentSize({kWidth, kHeight});
    m_bg->setAnchorPoint({0.f, 0.f});
    m_bg->setColor({0, 0, 0});
    m_bg->setOpacity(125);
    this->addChild(m_bg, -1);

    // Row 1: lives
    m_heart = CCSprite::createWithSpriteFrameName("gj_heartOn_001.png");
    m_heart->setScale(.55f);
    m_heart->setPosition({13.f, kRow1});
    this->addChild(m_heart);

    m_lives = makeLabel("100", kLivesScale, {0.f, .5f});
    m_lives->setPosition({24.f, kRow1});
    this->addChild(m_lives);

    // Row 1: skips (">>" made of two GD arrows)
    auto skipIcon = CCNodeRGBA::create();
    cascade(skipIcon);
    for (float dx : {-3.5f, 3.5f}) {
        auto arrow = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
        arrow->setFlipX(true);
        arrow->setScale(.27f);
        arrow->setPosition({dx, 0.f});
        skipIcon->addChild(arrow);
    }
    skipIcon->setPosition({80.f, kRow1});
    m_skipIcon = skipIcon;
    this->addChild(skipIcon);

    m_skips = makeLabel("3", kSmallValueScale, {0.f, .5f});
    m_skips->setPosition({89.f, kRow1});
    this->addChild(m_skips);

    // Row 1: practice runs
    m_practiceIcon = CCSprite::createWithSpriteFrameName("GJ_practiceBtn_001.png");
    m_practiceIcon->setScale(.2f);
    m_practiceIcon->setPosition({117.f, kRow1});
    this->addChild(m_practiceIcon);

    m_practices = makeLabel("3", kSmallValueScale, {0.f, .5f});
    m_practices->setPosition({126.f, kRow1});
    this->addChild(m_practices);

    // Row 2: level number, levels beaten, coins of this level
    m_levelLabel = makeLabel("LEVEL -", kRow2Scale, {0.f, .5f});
    m_levelLabel->setColor(kDim);
    m_levelLabel->setPosition({8.f, kRow2});
    this->addChild(m_levelLabel);

    m_beatenIcon = CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
    m_beatenIcon->setScale(.42f);
    m_beatenIcon->setPosition({72.f, kRow2});
    this->addChild(m_beatenIcon);

    m_beaten = makeLabel("0", kRow2Scale, {0.f, .5f});
    m_beaten->setPosition({79.f, kRow2});
    this->addChild(m_beaten);

    for (int i = 0; i < 3; i++) {
        m_coins[i] = CCSprite::createWithSpriteFrameName("usercoin_small01_001.png");
        m_coins[i]->setScale(.78f);
        m_coins[i]->setPosition({118.f + i * 11.f, kRow2});
        this->addChild(m_coins[i]);
    }

    m_status = makePill("", kWhite, &m_statusLabel);
    m_status->setVisible(false);
    this->addChild(m_status, 2);

    m_toast = makePill("", kWhite, &m_toastLabel);
    m_toast->setVisible(false);
    this->addChild(m_toast, 3);

    m_cursor = ChallengeManager::get()->latestSeq();
    this->refresh();
    this->scheduleUpdate();
    return true;
}

CCNode* ChallengeHUD::makePill(std::string const& text, ccColor3B color, CCLabelBMFont** outLabel) {
    auto pill = CCNodeRGBA::create();
    cascade(pill);
    pill->setAnchorPoint({.5f, .5f});

    auto bg = NineSlice::create("square02_small.png");
    bg->setColor({0, 0, 0});
    bg->setOpacity(150);
    bg->setID("bg");
    pill->addChild(bg, -1);

    auto label = makeLabel(text.c_str(), .27f, {.5f, .5f});
    pill->addChild(label);
    *outLabel = label;

    setPill(pill, label, text, color);
    return pill;
}

void ChallengeHUD::setPill(CCNode* pill, CCLabelBMFont* label, std::string const& text, ccColor3B color) {
    label->setString(text.c_str());
    label->setColor(color);
    auto w = label->getScaledContentSize().width + 12.f;
    CCSize size = {std::max(w, 30.f), 13.f};
    pill->setContentSize(size);
    label->setPosition({size.width / 2, size.height / 2});
    if (auto bg = static_cast<NineSlice*>(pill->getChildByID("bg"))) {
        bg->setContentSize(size);
        bg->setPosition({size.width / 2, size.height / 2});
    }
}

void ChallengeHUD::setLevel(int levelID, int previewCoins) {
    m_levelID = levelID;
    m_previewCoins = std::clamp(previewCoins, 0, 3);
    this->refresh();
}

void ChallengeHUD::placeInCorner(Corner corner, float topRightInset) {
    auto win = CCDirector::get()->getWinSize();
    float s = this->getScale();
    float w = kWidth * s, h = kHeight * s;
    constexpr float m = 6.f;
    switch (corner) {
        case Corner::TopLeft: this->setPosition({m, win.height - m - h}); break;
        case Corner::TopRight: this->setPosition({win.width - m - w - topRightInset, win.height - m - h}); break;
        case Corner::BottomLeft: this->setPosition({m, m}); break;
        case Corner::BottomRight: this->setPosition({win.width - m - w, m}); break;
    }
}

void ChallengeHUD::refresh() {
    auto const& s = ChallengeManager::get()->state();
    auto lvl = s.level(m_levelID);

    // Lives, colored by danger
    m_lives->setString(std::to_string(s.lives).c_str());
    m_lives->setColor(s.lives <= 10 ? kRed : s.lives <= 30 ? kAmber : kWhite);

    bool lowLives = s.lives > 0 && s.lives <= 10;
    if (lowLives != m_lowLivesPulse) {
        m_lowLivesPulse = lowLives;
        m_heart->stopActionByTag(kPulseTag);
        m_heart->setScale(.55f);
        if (lowLives) {
            auto pulse = CCRepeatForever::create(CCSequence::create(
                CCEaseSineInOut::create(CCScaleTo::create(.45f, .66f)),
                CCEaseSineInOut::create(CCScaleTo::create(.45f, .55f)),
                nullptr
            ));
            pulse->setTag(kPulseTag);
            m_heart->runAction(pulse);
        }
    }

    // Skips: when they're gone, show the life price in its place
    // (10, or down to 1 life when he has 10 or fewer)
    if (s.skips > 0) {
        m_skips->setString(std::to_string(s.skips).c_str());
        m_skips->setColor(kWhite);
        m_skips->setScale(kSmallValueScale);
    }
    else {
        bool forLives = s.nextSkipKind() == rtc::SkipKind::Lives;
        m_skips->setString(forLives ? fmt::format("-{}", s.skipLifeCost()).c_str() : "0");
        m_skips->setColor(forLives ? kAmber : kGray);
        m_skips->setScale(.34f);
    }
    m_skipIcon->setOpacity(s.nextSkipKind() != rtc::SkipKind::None ? 255 : 110);

    m_practices->setString(std::to_string(s.practices).c_str());
    m_practices->setColor(s.practices > 0 ? kWhite : kGray);
    m_practiceIcon->setOpacity(s.practices > 0 ? 255 : 110);

    // Row 2
    if (lvl) m_levelLabel->setString(fmt::format("LEVEL {}", lvl->order).c_str());
    else if (m_levelID > 0) m_levelLabel->setString(fmt::format("NEXT {}", s.levels.size() + 1).c_str());
    else m_levelLabel->setString(fmt::format("LEVEL {}", s.levels.size()).c_str());
    m_beaten->setString(std::to_string(s.levelsBeaten()).c_str());

    int coinCount = lvl ? lvl->coinCount : m_previewCoins;
    int mask = lvl ? lvl->coinMask : 0;
    for (int i = 0; i < 3; i++) {
        // right-align the coins the level actually has
        bool shown = i >= 3 - coinCount;
        int coinIndex = i - (3 - coinCount);
        m_coins[i]->setVisible(shown);
        if (shown) {
            bool got = (mask >> coinIndex) & 1;
            m_coins[i]->setColor(got ? kWhite : kCoinOff);
        }
    }

    // Status pill: the single most important thing right now
    std::string status;
    ccColor3B color = kWhite;
    if (s.isOver()) { status = "CHALLENGE OVER"; color = kRed; }
    else if (s.pendingRewards > 0) {
        status = m_gameplay ? "REWARD READY - PAUSE TO PICK" : "REWARD READY - TAP TO PICK";
        color = kGold;
    }
    else if (lvl && s.canReplay(lvl->id)) {
        status = fmt::format("COIN REPLAY  {}/{}", lvl->coinsCollected(), lvl->coinCount);
        if (s.isPracticeActive(lvl->id)) status += "  -  PRACTICE FREE";
        color = kCyan;
    }
    else if (lvl && lvl->status == rtc::LevelStatus::Playing && s.isPracticeActive(lvl->id)) {
        status = "PRACTICE FREE ON THIS LEVEL";
        color = kGreen;
    }
    else if (lvl && lvl->status == rtc::LevelStatus::Beaten) { status = "LEVEL DONE"; color = kGreen; }
    else if (lvl && lvl->status == rtc::LevelStatus::Skipped) { status = "SKIPPED"; color = kGray; }
    else if (lvl && lvl->status == rtc::LevelStatus::Impossible) { status = "IMPOSSIBLE LEVEL"; color = kRed; }

    m_status->setVisible(!status.empty());
    if (!status.empty()) {
        setPill(m_status, m_statusLabel, status, color);
        m_status->setPosition({kWidth / 2, m_pillsBelow ? -9.f : kHeight + 9.f});
    }

    bool rewardPulse = s.pendingRewards > 0 && !s.isOver();
    if (rewardPulse != m_rewardPulse) {
        m_rewardPulse = rewardPulse;
        m_statusLabel->stopActionByTag(kPulseTag);
        m_statusLabel->setOpacity(255);
        if (rewardPulse) {
            auto pulse = CCRepeatForever::create(CCSequence::create(
                CCFadeTo::create(.5f, 120), CCFadeTo::create(.5f, 255), nullptr
            ));
            pulse->setTag(kPulseTag);
            m_statusLabel->runAction(pulse);
        }
    }

    // Base opacity
    float opacity = static_cast<float>(Mod::get()->getSettingValue<int64_t>("hud-opacity"));
    bool fade = m_gameplay && Mod::get()->getSettingValue<bool>("hud-fade-while-playing");
    m_targetOpacity = fade ? opacity * .45f : opacity;
}

void ChallengeHUD::update(float dt) {
    m_time += dt;
    auto mgr = ChallengeManager::get();
    if (mgr->latestSeq() != m_cursor) {
        for (auto const& e : mgr->since(m_cursor)) this->handle(e);
        this->refresh();
    }

    // one message at a time; follow the status pill if it appears/vanishes
    if (!m_toastQueue.empty() && m_time >= m_toastFreeAt) this->playNextToast();
    if (m_toast->isVisible()) m_toast->setPositionY(toastY());

    float target = m_targetOpacity;
    if (m_highlightLeft > 0.f) {
        m_highlightLeft -= dt;
        target = static_cast<float>(Mod::get()->getSettingValue<int64_t>("hud-opacity"));
    }
    // ease toward the target (fast in, slow out)
    float rate = target > m_opacity ? 12.f : 3.f;
    m_opacity += (target - m_opacity) * std::min(1.f, dt * rate);
    this->setOpacity(static_cast<GLubyte>(std::clamp(m_opacity, 0.f, 255.f)));
}

void ChallengeHUD::handle(ChallengeManager::Entry const& e) {
    if (e.isToast) {
        showToast(e.toast.text, e.toast.color);
        return;
    }
    using rtc::EventType;
    auto amount = e.event.amount;
    switch (e.event.type) {
        case EventType::LifeLost:
            floatText(m_lives, fmt::format("-{}", amount), kRed);
            punch(m_lives, kLivesScale);
            flashHeart(kRed, true);
            highlight();
            break;
        case EventType::LivesGained:
            floatText(m_lives, fmt::format("+{}", amount), kGreen);
            punch(m_lives, kLivesScale);
            flashHeart(kGreen, false);
            highlight(3.5f);
            break;
        case EventType::SkipUsed:
            floatText(m_skips, "-1", kAmber);
            punch(m_skips, kSmallValueScale);
            showToast("LEVEL SKIPPED", kAmber);
            highlight();
            break;
        case EventType::SkipBoughtWithLives:
            floatText(m_lives, fmt::format("-{}", amount), kRed);
            punch(m_lives, kLivesScale);
            flashHeart(kRed, true);
            showToast(fmt::format("SKIPPED FOR {} LIVES", amount), kAmber);
            highlight();
            break;
        case EventType::PracticeUsed:
            floatText(m_practices, "-1", kGreen);
            punch(m_practices, kSmallValueScale);
            showToast("PRACTICE RUN USED - NO LIVES LOST", kGreen);
            highlight();
            break;
        case EventType::LevelBeaten:
            punch(m_beaten, kRow2Scale);
            showToast("LEVEL BEATEN!", kGreen);
            highlight(3.5f);
            break;
        case EventType::RewardEarned:
            showToast("ALL COINS! +1 SKIP OR PRACTICE", kGold);
            highlight(4.f);
            break;
        case EventType::RewardClaimed:
            punch(m_skips, kSmallValueScale);
            punch(m_practices, kSmallValueScale);
            highlight();
            break;
        case EventType::ChallengeOver:
            showToast("OUT OF LIVES - CHALLENGE OVER", kRed);
            highlight(6.f);
            break;
        case EventType::ImpossibleLevel:
            if (amount > 0) {
                floatText(m_lives, fmt::format("+{}", amount), kGreen);
                punch(m_lives, kLivesScale);
                flashHeart(kGreen, false);
            }
            punch(m_practices, kSmallValueScale);
            highlight(4.f);
            break;
        case EventType::LevelSkipped:
        case EventType::StateChanged:
            break;
    }
}

void ChallengeHUD::punch(CCNode* node, float baseScale) {
    node->stopActionByTag(kPunchTag);
    node->setScale(baseScale * 1.35f);
    auto a = CCEaseBackOut::create(CCScaleTo::create(.3f, baseScale));
    a->setTag(kPunchTag);
    node->runAction(a);
}

void ChallengeHUD::floatText(CCNode* anchor, std::string const& text, ccColor3B color) {
    // Several changes to the same counter at once ("+3" then "-10") are
    // staggered instead of drawn on top of each other.
    constexpr float spacing = .45f;
    float& freeAt = m_floatFreeAt[anchor];
    float delay = std::max(0.f, freeAt - m_time);
    freeAt = m_time + delay + spacing;

    auto label = makeLabel(text.c_str(), .36f, {0.f, .5f});
    label->setColor(color);
    auto start = anchor->getPosition() + CCPoint{anchor->getScaledContentSize().width + 3.f, 0.f};
    label->setPosition(start);
    label->setVisible(delay <= 0.f);
    this->addChild(label, 5);
    label->runAction(CCSequence::create(
        CCDelayTime::create(delay),
        CCShow::create(),
        CCSpawn::create(
            CCEaseOut::create(CCMoveBy::create(.9f, {0.f, 14.f}), 2.f),
            CCSequence::create(CCDelayTime::create(.45f), CCFadeOut::create(.45f), nullptr),
            nullptr
        ),
        CCRemoveSelf::create(),
        nullptr
    ));
}

void ChallengeHUD::flashHeart(ccColor3B color, bool shake) {
    m_heart->stopActionByTag(kPunchTag);
    m_heart->setColor(color);
    auto seq = CCSequence::create(CCDelayTime::create(.08f), CCTintTo::create(.35f, 255, 255, 255), nullptr);
    seq->setTag(kPunchTag);
    m_heart->runAction(seq);
    if (shake) {
        m_heart->setPosition({13.f, kRow1});
        m_heart->runAction(CCSequence::create(
            CCMoveBy::create(.03f, {2.f, 0.f}),
            CCMoveBy::create(.06f, {-4.f, 0.f}),
            CCMoveBy::create(.06f, {4.f, 0.f}),
            CCMoveBy::create(.03f, {-2.f, 0.f}),
            nullptr
        ));
    }
}

void ChallengeHUD::showToast(std::string const& text, ccColor3B color) {
    // Drop an exact repeat that's already waiting (e.g. two identical hints).
    for (auto const& [queued, c] : m_toastQueue) {
        if (queued == text) return;
    }
    m_toastQueue.emplace_back(text, color);
}

float ChallengeHUD::toastY() const {
    // Sits under (or over) the status pill when one is showing.
    float slot = m_status->isVisible() ? 1.f : 0.f;
    return m_pillsBelow ? -9.f - slot * 16.f : kHeight + 9.f + slot * 16.f;
}

void ChallengeHUD::playNextToast() {
    auto [text, color] = m_toastQueue.front();
    m_toastQueue.pop_front();

    // Shorter hold when more messages are waiting, so the queue never lags
    // far behind what's happening.
    float hold = m_toastQueue.empty() ? 2.2f : 1.3f;
    constexpr float fadeIn = .15f, fadeOut = .3f, gap = .12f;
    m_toastFreeAt = m_time + fadeIn + hold + fadeOut + gap;

    setPill(m_toast, m_toastLabel, text, color);
    m_toast->stopAllActions();
    m_toast->setVisible(true);
    m_toast->setPosition({kWidth / 2, toastY()});
    m_toast->setScale(.85f);
    static_cast<CCNodeRGBA*>(m_toast)->setOpacity(0);
    m_toast->runAction(CCSequence::create(
        CCSpawn::create(CCFadeIn::create(fadeIn), CCEaseBackOut::create(CCScaleTo::create(.25f, 1.f)), nullptr),
        CCDelayTime::create(hold),
        CCFadeOut::create(fadeOut),
        CCHide::create(),
        nullptr
    ));
    // keep the HUD lit while the message is up
    highlight(fadeIn + hold + fadeOut);
}

void ChallengeHUD::highlight(float seconds) {
    m_highlightLeft = std::max(m_highlightLeft, seconds);
}
