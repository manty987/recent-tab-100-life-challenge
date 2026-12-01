#include "ImpossibleBoom.hpp"

#include <cmath>
#include <random>

using namespace geode::prelude;

namespace {
    constexpr float kPi = 3.14159265f;
    constexpr float kLetterStagger = .07f;
    constexpr float kSlamTime = .18f;
    constexpr float kHoldAfterBoom = 2.2f;
    constexpr ccColor3B kRed = {255, 70, 50};
    constexpr ccColor3B kGreen = {110, 240, 120};

    float rnd(float lo, float hi) {
        static std::mt19937 rng{std::random_device{}()};
        return std::uniform_real_distribution<float>(lo, hi)(rng);
    }
}

void ImpossibleBoom::play(int livesBack, int practicesBack) {
    auto scene = CCDirector::get()->getRunningScene();
    if (!scene) return;
    auto layer = new ImpossibleBoom();
    if (!layer->init(livesBack, practicesBack)) {
        delete layer;
        return;
    }
    layer->autorelease();
    // above popups and the pause menu
    scene->addChild(layer, 10000);
}

bool ImpossibleBoom::init(int livesBack, int practicesBack) {
    if (!CCLayerRGBA::init()) return false;
    m_livesBack = livesBack;
    m_practicesBack = practicesBack;
    this->setID("impossible-boom"_spr);
    this->setCascadeOpacityEnabled(true);

    auto win = CCDirector::get()->getWinSize();

    // darken the screen
    auto dim = CCLayerColor::create({0, 0, 0, 0});
    dim->runAction(CCFadeTo::create(.15f, 170));
    this->addChild(dim, 0);

    // the word, one sprite per letter (CCLabelBMFont's children)
    auto word = CCNodeRGBA::create();
    word->setCascadeOpacityEnabled(true);
    word->setPosition({win.width / 2, win.height / 2 + 18.f});
    m_word = word;
    this->addChild(word, 2);

    auto label = CCLabelBMFont::create("IMPOSSIBLE", "goldFont.fnt");
    label->setScale(std::min(1.7f, (win.width * .8f) / label->getContentSize().width));
    label->setColor(kRed);
    word->addChild(label);

    int i = 0;
    for (auto letter : CCArrayExt<CCSprite*>(label->getChildren())) {
        letter->setOpacity(0);
        float finalScale = letter->getScale();
        letter->setScale(finalScale * 3.5f);
        letter->setRotation(rnd(-30.f, 30.f));
        letter->runAction(CCSequence::create(
            CCDelayTime::create(i * kLetterStagger),
            CCSpawn::create(
                CCFadeIn::create(.06f),
                CCEaseExponentialIn::create(CCScaleTo::create(kSlamTime, finalScale)),
                CCEaseExponentialIn::create(CCRotateTo::create(kSlamTime, 0.f)),
                nullptr
            ),
            // tiny bounce as each letter lands
            CCEaseSineOut::create(CCScaleTo::create(.05f, finalScale * 1.15f)),
            CCEaseSineIn::create(CCScaleTo::create(.07f, finalScale)),
            nullptr
        ));
        i++;
    }

    // white flash, used at the boom
    m_flash = CCLayerColor::create({255, 255, 255, 0});
    this->addChild(m_flash, 5);

    float boomAt = std::max(0, i - 1) * kLetterStagger + kSlamTime;
    this->runAction(CCSequence::create(
        CCDelayTime::create(boomAt),
        CCCallFunc::create(this, callfunc_selector(ImpossibleBoom::boom)),
        CCDelayTime::create(kHoldAfterBoom),
        CCFadeOut::create(.45f),
        CCRemoveSelf::create(),
        nullptr
    ));
    return true;
}

