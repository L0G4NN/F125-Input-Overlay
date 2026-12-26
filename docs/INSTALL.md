# Installation and user guide

F1 25 Input Overlay is an experimental Windows x64 addon for offline single-player F1 25. The current source version is 0.7.0. Actual Swofty import and in-game behaviour remain unverified.

## Download and install

1. Close F1 25.
2. We recommend Swofty Launcher 1.13.54 or newer for its session telemetry fix. Permit both experimental features, **overlay** and **telemetry**. Lap review additionally requires a Swofty core with overlay input v3.
3. Check [Releases](https://github.com/L0G4NN/F125-Input-Overlay/releases) for a compiled `.swoftyaddon`. For version 0.7.0, the package name is `F125-Input-Overlay-0.7.0.swoftyaddon`. Use the version supplied with your chosen release. GitHub's **Source code** archives do not contain the compiled addon. If no compiled package is available, see [Development](DEVELOPMENT.md) to build one.
4. Import the `.swoftyaddon` from Swofty's **Addons** page or drag it onto the launcher window. Leave it archived.
5. Enable **F1 25 Input Overlay** in your offline profile and launch the game through Swofty.

The addon ID is `l0g4nn.input-overlay`. Remove previous installations with a different ID before importing, then reapply settings.

## Set up telemetry

In F1 25's Telemetry Settings, set:

| Setting | Value |
| --- | --- |
| UDP Telemetry | On |
| UDP Broadcast Mode | Off |
| UDP IP Address | `127.0.0.1` |
| UDP Port | `20777` |
| UDP Format | `2025` (22 slots) or `2026` (24 slots) |
| UDP Send Rate | 60 Hz (30 Hz is also accepted) |

Start an offline practice session and leave the garage. Green is throttle; red is brake. Both share a 0–100% graph, with new samples entering at the right. Values are game-reported inputs, not pedal force or raw hardware readings.

The live HUD is hidden in garage, paused and stale/unknown telemetry contexts by default to keep menus and setup naming visible. Recording continues under its own settings while the HUD is hidden.

Port 20777 is fixed. Close other telemetry listeners using it before starting the game. The addon does not forward packets. The addon detects 2025 or 2026 from the Session packet. Split-screen, network sessions and spectating are excluded. After a bind or socket failure it retries after 1, 2, 4 and then 8 seconds until it recovers.

## Settings

Open **ADDON SETTINGS → F1 25 Input Overlay**. Settings use your Swofty profile and are intended to persist across normal restarts; in-game persistence still needs validation.

| Setting | Purpose and default |
| --- | --- |
| Enable input overlay and lap review | Master toggle, on by default. Disabling stops receiving/recording; re-enabling starts a new session store. |
| Show input bars | Vertical pedal bars; on by default. |
| History (seconds) | 2–15 seconds; default 5. |
| Width / Height | Default 420 × 160; ranges 280–900 wide and 120–360 high. |
| Background opacity (%) | 0 transparent to 100 opaque; default 25. |
| Corner | 0 bottom-left, 1 bottom-right, 2 top-left, 3 top-right; default 0. |
| Horizontal / Vertical position | Move inward from the selected corner: 0% at that edge, 50% centred, 100% at the opposite edge. |
| Record session laps in memory | On by default. Turning it off preserves completed laps but discards the partial active lap. |
| Debug enabled | Off by default. Enables the F6 **Debug ON/OFF** button beside **Close**. The strip starts visible. Hiding it keeps callback interval collection running and lasts until the recorder resets or you restore the strip. |
| F6 axis | 0 for approximate corners, 1 for distance in metres, 2 for both. |
| Lap review key | F6–F12; default F6. Saved settings in older profiles may still use F8. Avoid bindings used by the game or other addons. |
| Hide live HUD in garage and menus | On by default. Turn off temporarily to see HUD status messages when diagnosing telemetry. |
| Enable performance profiling | Off by default. Turn on to collect the four overlay CPU timings in `swofty/perf.log`. Turning it off stops new timing samples on the next paint. Lap recording has its own toggle. |

The full live panel stays inside the screen. Mouse dragging to reposition it is not implemented.

## Review and compare laps

1. Keep the master toggle and **Record session laps in memory** on. Enable UDP before driving the laps you want to review.
2. Complete laps, then **pause mid-session**, or return to the garage unpaused.
3. Keep the game window active and press **F6** or your configured review key.
4. Open either lap selector. Use **Change driver** to browse another participant’s completed laps, then pick a lap. The cyan trace represents X and the amber trace represents Y.
5. On **Speed**, move the cursor over either graph to compare the two peak speeds recorded in the same 16 m section. The lower graph shows X minus Y in km/h. Positive values favour X and negative values favour Y. Select **Show lap delta (s)** beside the **Speed difference** heading for elapsed time X minus Y. Negative means X is ahead. Select **Show speed diff.** to switch back.

| Control | Action |
| --- | --- |
| Mouse wheel over graphs | Zoom |
| Drag on graphs | Pan |
| ERS lower graph | Choose **Deployed** for lap energy, **Stored MJ** for battery energy or **Charge %** for native player battery state. Opponent energy requires public telemetry. |
| Reset view | Fit the full lap |
| Clear comparison | Remove Y |
| View (Inputs, Gear, ERS, Wheel slip, Aero height) | Switch between overlaid traces and separate X/Y lanes |
| Escape | Dismiss an open selector first, otherwise close review |
| Close or configured review key | Close review and release focus |

The graphs align by distance around the lap. Pedal data use 2 m sections and extended channels use 16 m sections. The speed difference is available only where both laps have speed coverage. Lap delta uses the nearest visible 16 m marker. The recorder estimates crossing times between adjacent valid lap clock samples and uses the recorded lap times at the finish. Missing timing appears as a gap. The cursor shows seconds to three decimal places, with accuracy dependent on packet frequency.

Lap labels include **Invalid**, **Partial**, **Out lap**, **In lap** and **No trace**. Partial or incomplete laps may not support a full comparison. **No trace** means timing metadata is retained without detailed pedal data. A final lap can have an unknown time if no authoritative timing transition arrived.

The live HUD hides while review is open. Review closes when resuming on track, Alt-Tab, session replacement, master disable or another addon taking focus. Close review before naming a setup or operating flashback controls so the game receives keyboard and mouse input.

Review focus does not block controllers or wheels, and DirectInput wheels may not appear in its controller snapshot. These restrictions mitigate input capture problems; the reported stuck-throttle behaviour still needs in-game verification. The addon does not write vehicle inputs. See [setup visibility notes](SETUP_NAMING.md) and [multi-driver review](MULTI_DRIVER_REVIEW.md).

## Recording limits and data

- Laps stay in memory only. There is no disk telemetry recording, export or upload.
- Exiting the game or a session reset clears recordings. Rewinds clear X/Y selections, retain earlier laps and the affected lap prefix, and delete the abandoned suffix and later laps. The boundary bin is discarded; rewritten laps are marked partial.
- Each driver (up to 22 in format 2025 or 24 in 2026) retains up to 78 detailed completed laps plus an active lap. The track length determines the space per trace and can reduce the quota equally for all drivers. F6 shows the session quota. Later laps retain timing and show **No trace**, up to 1,024 metadata entries per driver.
- The recorder reserves startup backing within a 192 MiB budget. The validated track length determines the storage used by each driver. See [multi-driver review](MULTI_DRIVER_REVIEW.md#memory-and-race-length) for examples.
- Recording requires a track ID from 0 to 127 and a lap length of 100–16,384 m. Layouts without a matching outline still support distance-based review.

## Troubleshooting

| Problem | What to check |
| --- | --- |
| No panel while driving | Check the addon is enabled in the profile used to launch the game, the master toggle is on and the experimental overlay feature is permitted. Check all UDP settings above. Restart after changing enabled addons. |
| No panel in garage/menus | Expected with **Hide live HUD in garage and menus** on. Leave the garage for the live graph; use F6 for garage review. |
| Waiting for UDP session or pedals | Check address, port, format and UDP Telemetry above. There is no native-input fallback. The waiting label is hidden while paused or in a known garage. |
| UDP port 20777 unavailable | Close other apps listening on that port. Automatic retries continue while enabled. The port cannot be changed in this version. |
| F6 does nothing | Pause the game or return to the garage with fresh UDP lap data. Keep the game window active. Check the master toggle and configured key. Recording can be off when browsing retained laps. Older cores without overlay input v3 cannot open review. |
| No completed laps | Enable recording and UDP before driving, then complete a lap. Session resets clear recordings; rewinds remove only the superseded section. |
| Frozen trace or gaps | Pause events freeze the trace. Missing data is unavailable, not zero. Queued packets are discarded after interruptions, which can briefly show waiting. |
| History disappears after flashback/restart | Session changes clear history; rewinds remove the affected suffix and later laps. |
| Review closes unexpectedly | Resuming on track, session changes and loss of window or addon focus close review. |

Inspect `swofty/loader.log` for entries containing `[input-overlay]`. For a [bug report](https://github.com/L0G4NN/F125-Input-Overlay/issues), include addon, launcher/core and game versions, telemetry settings, steps to reproduce and relevant log lines. Check logs for private information before sharing.

## Disable or remove

Exit F1 25, then disable the addon in your Swofty profile. Use launcher's addon management to remove the package if desired. No save changes are performed. Recorded laps are lost when the game exits.

## Validation status

Windows AMD64 compilation, addon exports, system DLL imports, package structure and synthetic packet/trace checks are documented. These checks do not establish successful installation or in-game compatibility.

Actual import/load, keyboard/mouse/controller/wheel behaviour, pause/flashback handling, setup naming, race finalization, settings persistence, coexistence and performance still need game testing. Linux/Proton, VR, HDR/frame generation, multiplayer and split-screen are outside the supported scope. Both UDP formats have synthetic coverage only. See [conformance](CONFORMANCE.md) and the [test plan](TEST_PLAN.md) for details.

## Dominance and circuit axes

Press F6 while paused or in the garage and open **Dominance**. Choose X and Y from the normal selectors. Hover over the map or the numbered strip to inspect a section. Click to pin it, then click it again or use **Unpin section**. Cycle the resolution button between Broadcast (24), Detailed (48) and High resolution (96). The full circuit remains visible independently of the graph zoom.

| Mode | How to read a win |
| --- | --- |
| Time | Shorter elapsed time between the same two distance markers. A driver can win a section while losing the lap. |
| Avg speed | Higher distance divided by elapsed time. This ordinarily gives the same winner as Time. |
| ERS | Greater increase in cumulative deployed energy between the first and last available samples inside the section. This estimates deployment in MJ and does not measure efficiency. Restricted or interrupted data stays blank. |
| Field | Quickest eligible timed section for each car across its retained laps in this session. Invalid, in/out, timing-only and untimed laps are excluded. A partial lap can contribute a continuous section. At least two cars must qualify. The display checks one car per paint and shows no provisional winners. |

The Dominance map and numbered strip use team colours. The teammate with the lower race number gets the darker shade, with car slot breaking any number tie. Swapping X and Y keeps each driver’s shade. Comparing two laps from one driver keeps cyan and amber. For teams outside the standard F1 palette, the panel uses a shared livery accent when available and gold otherwise.

In Field mode, **Mini-sectors won** lists each winning team’s drivers side by side, including a teammate with zero wins. Hover over a section or pin it to highlight the winner and see the lap and margin. Grey means no comparison. White means tied at the displayed precision. Section edges use the nearest available 16 m grid boundaries and the finish uses the recorded lap time. First and last speed peaks represent the first and last 16 m bins, not exact boundary speeds.

The circuit name and approximate turn markers use the game's track ID and a length check. The embedded outlines are schematic. A complete, plausibly spaced local racing line from the session replaces the outline when available. Exact-frame position sampling skips pit-lane entries. The line can combine samples from several laps. Turn positions remain estimates, particularly for reverse layouts. Zoom in to separate crowded labels. Custom layouts keep metre axes and the numbered strip while recording 192 position samples. With UDP 2025, Swofty can also send the addon/track key in packet 200. The recording works without this optional packet.

### Diagnostics

The strip reports connection status, format, current session number, last session exit reason when available, rejected packets, track capacity and occupied lap slots. Rejections count invalid Session or Telemetry headers, session mismatches and discarded pedal packets since addon load. The memory line switches to the ERS comparison when both sources are available. The displayed mean absolute difference uses nearby samples from the same lap within 50 ms and 8 m. This is a timing-sensitive diagnostic. Memory figures cover the recorder only. The Hz value measures accepted local pedal samples per second. The graph freezes the last ten seconds of on-track overlay callback intervals in 100 ms peak buckets when you pause or enter the garage. The last paint and rebuild values are CPU timings. Vertex usage is an estimate based on six vertices per line, rectangle or ASCII glyph. A compact summary appears when drawing space is limited. GPU work, displayed FPS and frame generation are outside these measurements. Log profiling remains a separate setting.
