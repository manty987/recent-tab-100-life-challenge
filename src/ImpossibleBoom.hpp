#pragma once

#include <Geode/Geode.hpp>

// Full-screen "IMPOSSIBLE" slam: letters crash in one by one, then a boom
// (flash, shake, shockwave, hearts flying out) and a refund summary.
// Removes itself when done.
class ImpossibleBoom : public cocos2d::CCLayerRGBA {
public:
    static void play(int livesBack, int practicesBack);

protected:
    bool init(int livesBack, int practicesBack);
    void boom();

    cocos2d::CCNode* m_word = nullptr;
    cocos2d::CCLayerColor* m_flash = nullptr;
    int m_livesBack = 0;
    int m_practicesBack = 0;
};