void ImpossibleBoom::boom() {
    auto win = CCDirector::get()->getWinSize();
    CCPoint center = m_word->getPosition();

    auto audio = FMODAudioEngine::sharedEngine();
    audio->playEffect("explode_11.ogg");
    audio->playEffect("magicExplosion.ogg");

    m_flash->runAction(CCSequence::create(CCFadeTo::create(.04f, 190), CCFadeTo::create(.4f, 0), nullptr));

    // screen shake, dying down
    auto shake = CCArray::create();
    for (int k = 0; k < 8; k++) {
        float power = 9.f * (1.f - k / 8.f);
        shake->addObject(CCMoveTo::create(.035f, {rnd(-power, power), rnd(-power, power)}));
    }
    shake->addObject(CCMoveTo::create(.035f, {0.f, 0.f}));
    this->runAction(CCSequence::create(shake));

    // the word punches out
    m_word->runAction(CCSequence::create(
        CCEaseOut::create(CCScaleTo::create(.08f, 1.18f), 2.f),
        CCEaseBackOut::create(CCScaleTo::create(.35f, 1.f)),
        nullptr
    ));

    // shockwave ring
    auto ring = CCDrawNode::create();
    std::vector<CCPoint> pts;
    constexpr int kSegments = 48;
    for (int k = 0; k < kSegments; k++) {
        float a = k * 2.f * kPi / kSegments;
        pts.push_back({std::cos(a) * 40.f, std::sin(a) * 40.f});
    }
    ring->drawPolygon(pts.data(), kSegments, {0, 0, 0, 0}, 2.f, {1.f, .45f, .3f, 1.f});
    ring->setPosition(center);
    ring->setScale(.3f);
    this->addChild(ring, 1);
    ring->runAction(CCSequence::create(
        CCEaseOut::create(CCScaleTo::create(.55f, win.width / 60.f), 2.5f),
        CCRemoveSelf::create(),
        nullptr
    ));

    // hearts burst out: the lives coming back
    int count = 26;
    for (int k = 0; k < count; k++) {
        auto heart = CCSprite::createWithSpriteFrameName("gj_heartOn_001.png");
        float scale = rnd(.35f, .8f);
        heart->setScale(scale);
        heart->setPosition(center);
        heart->setRotation(rnd(0.f, 360.f));
        if (k % 3 == 0) heart->setColor(kRed);
        this->addChild(heart, 3);
        float a = rnd(0.f, 2.f * kPi);
        float dist = rnd(120.f, win.width * .55f);
        float t = rnd(.7f, 1.2f);
        heart->runAction(CCSequence::create(
            CCSpawn::create(
                CCEaseOut::create(CCMoveBy::create(t, {std::cos(a) * dist, std::sin(a) * dist}), 3.f),
                CCRotateBy::create(t, rnd(-360.f, 360.f)),
                CCSequence::create(CCDelayTime::create(t * .5f), CCFadeOut::create(t * .5f), nullptr),
                CCScaleTo::create(t, scale * .4f),
                nullptr
            ),
            CCRemoveSelf::create(),
            nullptr
        ));
    }

    // refund summary
    auto sub = CCLabelBMFont::create("LEVEL SKIPPED - FOR FREE", "bigFont.fnt");
    sub->setScale(.5f);
    sub->setPosition(center + CCPoint{0.f, -40.f});
    sub->setOpacity(0);
    this->addChild(sub, 4);
    sub->runAction(CCSequence::create(CCDelayTime::create(.15f), CCFadeIn::create(.25f), nullptr));

    std::string refund;
    if (m_livesBack > 0) refund += fmt::format("+{} {}", m_livesBack, m_livesBack == 1 ? "LIFE" : "LIVES");
    if (m_practicesBack > 0) {
        if (!refund.empty()) refund += "   ";
        refund += fmt::format("+{} PRACTICE", m_practicesBack);
    }
    if (refund.empty()) refund = "NOTHING LOST";
    auto refundLabel = CCLabelBMFont::create(refund.c_str(), "bigFont.fnt");
    refundLabel->setScale(.42f);
    refundLabel->setColor(kGreen);
    refundLabel->setPosition(center + CCPoint{0.f, -60.f});
    refundLabel->setOpacity(0);
    this->addChild(refundLabel, 4);
    refundLabel->runAction(CCSequence::create(
        CCDelayTime::create(.35f),
        CCSpawn::create(CCFadeIn::create(.2f), CCEaseBackOut::create(CCScaleTo::create(.3f, .42f)), nullptr),
        nullptr
    ));
    refundLabel->setScale(.2f);
}
