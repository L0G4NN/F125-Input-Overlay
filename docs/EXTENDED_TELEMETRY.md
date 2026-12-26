# Extended telemetry review

Open F6 while paused or in a fresh local garage. The panel opens on Speed the first time. Choose the X and Y laps from the toolbar. Selections and distance range carry across pages, and only the visible page builds its graphs. The Speed page always overlays X and Y. On Inputs, Gear, ERS, Wheel slip and Aero height, **View** switches between overlay and separate lanes. Dominance has its own map and mini-sector controls.

| Page | Upper graph | Lower graph |
| --- | --- | --- |
| Inputs | Throttle (%) | Brake (%) |
| Speed | Peak speed for each lap (km/h) | Peak speed difference (km/h) or lap delta (s), X minus Y |
| Gear | Peak speed (km/h) | Gear (−1 reverse, 0 neutral, 1–8 forward) |
| ERS | Instantaneous MGU-K power (kW) | Choose lap deployment (MJ), stored battery energy (MJ) or player charge (%) |
| Wheel slip | Signed slip ratio | Slip angle, raw reported value |
| Aero height | Front plank-edge height, raw reported value | Rear plank-edge height, raw reported value |

On Speed and Gear, each speed trace follows the highest recorded speed in each 16 m distance bin. The difference is calculated for each matching bin before the display combines bins into columns. For example, peaks of 335 km/h for X and 325 km/h for Y give +10 km/h. The lower graph uses a symmetric scale around zero. Bins without coverage from both laps have no difference value.

The Wheel button cycles rear left, rear right, front left, front right; each wheel's two channels are recorded independently. These are the requested wheel-slip metrics, not an automatic lock-up/understeer diagnosis. Aero height is plank-edge height, not the suspension setup slider.

The official Motion Ex field comments explicitly specify radians for the front wheels' steering angle. The live HUD converts this to signed degrees, labels it **Front-wheel angle**, and shows `--` after 500 ms without a valid update or after a discontinuity. It is not physical steering-wheel rotation. It works independently of lap recording and does not require the review pool.

The pinned EA field comments do not explicitly state units for wheel slip angle or front/rear aero height. Those values are deliberately retained and labelled raw; no unverified degrees/millimetres conversion is applied. Real-game validation is needed before assigning display units. Negative values are retained rather than clipped away.

## Sectors

Dashed vertical lines show the starts of S2 and S3 from the Session packet's distances in metres. They align across both graphs and X/Y lanes and follow zoom/pan. Missing, nonfinite, reversed or out-of-track boundaries suppress markers; sectors are never guessed by splitting track length into thirds. Start/finish is the lap plot's 0/track-length extent.

## Recording and bounds

The original pedal pool remains 2 m min/max bins. Sixteen channels use 16 m min/max bins for speed, gear, MGU-K power, deployed energy, stored energy, native player charge, four wheel slip ratios, four wheel slip angles and two plank heights. This retains short extrema within each bin, but cannot retain their exact order/location within 16 m. Zoom cannot recover that discarded resolution. Gear connections are stepped; other connections follow the upper envelopes, without smoothing.

See [recorder capacity](MULTI_DRIVER_REVIEW.md#memory-and-race-length) for the current per-driver quota and memory budget.

Status/Motion Ex/Telemetry values pair independently with validated Lap Data using exact overall frame IDs, with at most 100 ms source-time and receipt-time separation. An eight-slot fixed pending ring tolerates packet arrival order without borrowing a previous frame's distance. Missing packets are unavailable, never filled with cached values or zero. A decrease in cumulative ERS deployment breaks the series. A reset within a 16 m bin hides deployment for that bin while preserving independent channels. Completed laps are sealed against late writes so cached plots stay consistent. Channel predecessor links break after gaps; a discontinuity within one bin conservatively hides that bin. Session, identity, disable and flashback resets clear pairing/live steering and invalidate traces using the existing generation policy.

F6 caches four 352-column traces. Above an estimated 1,750 trace quads, the panel combines adjacent columns into 176, retaining extrema and continuity breaks. This reserves at least 980 quads for controls and labels within the 16,384-vertex test budget. Speed reserves the full lower plot cost in both delta modes so the upper traces stay fixed. No graphs build/draw while review is closed. The nonblocking socket and 128-datagram-per-paint limit are unchanged; no second socket, worker thread, telemetry upload or game input writes are added.

## Verified format and offsets

EA F1 25 UDP specification v3, format 2025, packet version 1, 29-byte header:

- Session 1, 753 bytes: sector 2/3 distance at packet offsets 745/749.
- Telemetry 6, 1352 bytes: 60-byte per-car stride; speed at car +0 (uint16 km/h), gear at +15 (int8).
- Status 7, 1239 bytes: 55-byte stride; MGU-K power at car +33 (W), deployed energy at +50 (J).
- Motion Ex 13, 273 bytes, player only: four slip ratios at packet +93, four slip angles at +109, front wheels angle at +197 (rad), front/rear plank height at +217/+221. Wheel arrays use RL/RR/FL/FR order.

Exact lengths, format/version/player/splitscreen, finite values, defensive magnitude limits and per-stream order are checked before indexing/storing. Defensive bounds are malformed-input limits, not claimed physical ranges. Unsupported packets are ignored. The 2026 decoder shares the 29-byte header. Session has 926 bytes, Lap Data 1,399, Motion 1,325 (54 per car), Participants 1,470 (60 per car), Car Telemetry 1,448 (59 per car), Car Status 1,445 (59 per car), Final Classification 1,134 and Session History 1,460. Motion Ex retains its 273-byte layout. Car Status supplies stored joules at +37 in both formats and deployed joules at +50 in 2025 or +54 in 2026.

## Battery charge

The optional native lower graph uses 100 × stored joules / capacity from the same Swofty Live player snapshot. The session and car reads must share one new sequence number. Native lap 0 matches UDP lap 1. The UDP lap sample must be on track, at most 100 ms old and within 16 m. Missing fields, an invalid capacity, a different lap or a stale snapshot produce no new percentage. The addon never assumes a fixed battery capacity. The separate Stored MJ graph uses UDP and respects each driver's telemetry permissions.

## Validation

`bash scripts/test.sh` includes extended decoding, truncation, signed gear, nonzero-player stride, independent packet order, exact-frame pairing, stale steering, missing status, invalid sector, poisoning and storage checks. Panel tests populate every channel and exercise all pages with X/Y, sector lines and cursor, checking the geometry budget. The deterministic fuzzer includes Status and Motion Ex and all extra plot channel pairs; the benchmark feeds all four data packet types at 0/78/128/200 completed laps.

These are synthetic checks. Windows cross-compilation is not evidence that fields are available in every session or that game input/performance is unaffected. On a gaming PC check S2/S3 against track timing lines, speed/gear against the HUD, ERS power versus cumulative deployment, each selected wheel, raw height/angle values, signed steering centre/full lock, UDP loss, flashback, full races and disabled/enabled frame-time comparisons.
