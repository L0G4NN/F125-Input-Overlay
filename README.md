# F1 25 Input Overlay

Watch your throttle and brake as you drive, then press **F6** in the garage or while paused to compare laps. Choose two laps from one driver or compare your lap with another car in the same session. The addon runs through Swofty Launcher on Windows x64 for offline single-player F1 25.

[Download the 0.6.0 launcher addon](https://github.com/L0G4NN/F125-Input-Overlay/releases/download/Release-0.6.0/F125-Input-Overlay-0.6.0.swoftyaddon) · [All releases](https://github.com/L0G4NN/F125-Input-Overlay/releases) · [Changelog](CHANGELOG.md)

## F6 lap review

### Who gained time through each corner?

Select **Dominance** and choose two completed laps. Hover over a coloured mini-sector on the map or in the numbered strip. Click to pin it. In this Bahrain example, X wins the lap by 0.135 s while Y gains 0.012 s in mini-sector 14.

![Dominance in F6 showing the selected section, local times and the optional diagnostics above the circuit](docs/images/F6-dominance.png)

This preview uses the 0.6.0 panel, a substitute font and synthetic laps. **Mode** cycles through time, average speed, estimated ERS deployment and the whole field. Choose 24, 48 or 96 mini-sectors. Grey indicates insufficient coverage. White indicates a tie. A white outline marks the inspected section.

The six graphs default to approximate corner markers on recognised layouts. Set **F6 axis** to 1 for metres or 2 for both. Turn on **Debug enabled** for recorder memory and callback timing in F6. The driving HUD stays unchanged. [How timing, maps and diagnostics work](docs/INSTALL.md#dominance-and-circuit-axes)

### Where did the speeds differ?

F6 opens on **Speed**. The upper graph overlays lap X in solid cyan and lap Y in solid amber. The lower graph subtracts Y’s peak speed from X’s in each matching 16 m section. At the cursor below, 4,998 m into the lap, X reached **230 km/h** and Y reached **206 km/h**, giving **+24 km/h**. A negative value means Y was faster there. A gap means one or both laps lack a speed sample for that section.

Select **Show lap delta (s)** beside the **Speed difference** heading to compare elapsed time at the same distance. **−0.250 s** means X reached that marker a quarter of a second ahead of Y. **+0.250 s** means X was behind. Hover to see the timing marker and gap, then choose **Show speed diff.** to switch back. The upper graph and zoom stay unchanged.

![F6 Speed page comparing laps 2 and 1 at Bahrain. The cursor at 4,998 m shows 230 and 206 km/h, with a difference of +24 km/h.](docs/images/F6-lap-review.png)

### What did the pedals do there?

Switch to **Inputs** to see throttle above brake for the same pair of laps. In **View: overlay**, both drivers share each graph’s 0–100% scale. Compare where each driver lifts, starts braking and gets back on the throttle. Pedal traces retain the minimum and maximum input in each 2 m section.

![F6 Inputs page in overlay mode. Cyan and amber traces compare throttle application and braking over the same two Bahrain laps.](docs/images/F6-inputs-overlay.png)

Both previews show the 0.5.4 panel rendered by a test host with a substitute font. The laps and sector markers are synthetic examples on Bahrain’s 5,412 m layout.

### Choose and inspect laps

1. Leave **Record session laps in memory** enabled and complete a lap. Pause or return to the garage, keep the game window active and press **F6**.
2. Open the cyan **X** or amber **Y** selector in the toolbar. Its lap list appears on the left. Pick a completed lap, or use **Change driver** to browse another car’s laps.
3. Hover to read values at a track distance. Scroll over a graph to zoom, drag to pan, or choose **Reset view** to see the full lap. Switching tabs keeps the selected laps and distance range.
4. Press **Escape** to dismiss the selector or close review. Resuming on track closes it automatically. Controllers and wheels can still reach the game while F6 is open. Close review before using flashback controls or naming a setup.

The **Gear** page uses the same 16 m peak speeds and scale as Speed. F6 plots use up to 352 columns, falling back to 176 for dense views to keep the controls and traces within the drawing budget. **ERS** shows instantaneous MGU-K power and cumulative energy deployed during the lap. **Wheel slip** and **Aero height** use player-only telemetry. Opponent ERS availability depends on telemetry sharing. [Channel definitions and units](docs/EXTENDED_TELEMETRY.md)

## Live pedal HUD

The live HUD plots the last five seconds by default, with new samples arriving on the right. Green is throttle and red is brake. The bars and numbers show the current input percentages. **Front-wheel angle** is the game-reported steering angle in degrees. The example below shows braking followed by throttle application on corner exit.

<img src="docs/images/Live-pedal-HUD.png" width="444" alt="Live pedal HUD showing throttle falling as brake pressure rises, then throttle returning as the brake is released.">

In **Addon Settings → F1 25 Input Overlay**, adjust history from 2–15 seconds, show or hide the bars, and change size, position and opacity. The live HUD hides in the garage and while paused by default. The preview uses synthetic inputs and a substitute font.

## Install and start recording

1. Close F1 25 and import the compiled `.swoftyaddon` from Swofty Launcher’s **Addons** page, or drag the archived file onto the launcher. Use launcher **1.3.7 or newer**, permit the experimental overlay feature and enable **F1 25 Input Overlay** in your offline profile. F6 review requires a Swofty core with overlay input v3.
2. Launch the game through Swofty and set the following under **Telemetry Settings**.

   | Setting | Value |
   | --- | --- |
   | UDP Telemetry | On |
   | UDP Broadcast Mode | Off |
   | UDP IP Address | `127.0.0.1` |
   | UDP Port | `20777` |
   | UDP Format | `2025` |
   | UDP Send Rate | 60 Hz recommended, 30 Hz also accepted |

3. Start an offline practice session and leave the garage to see the live inputs. Complete a lap before opening F6 to review it.

## How much gets recorded?

Up to **22 drivers** can each retain **78 detailed completed laps plus their active lap**. Longer tracks can lower the per-driver limit to fit the 192 MiB recorder budget. Open a lap selector to see the quota for your session. Later laps keep their timing and appear as **No trace**.

Recordings stay in memory for the current session. Exiting the game or resetting the session clears them. A flashback keeps the earlier laps and the retained portion of the current lap. [Recording limits and rewind behaviour](docs/INSTALL.md#recording-limits-and-data)

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Waiting for UDP or no HUD on track | Check the profile, overlay permission and UDP settings above. Close any other listener on port 20777 and restart the game. |
| F6 does nothing | Pause from an active session or return to the garage with fresh telemetry. Check the configured review key. Older profiles may still use F8. |
| Stutter late in a race | Turn on **Enable performance profiling** in the addon settings to capture CPU timings in `swofty/perf.log`. Profiling is off by default. [Capture instructions](docs/TEST_PLAN.md#late-race-stutter-capture) |

[Installation and controls](docs/INSTALL.md) · [Setup and focus behaviour](docs/SETUP_NAMING.md) · [Multi-driver recording](docs/MULTI_DRIVER_REVIEW.md) · [Report an issue](https://github.com/L0G4NN/F125-Input-Overlay/issues)

## Development and validation

The 0.6.0 graphs, lap delta and Dominance tab passed synthetic recorder and panel tests. Launcher import, wheel behaviour and in-game frame times still need verification. [Runtime validation notes](docs/CONFORMANCE.md) · [Test plan](docs/TEST_PLAN.md)

[Build instructions](docs/DEVELOPMENT.md) · [Contributing](CONTRIBUTING.md) · [Requirements](docs/REQUIREMENTS.md) · [Architecture](docs/ARCHITECTURE.md) · [Sources and compatibility](docs/SOURCES.md)
