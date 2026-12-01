#pragma once

#include <Geode/Geode.hpp>
#include "ChallengeManager.hpp"

// Full challenge control panel. Opened by tapping the HUD on a level page
// or the heart button in the pause menu.
class TrackerPopup : public geode::Popup {
public:
    // levelID/levelName/levelCoins describe the level the player is on, so
    // it can be skipped from here even before its first attempt.
    static TrackerPopup* create(int levelID, std::string levelName, int levelCoins);

    void update(float dt) override;

protected:
    int m_levelID = 0;
    std::string m_levelName;
    int m_levelCoins = 0;
    bool m_editMode = false;
    uint64_t m_cursor = 0;

    cocos2d::CCLabelBMFont* m_values[4] = {};
    cocos2d::CCLabelBMFont* m_levelTitle = nullptr;
    cocos2d::CCLabelBMFont* m_levelInfo = nullptr;
    cocos2d::CCLabelBMFont* m_details[4] = {}; // per-card detail line (cards 1-3)
    cocos2d::CCLayerColor* m_livesBar = nullptr;
    cocos2d::CCLabelBMFont* m_livesBonus = nullptr;
    cocos2d::CCLabelBMFont* m_chipValues[5] = {};
    cocos2d::CCLabelBMFont* m_chipWords[5] = {};
    bool m_armed = false;        // Impossible button armed (first press)
    float m_armLeft = 0.f;
    bool m_actionsDirty = false; // rebuild buttons next frame
    cocos2d::CCMenu* m_menu = nullptr;     // static buttons
    cocos2d::CCMenu* m_dynMenu = nullptr;  // rebuilt on every refresh
    std::vector<cocos2d::CCNode*> m_editNodes;

    bool init(int levelID, std::string levelName, int levelCoins);
    void refresh();
    void rebuildActions();

    void onAdjust(cocos2d::CCObject* sender);
    void onSkipLevel(cocos2d::CCObject*);
    void onImpossible(cocos2d::CCObject*);
    void onClaimSkip(cocos2d::CCObject*);
    void onClaimPractice(cocos2d::CCObject*);
    void onUndo(cocos2d::CCObject*);
    void onToggleEdit(cocos2d::CCObject*);
    void onReset(cocos2d::CCObject*);
};

// Shown after a run that earned a skip-or-practice reward. Handles capped
// rewards (auto-picks the only option / reports a wasted one).
void showRewardPicker();
