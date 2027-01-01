# Fellwater graphics audit · 31 December 2026

UE 5.9 Development, Windows DX12, RTX 3080 10 GB, i5-14600KF, 16 GB system RAM.
The VS Code **Fellwater: Play** launcher ran in a 2560 × 1440 window, 165 Hz SDR.
The viewport and output matched in all 81 retained intervals. The project uses
deferred rendering. No changes were made to the desktop or monitor.

## Intermittent full-screen flashes and shadow flicker

**Unresolved.** No qualifying flash in 14,338 scene samples and 14,959
application backbuffer samples. The largest short whole-frame excursion was
1.01/255 in the valley with FXAA. Neither channel triggered a large local
event. These windows cannot rule out fine shimmer, slow changes, a rare
event outside the samples, or flicker between presentation and the display.

- Measured each channel at 128 × 72, in 48 tiles. A pulse lasts one or two
  observations and returns within 2/255. The global threshold is 3/255 with
  at least half the tiles moving together. A local trigger needs two tiles
  at 8/255 or one at 14/255. No dropped readbacks. At interval ends 162 scene
  and 85 backbuffer reads were still pending and excluded.
- The FSR RHI path called Slate twice per render ID. The follow-up counted
  both callbacks in order. In the four FG intervals there were 621 scene
  samples and 1,242 before Present. Swap-chain-only synthesis, VRR, physical
  scan-out and exclusive fullscreen remain unobserved. VSync on and off
  were sampled in the 165 Hz window. No display setting was forced.
- The initial forest light transition and beam activation were measured
  separately. Eye adaptation stayed fixed within the sampled intervals.
  Story fades and the authored awakening blink in `FellStory.cpp` are
  separate full-screen effects. No repeated per-tick shadow method change
  was found. No outstanding streaming requests were observed during sampling.
- CSM and VSM both had RT shadows off. Active VSM was checked on the
  renderer. The moving flashlight keeps its existing shadow-map override
  even with RT enabled for other lights. WPO, virtual cache and RT instance
  culling remained enabled. No per-page invalidation or Nanite fallback
  trace was captured. A short yaw sweep does not test every LOD crossing.
- Next diagnostic if the issue recurs is a time-matched display recording
  and render log at the exact location and motion, including the light state,
  FG, window and sync settings. Do not attribute a display-only symptom to
  a shadow pass without a matching frame.

## Presets

No FG, VSync or frame limit. Engine and GPU times below are medians of
the nine scene medians. Peak local video memory is the highest sampled
RHI allocation in MiB, including resident resources carried across tests.
The published preset sweep predates the Low forest adjustment below.

| Preset | Reconstruction and input | AF | Shadows | Frame ms | GPU ms | Peak MiB |
| --- | --- | --- | --- | ---: | ---: | ---: |
| Low | TAA 1792×1008 | Auto 4× | CSM | 10.24 | 9.76 | 5587 |
| Medium | TAA 2048×1152 | Auto 8× | CSM | 12.54 | 12.10 | 5789 |
| High | DLSS Quality 1708×961 | 16× | CSM | 12.49 | 12.16 | 5856 |
| Ultra | DLAA 2560×1440 | 16× | RT | 20.25 | 19.78 | 6213 |

| View | Low FPS | Medium | High | Ultra | High / Ultra 1% low |
| --- | ---: | ---: | ---: | ---: | ---: |
| Valley | 97.5 | 83.2 | 81.2 | 52.3 | 71.9 / 50.2 |
| Highway | 97.9 | 79.6 | 81.2 | 49.4 | 75.1 / 47.8 |
| DayForest | 94.1 | 76.7 | 76.2 | 41.2 | 63.4 / 39.9 |
| NightForest | 83.9 | 68.2 | 71.7 | 38.6 | 58.9 / 36.6 |
| House | 122.5 | 99.3 | 96.2 | 65.2 | 83.5 / 58.4 |
| Village | 73.0 | 62.3 | 63.7 | 43.8 | 57.9 / 42.2 |
| Castle | 72.8 | 59.8 | 66.1 | 36.3 | 60.2 / 34.9 |
| Crypt | 133.6 | 118.6 | 110.0 | 64.5 | 99.3 / 62.0 |
| Cliff | 117.6 | 96.0 | 94.5 | 63.1 | 81.0 / 56.2 |

High averaged above 60 FPS at each stop. The village and night forest
dipped under that target in the tail. Ultra was most expensive at the
castle gate. Medium sometimes costs more than High because it renders
more input pixels on this GPU. Each sample lasted about 2.2 s, or 2.95 s
in the night forest, with a stationary start and the same ±3° yaw. The 1%
low is 1000 divided by mean frame time in ms of the slowest rounded-up 1%.
Short samples are sensitive to hitches. Capture and JPEG encoding ran
outside the timed interval. Grid readback overhead is included.

