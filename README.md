# F1 25 Input Overlay

Watch your throttle and brake as you drive, then press **F6** in the garage or while paused to compare laps. Choose two laps from one driver or compare your lap with another car in the same session. The addon runs through Swofty Launcher on Windows x64 for offline single-player F1 25.

[Download the 0.7.0 launcher addon](https://github.com/L0G4NN/F125-Input-Overlay/releases/download/Release-0.7.0/F125-Input-Overlay-0.7.0.swoftyaddon) · [Install and configure](#install-and-start-recording) · [All releases](https://github.com/L0G4NN/F125-Input-Overlay/releases) · [Changelog](CHANGELOG.md)

## F6 lap review

1. Leave **Record session laps in memory** enabled and complete a lap. Pause or return to the garage, keep the game window active and press **F6**.
2. Open the **X** or **Y** selector. The graph pages use cyan for X and amber for Y. Pick a completed lap from the list on the left, or use **Change driver** to browse another car’s laps.
3. Hover over a graph to inspect a distance. Scroll to zoom, drag to pan and select **Reset view** to see the full lap. The graph pages share your lap selections and zoom range.
4. Press **Escape** to dismiss a selector or close review. Resuming on track closes review automatically. Wheels and controllers can still reach the game. Close review before using flashback controls or naming a setup.

The examples below follow the same two synthetic Bahrain laps through the actual F6 panel, rendered by a test host with a substitute font. X is lap 2 and Y is lap 1.

### Where did each lap gain time?

Choose **Dominance**. X wins this lap by **0.825 s**, but Y is quicker on the approach to Turn 4. Hover over mini-sector 06 on the map or numbered strip to see Y cover 1,136–1,360 m in 3.208 s against X’s 3.348 s, a gain of **0.140 s**. Click to pin a section.

![Bahrain Dominance map with mini-sector 06 highlighted in amber and F6 diagnostics above the lap review.](docs/images/F6-dominance.png)

Choose **24**, **48** or **96** sections. Grey means there is insufficient data to compare, white indicates a tie, and a white outline marks the section under inspection.

| Mode | What the colour shows |
| --- | --- |
| Time | The lap that took less time through each section |
| Avg speed | The lap with the higher average speed through each section |
| ERS | The lap that deployed more energy, estimated from available ERS samples |
| Field | The fastest eligible driver in each section. The legend pairs teammates and counts their wins. |

**Dominance** uses team colours when comparing drivers. The lower race number gets the darker shade. For example, Leclerc (#16) uses a deeper Ferrari red and Hamilton (#44) a lighter red. Comparing two laps from one driver keeps cyan and amber. Hover over a Field section to highlight its winner in the legend.

A complete recorded racing line replaces the approximate circuit outline. On a custom track, the map shows recording progress until all 192 points pass the continuity checks. Swofty track keys appear when supplied with UDP 2025. The numbered strip still works without a map. On the six graph pages, **F6 axis** defaults to approximate turn markers for recognised circuits. Choose **1** for metres or **2** for both. Unrecognised layouts use metres.

### How much faster was X approaching Turn 14?

F6 opens on **Speed**. With the cursor at **4,695 m**, the peak speeds in the corresponding 16 m section are 252 km/h for X and 234 km/h for Y. The lower graph shows the difference, **+18 km/h**. A negative value means Y was faster. A gap means one or both laps lack coverage.

![Speed near Turn 14 with cyan and amber traces, turn markers and an 18 km/h advantage for X.](docs/images/F6-lap-review.png)

Select **Show lap delta (s)** beside the lower graph heading to compare elapsed time without losing your zoom. At the nearby **4,688 m** timing marker, **−0.713 s** means X was already 0.713 s ahead. Positive seconds mean X was behind. Choose **Show speed diff.** to return to the speed comparison.

<details>
<summary>See the same comparison in lap delta mode</summary>

![Lap delta at the 4,688 m timing marker with X ahead by 0.713 seconds.](docs/images/F6-lap-delta.png)

</details>

### What changed under braking?

Switch to **Inputs** and zoom in on Turn 14. At **4,695 m**, both laps are off the throttle. X is applying **77–78%** brake and Y **63–64%**. Each range preserves the minimum and maximum recorded over 2 m. Use **View** to switch between overlapping traces and separate lanes.

![Zoomed throttle and brake traces for Turns 13 to 15 with the cursor at 4,695 m.](docs/images/F6-inputs-overlay.png)

**Gear** pairs speed with gear selection. **ERS** plots MGU-K power above a choice of energy deployed this lap, stored energy in MJ or local battery charge in percent. Charge uses Swofty Live when the game reports capacity and remaining energy. A gap means the value was unavailable. Opponent ERS requires public telemetry. **Wheel slip** and **Aero height** use player-only data. [Channel definitions and units](docs/EXTENDED_TELEMETRY.md)

### F6 diagnostics

Turn on **Debug enabled** in the addon settings to show the diagnostics strip and the **Debug ON/OFF** button beside **Close**. Click it to hide or restore the strip for the current session. It shows recorder memory, connection status, UDP format, previous session exit reason, rejected packets, rendering statistics and recent on-track callback intervals. When native and UDP ERS samples overlap, it also shows their mean absolute difference in kJ. The memory bar measures occupied lap slots against the current circuit’s capacity. Callback intervals can help identify stutters but do not measure GPU frame rate.

Diagnostics are off by default and appear only in F6. The live pedal HUD stays unchanged. **Enable performance profiling** independently controls timing logs. [How timing, maps and diagnostics work](docs/INSTALL.md#dominance-and-circuit-axes)

## Live pedal HUD

The live HUD plots the last five seconds by default, with new samples arriving on the right. Green is throttle and red is brake. The bars and numbers show the current input percentages. **Front-wheel angle** is the game-reported steering angle in degrees. The example below shows braking followed by throttle application on corner exit.

<img src="docs/images/Live-pedal-HUD.png" width="444" alt="Live pedal HUD showing throttle falling as brake pressure rises, then throttle returning as the brake is released.">

In **Addon Settings → F1 25 Input Overlay**, adjust history from 2–15 seconds, show or hide the bars, and change size, position and opacity. The live HUD hides in the garage and while paused by default. The preview uses synthetic inputs and a substitute font.

## Install and start recording

1. Close F1 25. Import the compiled `.swoftyaddon` from Swofty Launcher’s **Addons** page or drag the downloaded addon onto the launcher. Use **Swofty 1.13.54 or newer** for the latest telemetry fix, permit the experimental overlay and telemetry features and enable **F1 25 Input Overlay** in your offline profile. F6 review requires a Swofty core with overlay input v3.
2. Launch the game through Swofty and set the following under **Telemetry Settings**.

   | Setting | Value |
   | --- | --- |
   | UDP Telemetry | On |
   | UDP Broadcast Mode | Off |
   | UDP IP Address | `127.0.0.1` |
   | UDP Port | `20777` |
   | UDP Format | `2025` (22 slots) or `2026` (24 slots) |
   | UDP Send Rate | 60 Hz recommended, 30 Hz also accepted |

3. Start an offline practice session and leave the garage to see the live inputs. Complete a lap before opening F6 to review it.

## How much gets recorded?

Up to **24 drivers** in format 2026 or **22 drivers** in format 2025 can each retain **78 detailed completed laps plus their active lap**. Above 8,192 m, longer tracks can lower the per-driver limit to fit the 192 MiB recorder budget. Open a lap selector to see the quota for your session. Later laps keep their timing and appear as **No trace**.

Recordings stay in memory for the current session. Exiting the game or resetting the session clears them. A flashback keeps the earlier laps and the retained portion of the current lap. [Recording limits and rewind behaviour](docs/INSTALL.md#recording-limits-and-data)

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Waiting for UDP or no HUD on track | Check the profile, overlay permission and UDP settings above. Close any other listener on port 20777. The addon retries automatically within eight seconds. |
| F6 does nothing | Pause from an active session or return to the garage with fresh telemetry. Check the configured review key. Older profiles may still use F8. |
| Stutter late in a race | Turn on **Enable performance profiling** in the addon settings to capture CPU timings in `swofty/perf.log`. Profiling is off by default. [Capture instructions](docs/TEST_PLAN.md#late-race-stutter-capture) |

[Installation and controls](docs/INSTALL.md) · [Setup and focus behaviour](docs/SETUP_NAMING.md) · [Multi-driver recording](docs/MULTI_DRIVER_REVIEW.md) · [Report an issue](https://github.com/L0G4NN/F125-Input-Overlay/issues)

## Development and validation

F6 plots use up to 352 columns and fall back to 176 for dense comparisons. The 0.7.0 graphs, lap delta and Dominance tab passed synthetic recorder and panel tests. Launcher import, wheel behaviour and in-game frame times still need verification. [Runtime validation notes](docs/CONFORMANCE.md) · [Test plan](docs/TEST_PLAN.md)

[Build instructions](docs/DEVELOPMENT.md) · [Contributing](CONTRIBUTING.md) · [Requirements](docs/REQUIREMENTS.md) · [Architecture](docs/ARCHITECTURE.md) · [Sources and compatibility](docs/SOURCES.md)
