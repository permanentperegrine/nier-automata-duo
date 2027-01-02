# Poco X6 5G (Snapdragon 7s Gen 2, Adreno 710, a custom Turnip driver): NieR at 30 fps

From four logs that a player exported from 1.1.1 (issue 1, 29 December 2026): running through the City Ruins near the factory with a 30 fps cap.
On in all of them: drawing on its own thread, early start, late results, kept geometry (every fourth frame), skipped hidden objects, `NX_HOLD_FPS=1`.
Busy play only: 2 s windows whose replay took over 10 ms. The route was not the same in each run, so small differences mean little.

| Settings | Average fps | Windows under 29 fps | GPU per frame |
|---|---|---|---|
| 1080p, 3D at 50%, high graphics, all shadows | 28.1 | 60% | 34.0 ms |
| 1080p, 3D at 50%, low graphics, nearby shadows | 28.7 | 40% | 31.1 ms |
| 720p, 3D at 83%, high graphics, all shadows | 28.9 | 30% | 31.7 ms |
| 720p, 3D at 83%, low graphics, nearby shadows | 29.7 | 4% | 28.0 ms |

- 720p ran better although its 3D has more lines (594 against 540). That is what the mode "Balanced at 720p" is for.
- The 3D resolution was at its minimum nearly all the time. Up to 1.1.1 the engine took the GPU's times for 1.63 times as long (`nvn_hold_rate.h`).
- The fast cores' allowed clock fell from 2400 to 1651 MHz as the phone warmed up.
- Even in the best run about 1 in 5 frames came early or late. `NX_EVEN_PACING` was off.
- Not tried on this phone yet: 1.2, `NX_EVEN_PACING`, `NX_SHOW_LESS`, and the mode itself.
