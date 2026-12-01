# Recent Tab 100 Life Challenge

[![Rule tests](https://github.com/manty987/recent-tab-100-life-challenge/actions/workflows/tests.yml/badge.svg)](https://github.com/manty987/recent-tab-100-life-challenge/actions/workflows/tests.yml)
[![Build](https://github.com/manty987/recent-tab-100-life-challenge/actions/workflows/multi-platform.yml/badge.svg)](https://github.com/manty987/recent-tab-100-life-challenge/actions/workflows/multi-platform.yml)

A Geode mod that keeps score for EVW's Recent Tab 100 Life Challenge, so nobody has to count lives by hand during a run.

<img src="docs/images/hud-ingame.png" width="720" alt="HUD in the corner while playing a level" />

## The challenge

1. 100 lives to beat as many Recent tab levels in order as possible
2. 3 skips for levels that are too hard
3. 3 practice runs to practice a level without losing lives
4. Every coin gives a life back. All 3 coins of one level give back a skip or a practice run
5. Out of skips, a level can be skipped for 10 lives (it never takes you below 1)
6. A beaten level can be replayed if you missed coins

On top of that there's an **Impossible** button for levels that can't be beaten fairly. The level gets thrown out for free and every life and practice run spent on it comes back.

## What the mod does

Everything is counted automatically:

- A death on a Recent tab level takes a life. Levels opened from anywhere else are ignored, and so is noclip.
- Switching to practice mode spends a practice run. After that, practicing that level is free for the rest of the run, even after beating it.
- Finishing a level reads which coins you picked up. Each new coin is a life, and coins you already had don't count twice on a replay.
- Getting all 3 coins of a level asks whether you want a skip or a practice run.
- Progress is saved after every change, so a crash won't lose the run.

The HUD sits in a corner while you play and dims so it doesn't get in the way. It lights up when something changes: lives going down, coins coming in, a practice run being used.

<img src="docs/images/hud-closeup.png" width="360" alt="Close-up of the HUD: lives, skips, practice runs, level number and coins" />

Tap the HUD on a level page (or the heart button in the pause menu) to open the tracker. Skipping, Impossible, rewards, undo and manual fixes all live here.

<img src="docs/images/tracker.png" width="560" alt="Tracker popup with lives, skips, practice and beaten cards" />

Impossible takes two presses so it can't be hit by accident.

<img src="docs/images/impossible.gif" width="560" alt="The IMPOSSIBLE animation" />

## Settings

| Setting | What it does |
| --- | --- |
| Show HUD | Turn the HUD off completely |
| HUD Position | Which corner it sits in |
| HUD Scale | Size |
| HUD Opacity | How see-through it is |
| Fade While Playing | Dim during attempts, light up on changes |

## Fixing mistakes

**Undo** in the tracker reverses the last change (up to 40 steps back). **Edit** shows +/- buttons on lives, skips and practice runs for anything the mod got wrong. **Reset** starts a new run.

## How it was made

Most of the code was written with an AI assistant (Claude), from my design and with me testing every feature in the game. If something breaks, open an issue and I'll fix it. I know that mostly code made with AI is a gray area, but what makes this different is that i can show up and actively update the code when GD updates or when a ticket is made. 

## Stability

AI-written mods have a reputation for crashing, so here is exactly what is and isn't checked.

**Tested automatically:** all of the challenge logic (lives, skips, practice runs, coins, replays, Impossible, undo, saving and loading) lives in one file with no game code, `src/ChallengeRules.hpp`. 159 checks cover every rule and the edge cases around them, like dying at 1 life, skipping with 10 or fewer lives, a replay that collects one new coin, or a corrupted save. They run on every push and must pass.

**Tested by hand:** the parts that touch the game (deaths, practice mode, coins, the HUD, the tracker, the Impossible animation) were played through on Windows with GD 2.2091 and Geode 6.1.0. They aren't covered by automatic tests.

**Things the code does on purpose to avoid crashes and wrong counts:**

- Only a real death counts: GD's start-of-attempt anti-cheat spike and noclip are ignored.
- Practice mode is checked 10 times a second and right before each death, not through a single hook that GD sometimes skips.
- Buttons are never deleted while their own click is still being handled; the tracker rebuilds them on the next frame.
- The save is written to disk after every change, so a crash loses nothing.
- A broken save file is detected and replaced with a fresh run instead of loading garbage.

**Not tested:** macOS, iOS and Android. The GitHub build makes versions for them, but nobody has played on them yet.

**Performance:** the HUD reads the challenge state once per frame and only redraws its labels when something changed. It doesn't touch the level or its objects while you play.

## Building

Needs the [Geode CLI](https://docs.geode-sdk.org/getting-started/geode-cli) and SDK 6.1.0, plus Visual Studio Build Tools with a Windows SDK and LLVM (clang-cl).

```
powershell -ExecutionPolicy Bypass -File build.ps1
```

Add `-Clean` after updating Geode or Geometry Dash.

The challenge rules live in `src/ChallengeRules.hpp` with no game code in them, and have their own tests:

```
c++ -std=c++20 -I src tests/rules_test.cpp -o rules_test && ./rules_test
```

## License

MIT, see [LICENSE](LICENSE).
