# Overlay architecture

Swofty loads the Windows addon and supplies lifecycle events, settings, draw calls and overlay input. The addon reads EA format 2025 or 2026 UDP on loopback port 20777. The render callback owns the socket, live trace, recorder and review panel. Settings and lifecycle notifications cross into it through atomics.

| Component | Responsibility |
| --- | --- |
| `src/swofty/plugin.cpp` | Initialize the addon, receive UDP, apply settings and draw the live HUD |
| `src/swofty/live_charge.hpp` | Check an atomic Swofty Live player snapshot, distance and lap before recording battery charge and comparing energy sources |
| `src/core/receive_gate.hpp` | Schedule socket retries. Drain the receive queue after startup, reset, pause transitions, a render stall or an exhausted packet budget |
| `src/core/udp.hpp`, `trace.hpp` | Validate local pedals, reject duplicates, track source identity and maintain bounded time history |
| `src/core/multi_review.hpp`, `lap_review.hpp` | Manage the session, participant identity, track-sized storage, per-car lap lifecycle and final timing |
| `src/core/extended.hpp`, `bin_block.hpp` | Pair channels with same-frame distance and retain extrema and continuity in fixed storage |
| `src/core/review_plot.hpp`, `src/swofty/review_panel.hpp` | Aggregate the two selected laps by distance and handle review controls, paint and focus |
| `src/core/circuit.hpp`, `circuits.inc` | Match circuit outlines and turn estimates. Pair local motion and on-track lap distance by frame. |
| `src/core/dominance.hpp`, `src/swofty/dominance_panel.hpp` | Compare mini-sectors and cache map geometry. Field scans one changed driver per paint and displays winners once the scan finishes. |

The optional F6 debug strip reports recorder usage, drawing counts and callback timing. It does not add a live HUD or measure GPU frame rate.

## Live history

The Session packet establishes the UID, format and player for both the recorder and the HUD. The render callback ignores pedal packets from any other identity. Track extension 200 can provide a custom key only when its UID, player and overall frame match a 2025 custom-track Session. The live trace holds up to 8,192 timestamped samples over a selectable 2–15 seconds. Session time determines horizontal position. Wall time detects silence. For an uninterrupted interval in which both pedal values stay identical, the live HUD draws the two endpoints. The ring still retains every timestamp. Invalid data, a rewind or an interrupted queue breaks the trace. The receive loop reads at most 128 datagrams per paint. After a queue interruption it waits for an empty socket boundary before accepting new driving samples. While paused it can still process race results.

## Review

The recorder partitions one pair of backing arrays among the field when a validated session supplies the track length. The [recorder guide](MULTI_DRIVER_REVIEW.md) covers capacity, lap ownership, timing, flashback and participant changes. The [channel reference](EXTENDED_TELEMETRY.md) lists units and packet offsets.

The F6 panel requires overlay input v3, an active game window and either a pause or fresh local garage metadata. It draws only the selected page. Input capture ends on close, context loss, reset or master disable. The [installation guide](INSTALL.md#review-and-compare-laps) describes the controls.
