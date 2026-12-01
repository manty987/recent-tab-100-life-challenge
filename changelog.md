# v1.1.0
- Updated for Geometry Dash 2.2091 / Geode 6.1.0 (v1.0.0 no longer loaded)
- New on-screen HUD: lives, skips, practice runs, level number, levels beaten and the level's coins, with animations for every change
- All 6 challenge rules are now automatic:
  - only levels opened from the Recent tab count
  - deaths are counted the moment they happen (noclip / start-of-attempt anti-cheat ignored)
  - entering practice mode spends a practice run once per level; practicing that level again is free (also after beating it)
  - each new coin gives a life; all 3 coins of one level earn a skip or practice run (pick in a popup or later); nothing is capped
  - skipping uses a skip, or 10 lives once skips are gone (with 10 or fewer lives it leaves you on 1)
  - coin replays only reward coins that weren't collected before
- Impossible Level button: skips the level for free and gives back every life and the practice run spent on it, with a full-screen IMPOSSIBLE boom
- Undo for any mistake, manual edit mode, progress saved to disk after every change
- Settings: HUD corner, size, opacity, fade while playing

# v1.0.0
- Initial release
