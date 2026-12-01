#pragma once

#include <Geode/Geode.hpp>
#include "ChallengeManager.hpp"

// Compact, recording-friendly status panel:
//
//   ( ♥ 97          >> 3   ◆ 2 )
//   ( LEVEL 12   ✓ 8     ● ● ○ )
//      [ PRACTICE FREE ON THIS LEVEL ] <- status pill (only when relevant)
//
// Polls ChallengeManager every frame and animates whatever changed.
class ChallengeHUD : public cocos2d::CCNodeRGBA {
public:
    enum class Corner { TopLeft, TopRight, BottomLeft, BottomRight };

    static constexpr float kWidth = 150.f;
    static constexpr float kHeight = 42.f;

    // gameplay: dims while playing (if enabled) and sits in a screen corner.
    // pillsBelow: status pills / toasts go under the panel (else above).
    static ChallengeHUD* create(bool gameplay, bool pillsBelow);

    static Corner cornerFromSettings();
    static float scaleFromSettings();

    // Level this HUD is about. If it isn't part of the challenge yet,
    // previewCoins is shown as the level's (uncollected) coins.
    void setLevel(int levelID, int previewCoins = 0);

    // Positions the HUD in a corner of the window (gameplay use).
    void placeInCorner(Corner corner, float topRightInset = 0.f);

    void update(float dt) override;

protected:
    bool init(bool gameplay, bool pillsBelow);
    void refresh();
    void handle(ChallengeManager::Entry const& e);

    void punch(cocos2d::CCNode* node, float baseScale);
    void floatText(cocos2d::CCNode* anchor, std::string const& text, cocos2d::ccColor3B color);
    void flashHeart(cocos2d::ccColor3B color, bool shake);
    // Queues a message; messages play one after another, never on top of
    // each other.
    void showToast(std::string const& text, cocos2d::ccColor3B color);
    void playNextToast();
    float toastY() const;
    void highlight(float seconds = 2.5f);

    cocos2d::CCNode* makePill(std::string const& text, cocos2d::ccColor3B color, cocos2d::CCLabelBMFont** outLabel);
    void setPill(cocos2d::CCNode* pill, cocos2d::CCLabelBMFont* label, std::string const& text, cocos2d::ccColor3B color);

    bool m_gameplay = false;
    bool m_pillsBelow = true;
    int m_levelID = 0;
    int m_previewCoins = 0;
    uint64_t m_cursor = 0;

    float m_targetOpacity = 255.f;
    float m_opacity = 255.f;
    float m_highlightLeft = 0.f;
    bool m_lowLivesPulse = false;
    bool m_rewardPulse = false;

    float m_time = 0.f;                 // HUD clock, for spacing animations
    float m_toastFreeAt = 0.f;          // when the next message may start
    std::deque<std::pair<std::string, cocos2d::ccColor3B>> m_toastQueue;
    std::map<cocos2d::CCNode*, float> m_floatFreeAt; // per counter: next "+1" slot

    geode::NineSlice* m_bg = nullptr;
    cocos2d::CCSprite* m_heart = nullptr;
    cocos2d::CCLabelBMFont* m_lives = nullptr;
    cocos2d::CCNodeRGBA* m_skipIcon = nullptr;
    cocos2d::CCLabelBMFont* m_skips = nullptr;
    cocos2d::CCSprite* m_practiceIcon = nullptr;
    cocos2d::CCLabelBMFont* m_practices = nullptr;
    cocos2d::CCLabelBMFont* m_levelLabel = nullptr;
    cocos2d::CCSprite* m_beatenIcon = nullptr;
    cocos2d::CCLabelBMFont* m_beaten = nullptr;
    cocos2d::CCSprite* m_coins[3] = {};

    cocos2d::CCNode* m_status = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::CCNode* m_toast = nullptr;
    cocos2d::CCLabelBMFont* m_toastLabel = nullptr;
};