## Visual checks and fixes

- **Low forest sunlight leak.** The 84 m movable sun lost its shadows after
  approximately 30 m. On the first bend, p99 luma in a 140 × 120 patch at
  (860, 470) was 209 and 208 with one and two cascades. At 42 m it fell to
  88 with either count. Read every second pixel of the native JPEG crops.
  The change is local to conventional Low forest shadows. Two 768 px
  cascades preserve near detail. The follow-up measured 11.74 ms vs
  10.93 ms previously, with the same TAA input and exposure.
- **Valley and highway.** Foliage and stone contact change across presets.
  Low is brighter in the valley. The highway shows a bright headlight
  pool in fog with the bonnet still visible. No broad white clipping.
- **Night trail.** Bark, rock and foliage stayed visible in the beam.
  The earlier solid black RT wedges did not recur in these views.
- **Hearth.** Window glazing is bright, with 2.18–2.35% of house pixels
  saturating at least one channel and no luma ≥253 at four-decimal precision.
  Door and window frames remain distinct. The village street and gate are
  darker than the windows. Crypt steps and floor remain visible. No shared
  exposure change or local light replacement was made. Still views cannot
  certify every wall seam or animated shadow.
- **Cliff.** Nearly black pixels cover 5.2–5.6% in the foreground armour,
  banner and shadows. Near-white pixels peak at 0.0069%. Snow and torch
  motion continue between frames.

## Targeted combinations

- At native 1440p the valley used engine AA IDs **0, 1, 2, 4, 5** for Off,
  FXAA, TAA, TSR and SMAA. Median frame times were 15.14, 15.22, 15.12,
  16.50 and 15.30 ms. MSAA requires forward shading.
- With a plugin enabled the view reported its own temporal provider.
  DLSS inputs from DLAA to Ultra Performance were 2560×1440, 1708×961,
  1485×836, 1280×720 and 853×480. FSR used 2560×1440, 1707×961, 1506×848,
  1280×720 and 854×480. No stacked DLSS, FSR or TSR pass was requested.
  A 50% sharpness test read 0.5/0 and 0/0.5 for tone mapper/FSR respectively.
- AF observed 1, 2, 4, 8 and 16. Convolution selected FFT bloom. The
  combined optics test recorded DOF on, grain 0.10, fringe 0.15 and
  motion blur 0.30. Shutter and lens settings were held at preset values
  for the main sweep.
- High GPU ms for CSM / VSM / RT were 12.16 / 12.81 / 12.47 in the valley,
  12.32 / 16.49 / 15.50 at night and 9.05 / 8.68 / 9.28 in the crypt.
  Shadows off provided a separate control. FSR 2× generation with DLSS
  Quality gave 65.4 engine FPS / 130.8 RHI presents per second in the valley
  and 58.9 / 117.7 at night. With FSR Quality the pairs were 60.0 / 120.1
  and 60.2 / 120.5. DLSS FG was unavailable on this card.

## Evidence and scope

The local comparison viewer and measurements live in
`Saved/Screenshots/GraphicsAudit/Compare.html` and `Measurements.csv`.
Git excludes this review folder. Each sheet contains four native captures, ordered Low and
Medium above High and Ultra. ForestReach instead isolates distance by row
and cascade count by column. The initial Hearth captures showed the loading
overlay because the audit skipped its countdown. Only the corrected Hearth
pass and corrected FG intervals are included.

The Development check uses `-GraphicsAudit` and an isolated
`-GameUserSettingsINI=<absolute path to Saved/GraphicsAudit.ini>` on the
Play entrypoint. Start with a fresh audit profile. The menu exercised
staging, reset, discard, gamepad events, Apply, disk and reopen. The second
process used `-AuditRestart -AuditFollowup -AuditStart=0 -AuditEnd=7` to
verify Custom on restart, Slate button clicks, the 15-second timeout at
unchanged output and the targeted comparisons. Another resolution and
window mode were selected only in the draft. No physical controller,
mode switch, forced write failure, legacy-profile fixture or HDR test.

A separate UI-only pass with `-AuditRestart -AuditLayout` checked the title,
settings, driving prompt and idle arena HUD at 1440p. Slate measured
2252.8 × 1267.2 for the page. At 3840 × 2160 the same calculation gives
3379.2 × 1900.8 with 102 px rows and room for all eight rows. This is a
layout calculation. Physical 4K and console checks remain open.
