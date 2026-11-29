# VS CPU difficulty tuning

The difficulty profiles live in [`vs_cpu.cpp`](../src/game/vs/vs_cpu.cpp). Each profile has a base skill, a form variation, a minimum interval between observations, a defensive prediction horizon, and a tracking error. The simulation runs at 60 ticks per second.

| Level | Base skill | Form variation | Observation interval (ticks) | Defense horizon (ticks) | Tracking error | Allowed bounces |
|---|---:|---:|---:|---:|---:|---|
| EASY | 0.37 | 0.23 | 16 | 18 | 28 | 0 |
| NORMAL | 0.54 | 0.17 | 11 | 34 | 21 | 1 |
| HARD | 0.88 | 0.07 | 2 | 100 | 3 | Up to the horizon |

Lower the observation interval for faster reactions. Raise the horizon or increase the bounce budget to let the CPU move into position sooner after predicting a ball's path. Lower the tracking error for more precise positioning. Raise base skill for faster reactions, more accurate shot leading, and longer bursts in GUN. Keep form variation smaller for levels that should play more consistently.

## Restoring the stronger playtest behavior

- **Earlier NORMAL with aggressive anticipation (`1a65932`).** Set the NORMAL horizon back to 42 ticks and allow its bounce budget to equal the horizon, as for HARD. Leave the observation interval at 11 and the tracking error at 21. This isolates the change to how early the CPU reads trajectories.
- **Original strong NORMAL (`597afbc`).** For a close approximation with the current malus handling, set the NORMAL row to `{0.66, 0.15, 2, 100, 3.0}` and use the horizon as its bounce budget. For exact historical behavior, use `git show 597afbc:src/game/vs/vs_cpu.cpp` and `git show 597afbc:src/game/vs/vs_prediction.cpp` as references. The original tracking error was `form_ * (1.0 - skill) * 13.0`, and prediction followed vertical reflections through the entire 100-tick horizon.

Keep the bounce budget at zero under BALLOON and preserve its short horizon and offensive restrictions when tuning the healthy CPU. Retune one parameter at a time and play several rounds with the same rule before changing another. Use `ctest --preset win-mingw-debug --output-on-failure` after rebuilding to check the menu, GUN, SURVIVAL, and trajectory forecast regressions.
