# Swofty reference review

Reviewed 15 November 2026 against https://f1.swofty.net/reference/ and the pinned MIT SDK at `5d538d9a0afd6f90a417118807d86a5beb9e9c71`.

This is a source and package contract review, not certification of game compatibility. Runtime acceptance remains open.

| Area | Project decision and evidence | Status |
| --- | --- | --- |
| [Manifest](https://f1.swofty.net/reference/addons/manifest.html) | Schema 1, lowercase dotted ID, semver, author L0G4NN, repository URL, native DLL operation, core dependency, overlay and telemetry experimental features. No unrelated registry/game content. | Checked against documented fields; actual launcher validation pending |
| [Settings](https://f1.swofty.net/reference/addons/settings.html) | All options use native bindings; slider ranges have integral steps, at most 100, and defaults on the grid. Reads and watches use documented C ABI types; finite values clamped. | Source/package checks pass; live changes/persistence pending |
| [Overlay](https://f1.swofty.net/reference/std/overlay.html) | API v5 with runtime-gated v3 overlay input; framebuffer size queried per paint, top-left coordinates, RRGGBBAA, scale min(width/1920,height/1080). Registration retries through on_frame. Paint/Feed/socket have one render owner. | Source checked; actual painting pending |
| Overlay cost | Bounded 8,192 samples and 128 receives per paint. At 60 Hz, 5/15 seconds produce about 600/1,800 trace lines; pinned renderer batches compatible geometry. No logging per normal frame. | Bounded work verified; game CPU/GPU frame-time budget unmeasured |
| [Events](https://f1.swofty.net/reference/std/events.html) | Session and pause handlers publish atomic flags; render owns mutable history. Queue gate breaks after reset, pause/resume and render stalls. Optional event hooks may be absent on older cores. | Regression tests pass; event delivery/game lifecycle pending |
| [C ABI](https://f1.swofty.net/std/abi.html) and [compatibility](https://f1.swofty.net/std/compatibility.html) | Exports Init/Api=5, validates required API tables, registers ON_LOAD. No registry records/services/hook points are provided, so no Register export is required. Existing native interfaces remain documented as supported. | Windows x64 compilation/export inspection; runtime load pending |
| [Packaging](https://f1.swofty.net/reference/addons/publishing.html) | `.swoftyaddon` and ZIP contain root swofty.json, compiled DLL, instructions, build info and licence notices. No game assets, logs or generated source artifacts committed. No automatic publishing. | Archive validation pass; actual install/build pending |
| [Testing](https://f1.swofty.net/std/testing.html) | Portable trace/parser/layout/queue tests with GCC; sanitizer runs and Zig cross-build. Follow install, enable, build, run and logs on a Windows game PC before claiming support. | Local checks pass; Swofty game tests/performance/persistence pending |

## Deliberate limits

- Uses custom EA UDP 2025 and 2026 decoding because the pinned native telemetry fields do not establish per-packet freshness. This is an adapter choice, not a Swofty-provided receiver. Nonblocking loopback receives remain on render; first socket setup can have one-off cost.
- Empty-queue recovery rejects local receive backlog after interruptions. UDP cannot prove end-to-end packet age or authenticate senders. Recently retired session IDs are bounded to 64 entries.
- Socket/callback lifetime is the game process. Restart after changing enabled addons; the native Show overlay toggle releases the socket. Hot DLL unload is not claimed.
- Minimum launcher range describes required interface availability, not tested game support. No tested platform/game-build claims are added without evidence. Linux/Proton, VR, multiplayer, split-screen, HDR/frame generation remain unsupported or untested.
- No registry content, game modifications, launcher plugin, custom UI scenes, saves or publishing integration are part of this addon; those reference sections do not apply.

## Manual completion

Install the `.swoftyaddon` on the Addons page (or `swofty addons install FILE`), enable `l0g4nn.input-overlay`, run `swofty build`, then `swofty run --apply` and `swofty logs`. Verify settings restart persistence, game pause/resume and flashback, new sessions, port conflict, disable/re-enable, render stalls and 30-minute baseline versus enabled frame times. Record exact game/launcher/core versions and hardware in SOURCES.md. Automated game tests can be added once a supported runtime fixture is available.


See the [multi-driver guide](MULTI_DRIVER_REVIEW.md) for review controls, storage and validation.

The optional CPU timing probes use the profiling exports verified against Swofty v1.10.54 (`fb0a8f3`). The addon resolves and registers the probes at load when the exports are available. Each paint uses the current profiling setting, which defaults to off. See [late-race stutter capture](TEST_PLAN.md#late-race-stutter-capture).

### 0.5.7 review panel

Synthetic panel tests cover both delta modes, all six pages, separate lanes, open selectors and the vertex limit. The recorder allocation is unchanged. Windows launcher import and in-game frame times remain unverified.

### 0.6.0 review

Synthetic tests cover 27 layout lookups, local position pairing, mini-sector timing and gaps, ERS privacy, field ranking, debug toggling, pinning and the drawing budget. The Linux replay retained 1,540 detailed laps over 70 laps at 7,004 m and 1,716 over 78 laps at 3,337 m. Recorder backing plus state measured 200,041,384 bytes. Swofty import, corner alignment, focus behaviour and in-game performance remain unverified.

### F6 review audit

Synthetic regressions cover pit status, paired motion across interruptions, the start/finish boundary, counter resets, rounded margins, Field updates during lap finishes and map drawing at all three resolutions across 27 layouts. Two deterministic fuzz runs exercised 300,000 cases each. Dense replays retained 1,540 traces at Spa and 1,716 at Monaco across 22 cars. These checks do not establish in-game performance.

### Dominance colours (0.6.3)

Synthetic tests cover the 2025 and 2024 F1 team IDs, livery updates, teammate shade contrast, swapped selections, ties, pending results and matching map, strip and legend colours at 24, 48 and 96 sections. The decoder still accepts only UDP format 2025. Colour and legibility checks in the game remain outstanding.

### 0.7.0 validation

- Checked the vendored Swofty Live v1 prefix against 1.13.54. The session and car structures are 440 and 208 bytes in both headers. The player, ERS capacity, lap distance and sequence callback offsets match.
- The 22-car, 7,004 m replay retained 1,716 detailed laps. The 24-car, 8,192 m replay retained 1,872. The 16,384 m layout retained 912 detailed laps and timing for later laps across 24 cars.
- Synthetic checks cover session rollover, delayed packets, custom track keys, recorded maps, invalid native charge, mismatched snapshots and retry timing. Both 300,000-case mutation tests passed.
- Real-game session changes, socket recovery on Windows, custom circuit alignment, native charge availability and timing still require testing.
