# F1 25 Input Overlay

See how you apply throttle and brake while driving in F1 25, then compare recorded laps back in the garage. This addon runs through Swofty Launcher on Windows x64.

- Live green throttle and red brake traces, percentage labels and optional input bars.
- Five seconds of history by default, adjustable from 2 to 15 seconds.
- Adjustable panel size, position and background opacity.
- Session lap review with two-lap comparisons, distance-based graphs, zoom and pan.

The live graph keeps each accepted sample in the history window and draws uninterrupted held inputs as a single segment per pedal.

The display uses game-reported inputs, not pedal force or raw hardware readings. It does not provide driving assistance or change car behaviour.

## Preview

The live HUD image shows an earlier in-game layout.

### Live inputs

![Live throttle and brake overlay](docs/images/Bahrain-T1-Live-Overlay.png)

### F6 lap comparison

The Bahrain 2026 example compares two synthetic laps over the full 5.412 km layout. In **View: overlay**, the cyan and amber traces share the same axes on each graph. The preview was rendered in a test host with a substitute font.

#### Pedals

![F6 lap review in Overlay mode with cyan and amber throttle and brake traces for two example laps at Bahrain 2026](docs/images/F6-lap-review.png)

#### Speed / Gear

![F6 Speed / Gear page in Overlay mode with speed and gear traces for the same two Bahrain 2026 example laps](docs/images/F6-lap-review-speed-gear.png)

## Install and start driving

You need F1 25 on Windows x64 and Swofty Launcher 1.3.7 or newer, with its experimental overlay feature permitted. Lap review also requires a Swofty core with overlay input v3.

1. Check [Releases](https://github.com/L0G4NN/F125-Input-Overlay/releases) for a compiled `.swoftyaddon` package. GitHub's **Source code** ZIP is not an installable addon. If no compiled package is available, see the [developer build instructions](docs/DEVELOPMENT.md).
2. Close F1 25, then import the `.swoftyaddon` using Swofty's **Addons** page or drag it onto the launcher. Leave the file archived.
3. Enable **F1 25 Input Overlay** in your offline profile and launch the game through Swofty.
4. In F1 25's Telemetry Settings, use:

   | Setting | Value |
   | --- | --- |
   | UDP Telemetry | On |
   | UDP Broadcast Mode | Off |
   | UDP IP Address | `127.0.0.1` |
   | UDP Port | `20777` |
   | UDP Format | `2025` |
   | UDP Send Rate | 60 Hz (30 Hz is also accepted) |

5. Start an offline practice session and leave the garage. The live panel is hidden in the garage and menus by default. New input appears at the right of the graph.

Another telemetry app cannot listen on port 20777 at the same time. The addon uses a fixed port and does not forward packets.

Before telemetry arrives, a compact **Waiting for UDP** label appears without a trace box. Paused and known garage contexts remain hidden. The full graph appears once live inputs and on-track metadata are available.

## Adjust the display

Open **ADDON SETTINGS → F1 25 Input Overlay** in Swofty to change history, input bars, size, opacity and position.

Choose a corner, then move inward with **Horizontal position** and **Vertical position**: 0% stays at the selected corner, 50% centres that axis, and 100% reaches the opposite edge. The panel stays inside the screen. Mouse dragging is not available.

## Compare driver laps

Leave **Record session laps in memory** on while driving. Pause during the session (or return to the garage unpaused), press **F6** while the game window is active.

Choose drivers independently with the **X v** and **Y v** buttons. Use **Laps: X driver / Y driver** to choose whose list to browse, then select **X** and **Y** beside completed laps. X is cyan and Y is amber. Click **View** to switch between separate X/Y lanes and shared axes for throttle and brake. Scroll over a graph to zoom, drag to pan, and use **Reset view** to fit the lap. Press **Escape**, **Close**, or your review key to return to the game. The default review key is F6 and can be changed to F6–F12. Existing Swofty profiles may retain a saved F8 binding; change it in addon settings.

**The recorder retains up to 78 detailed completed laps per driver**, plus the active lap, for up to 22 cars. Later laps show **NO TRACE** and retain timing. Very long layouts may lower the per-driver quota to stay within the 192 MiB recorder budget. F6 displays the session quota. Slip and aero data remain player-only; restricted opponent ERS is shown as unavailable. See [multi-driver review](docs/MULTI_DRIVER_REVIEW.md) for limits and validation.

Recorded laps stay in memory only. Exiting the game or a session reset clears them. A detected rewind preserves earlier laps and the affected lap’s prefix, discarding the abandoned suffix and later laps. There is no save or export feature. See the [full user guide](docs/INSTALL.md#review-and-compare-laps) for controls and recording limits.

## Need help?

- **No panel while driving:** check the addon is enabled, the overlay feature is permitted, and UDP matches the table above. Missing or stale telemetry hides the panel by default.
- **Waiting for UDP:** check format **2025**, address `127.0.0.1` and port `20777`. Close other apps listening on that port and restart the game.
- **F6 does nothing:** pause from an active session or return to the garage, keep the game window active. Check the master toggle and configured key. Older cores can support the live HUD without lap review.

Under **ADDON SETTINGS → F1 25 Input Overlay**, turn on **Enable performance profiling** to collect overlay CPU timings. It defaults to off. For late-race stutter, see [how to capture the overlay timings](docs/TEST_PLAN.md#late-race-stutter-capture).

See [installation, settings and troubleshooting](docs/INSTALL.md), or [report a problem](https://github.com/L0G4NN/F125-Input-Overlay/issues).

## More information

- [User guide](docs/INSTALL.md) · [Changelog](CHANGELOG.md)
- [Development and building](docs/DEVELOPMENT.md) · [Contributing](CONTRIBUTING.md)
- [Requirements](docs/REQUIREMENTS.md) · [Architecture](docs/ARCHITECTURE.md) · [Test plan](docs/TEST_PLAN.md)
- [Sources and compatibility](docs/SOURCES.md) · [Runtime validation notes](docs/CONFORMANCE.md)

The live HUD is hidden in garage/paused/unknown contexts by default to avoid covering game-menu text. See [issue #8 validation](docs/SETUP_NAMING.md) for the mitigation, troubleshooting override and remaining in-game check.

Review closes when resuming on track. Held controls do not block paused review. Paused access cannot distinguish ordinary pause from replay/flashback; close F6 before using flashback controls. The reported stuck-throttle behaviour still requires in-game verification; this addon does not write vehicle inputs.

F6 also includes Speed/Gear, ERS, per-wheel Slip and Aero Height pages, with dashed S2/S3 boundaries. The live HUD shows the reported front-wheel steering angle in degrees. See [extended telemetry](docs/EXTENDED_TELEMETRY.md) for units, 16 m resolution and validation limits.
