# Fellwater

Fellwater is a first-person UE 5.9 demo. The original valley and masked
wight are based on the supplied landscape views and character illustration.
The story continues through Hearth Vale and Blackspire Hall to
Stillreach. The portal below the hall leads to the strand.
See the [location menu](README.md#fellwater-menu-and-prompts) for direct starts.
The frame-rate target is approximately 60 FPS at 2560 × 1440
on a 10 GB RTX 3080, i5-14600KF and 16 GB system RAM, subject to visual quality.

## Main integration · 1 January 2027

The current UE 5.9 source includes the village residents, Shepherd's Lane,
the castle and portal route, Stillreach, Duel Arena, the route
fixes, loading art, display settings and SDR calibration. The original
arena combo at rest retains the restored 0.8 cuts. Directional attacks,
tap defence and counter cuts are shared across the two arena styles.
The Windows playtest still uses the earlier
0.9.0 source. The checklists below combine historical tests, later fixes,
manual reviews and future work. An unchecked item can describe a test
that has never run or a result specific to an older build.

**Verified in Development.** The VS Code build task found the target up
to date. One launch through the profile's game executable with the
[layout check](README.md#development-checks) reached the title, settings,
Green Forest drive and idle arena HUD. All eight captures were 2560 × 1440
in a window with TAA at 100% scale, upscaling and frame generation off.
Duel initialised 17 simulated bodies and 16 joints. The process logged
`FellLayout complete` and exited normally. The check used scripted input.

### Current priorities

- **Next route check.** Walk from the village to the throne without
  checkpoints. Recheck the second riser where GateCrypt stopped, use the
  lever, climb back up, then descend and cross to Stillreach. Review village
  streaming, shadows, footsteps, music transitions and frame times in motion.
- **Image stability.** Full-screen flashes remain unresolved. Capture an
  occurrence alongside render and display timing. The short
  [graphics audit](GRAPHICS_AUDIT.md) did not establish a cause.
- **Interactions.** Review the residents' delivery and Rowan's speech,
  plus the outstanding Duel contact, rematch and controller checks.
  The existing arm-clearance measurements still require visual review.
- **Compatibility and packaging.** Physical display changes, 4K, HDR,
  gamepad use and the current cooked route need separate verification.
  Review redistribution rights before a new release.

## Changes since the 0.9.0 playtest

### Display, graphics and image stability audit

- [x] Split Display and the four Graphics categories. Verify staged edits,
  reset, discard, a single Apply, isolated disk settings and a Custom
  profile across a process restart. Check the 15-second timeout using
  the unchanged window size. Keep SDR calibration separate from exposure.
- [x] Fit the menu, HUD, subtitles and prompts to the output. Keep gold
  selection marks clear of the first letter. Inspect the title, settings,
  steering hint and arena bars in a 2560 × 1440 window. Check 4K by layout
  calculation only.
- [x] Compare four presets over nine viewpoints and retain 81 measured
  intervals with targeted reconstruction, shadow, FG and optics controls.
  Isolate the Low forest leak to shadow distance and verify 42 m coverage.
  See [graphics measurements and scope](GRAPHICS_AUDIT.md).
- [ ] Reproduce the reported flashes with paired display and render evidence.
  The short route had zero threshold events in 14,338 scene and 14,959
  pre-Present samples. Retain the issue below until the cause is known.
- [ ] Verify physical mode-switch rollback, window resizing, device input,
  long translated labels, subtitles at viewing distance and 4K/console safe
  areas on suitable hardware. Recheck a legacy profile and failed saves.

### Night trail, movement and image stability

- [x] Reproduce hard black wedges on bark and rock by switching just the
  flashlight back to inherited ray shadows. Compare `RayControl`, `Ultra`
  and `High` from one position. Use shadow maps for the moving beam and
  keep the sun's RT option. Remove the default Ultra distance blur and
  diffusion. Migrate exact matches for the previous Ultra preset.
- [x] Compare leather and rubber prints under the same light. Narrow the
  traveller's lateral stride and ease reversals. Across 119 side-step frames
  the maximum ankle offset was 33.75 cm and hip correction was 0.01 cm.
- [x] Add **Sprint mode**. Verify Toggle on a profile without the key,
  save and reload both modes, and check Shift and L3 events. Speed changed
  from 505 to 205 cm/s on a second tap or on release in Hold mode.
- [x] Compare the same short sprint in a 2560 × 1440 Development window.
  Median / p95 engine frame times were 14.91 / 15.76 ms on High with DLSS
  Quality, 17.29 / 17.84 ms with FSR 2x added and 21.78 / 22.50 ms on
  Ultra with DLAA. Ultra remains over the 16.67 ms target. Including a
  longer run with DLSS Quality, RT and FSR 2x, the screen grid detected no
  broad single-frame flashes across 1,241 presentations. See
  `Saved/Logs/NightTrailReview.log` and `Saved/Logs/NightTrailDetail.log`.
- [ ] Capture the intermittent flicker during a longer night run, matching
  fullscreen transitions with the presented frames and a display recording.
  Check local texture shimmer separately. The windowed samples cannot
  establish a monitor fault or rule one out. Check a physical controller
  and the cooked decal in the next playtest.

### First-run SDR image calibration

- [x] Provide black level, white level, gamma and matching display patterns.
  Keep the saved curve independent from scene exposure and graphics presets.
- [x] Verify first entry, Preview, Reset, Continue, the saved file, title
  reload and cancellation from Display in `Saved/Logs/CalibrationReview.log`.
  The shader drew with test values +3, −2 and 2.35. The centre patch moved
  from code 128 to 134 while the side references stayed at 128. Both dark
  and bright step charts retained five distinct levels.
- [x] Compare High and Ultra in the same 2560 × 1440 game window with
  frame generation off. Median frame times were 12.67 ms with DLSS Quality
  and 20.16 ms with DLAA. The two-second valley pan covers one viewpoint.
- [ ] Check calibration retention after a full process restart and verify
  the shader in the next scheduled package. HDR calibration is outside this
  SDR path. Physical controller and HDR hardware checks remain open.

### Graphics controls and cinematic presets

- [x] Add the source controls for native AA including UE 5.9 SMAA, texture
  filtering, separate DLSS and FSR sharpening, camera effects and optional
  virtual shadow maps. Retain the deferred renderer and existing RT support.
- [x] Define High and Ultra, track Custom across picture settings, read old
  camera keys and keep automatic anisotropy for previous profiles.
- [x] Check Development with `-EnvironmentReview -PictureReview` in one
  1600 × 900 window. The view reported native AA values 0, 1, 2, 4 and 5.
  Filtering read back 1, 2, 4, 8 and 16. FSR used RCAS at 0.15 with tone
  mapper sharpening off. DLSS Quality and DLAA used 0.10 and 0.05 with
  RCAS off. Confirm the earlier Ultra bloom kernel, far DoF, menu and settings
  round trip in the isolated session. See `Saved/Logs/PictureReview.log`.
- [x] Measure the same pan on High with conventional and virtual shadow maps
  at 1° with RT off, then Ultra with RT on. Median GPU time was 9.22,
  9.57 and 12.10 ms respectively. See README for frame and GPU p95.
- [ ] Check temporal shimmer on the fine fern leaves beside the wall
  during sustained movement. The six review captures show differences
  in shade and distant focus but cannot establish stability over time.
- [ ] Verify packaged SMAA textures, bloom kernel and shadow shader
  support when the next package is scheduled. Check sustained 1440p
  performance on the other maps.

### Demo playthrough follow-up

- [x] Drive the pedals from throttle and braking. Limit the seated view,
  share the knight's stride with the traveller, lower the running arms,
  relax idle fingers and implement the original Hold sprint mode.
- [x] Adjust the road profile, lines, tracks, tree cover, windfall and
  night transition. Strengthen wet tread detail. Expose camera diffusion,
  bloom and motion blur. Extend shadow range and revise the RT geometry budget.
- [x] Gate Story fire on the rear torch prompt. Close the barred window.
  Slow light cuts, brace small doors with one palm and protect residents
  from attacks. Adjust the hat, vigil and delivery route.
- [x] Check the route in Development at 1280 × 720 using checkpoints.
  In Route35, releasing sprint changed speed from 505 to 205 cm/s.
  Story fire was unavailable before the rear torch and lit afterwards.
  In Route35B the attack input facing Ellis was blocked and he delivered
  the chest. The later speed sample on the forest path was stationary.
- [ ] Check sole contact behind the wheel, forest clearance, the delivery
  and night lighting beyond the tested trail section. Measure RT
  residency and shadow transitions on the full climb. The test applied
  the 640 MiB pool but went directly to the gate checkpoint.
- [ ] Finish arm clearance on the knight. In Route35B all four cuts hit,
  the parry and execution triggered, and the blade crossed the aim point
  in all five checks. The arm clearance warnings fell from 83 to 32
  across 4,474 final samples. At 0.345 s into Riposte, clearance improved
  from −59.88 to +22.12 mm. Some other cuts got worse.
  These are measurements, not confirmed visible intersections.

  | Action | Recording time (s) | Stroke time (s) | Remaining concern |
  | --- | ---: | ---: | --- |
  | Rising | 4.6705 | 0.5391 | −57.55 mm between arms, left little finger up to 5.72 mm into the grip |
  | Forehand | 32.3822 | 0.5961 | −33.94 mm between arms, edge deviation 89.3° at stroke time 0.3831 s |
  | Backhand | 45.6494 | 0.1271 | −6.62 mm between arms. At 0.437 s the cuff hides the hands but leaves the reticle visible |
  | Execution | 48.2943 | — | −27.50 mm between arms |

  The named captures show no clear hand crossing. The worst samples were
  out of view. There are no numbered film frames for those instants.
  The 113–117 ms intervals around the riposte do not establish a wrist
  flip. Review the intermediate poses, thumb, idle, draw, stow and spell
  transitions before signing off on the full animation set.

### Blackspire Hall and the portal

- [x] Model the hall, east window, ruined piers, fallen galleries and the
  enthroned king. Leave both upper stairs blocked. Bind the old lever to
  the split seal, its rising rail and the stone sounds.
- [x] Build the spiral, lower passage and ring. Join the weathered keep
  to the hall on the Hearth map. Keep the two-handed gate push and
  align the light through the breach with the moon over the village.
- [x] Connect the catacombs to [Stillreach](#stillreach)
  by lighting the ring with E / Y, waiting for the runes and walking in.
  Retain some indirect light throughout the spiral and let the player's
  eyes adjust to the dark. Hold both leaves under pressure all the way
  to their 31.5-degree stops. Only the initial latch can fall back.
- [x] Replace the hand pull with a context action. Keep movement and
  view controls available as the mechanism turns. Tie the rising rail
  to the end of the lever stroke.
- [x] Soften the light at the roof breach, join the cave ceiling and
  seat the exposed rock scans in the floor. Check the passage clearance.
- [x] Route35B reached the threshold without a map change, confirmed that
  both upper stairways blocked the player, opened the well in 7.30 s and reached
  the crypt 8.4 m down. The portal became ready after 3.61 s. The knight
  crossed 2.54 s later, triggering one load of the former destination.
  Repeat the crossing for Stillreach.
- [x] GateCrypt at 1280 × 720 held the door clock at 1.243 s during
  a 0.48 s pause. Both hands were visible looking straight ahead when
  they met the gate and when pressure resumed. At 2.491 s the outer
  edges of the gloves left the frame. The gate reached both stops
  after 2.8 s of pressure and the knight walked through.
- [ ] Check the front steps of the throne dais. The centred GateCrypt
  walk stopped at local X 5768, Y 0, capsule Z 110.17 on the approach
  to the second riser. Route35B had reached the throne on this path.
  Starting at the lever skips this approach.
- [x] CryptDescent started at the lever in Hearth. The treads, handrail,
  timber supports, floor and dormant portal were visible without fire.
  The flame lit the nearby stone and bones at the bottom of the stair.
- [ ] Review the return climb, the rail at jump height and the acoustic
  balance on headphones.
  Check the portal snow and wind in motion and the new destination in a
  cooked build. The editor reported high texture compilation memory
  estimates during travel. It completed the crossing and exited normally.

### Duel Arena · Court of Eight

- [x] Keep the original knight and fit a skinned collar, shoulder caps,
  sleeves and breeches to the shared harness. Check the helmet and both
  openings from above and below in `HarnessFit.blend` and reopen the file
  with the linked armour intact.
- [x] Add an optional Longsword trial on F7. Retain all 76 KayKit actions
  in the source library and adapt nine to the player's sword and guard.
  In `KitTrial02` at 2560 × 1440, a quickstep cost 18 stamina, a charged
  guard break (4) set up a 12 HP cut and blade contact 0.449 s into the
  rival's swing led to a head counter (6). The bout ended at 13.14 s.
- [x] Lower the trial's ready point from 40° to 19° and the close guard
  from 83° to 32°. Retime the six sword tracks, draw back at the shoulder
  and feed each linked wind-up from the previous follow-through.
  Join the waist and extend both sleeves on the 24-bone harness.
  The FBX importer rebuilt the coat bind pose during reimport.
- [x] In `KitWeight02` at 2560 × 1440, holding through expiry left the
  guard inactive. A fresh tap at 6.108 s met the blade 0.206 s later.
  The charged cut broke guard, Slice took 9.6 HP and Counter took 11.7.
  The rival's attack advanced 0.141 s in 0.206 s. All six cuts landed.
  Both palms stayed fixed on the grip. Peak elbow jolts dropped below
  6 cm per 60 Hz frame. Check the matching six images and 1,306 samples.
- [ ] Keep the forearms out of the sight line. Compare `KitWeight01`
  and `KitWeight02`. The latter keeps both hands readable in the loaded
  Chop (4), but hides them behind the bracers at +58° (3) and obscures
  the grip in stance, Slice and Counter (1, 5, 6). The left glove crops
  at −84° (2). Check the player's lining from an outside camera, the F7
  switch from the title flow and the LT edge on a physical controller.
- [x] Carry the wind-up with the shoulders and elbows. In `KitArms02`
  the blade left first-person view at full load (frames 1–2). The
  backhand still reached 87° of edge error on that pass.
- [x] Separate the light overhead from the heavy one and turn the backhand
  onto its edge. `KitEdges02` (2560 × 1440, DLSS Quality, 652 samples)
  recorded 7.3°, 8.5°, 3.3° and 2.0° at contact on Slice, Return, Drop
  and Chop. Minimum estimated arm clearance in those cuts was 20.67 mm,
  up from −53.01 mm on the previous Return. Neither palm slid. Compare
  frames 4 and 5. The point reached 27 cm behind the eyes on Drop and
  92 cm on Chop. The paired thrust started but did not register a hit.
- [ ] Clear the sight line at 3.618 s in `KitEdges02` (frame 2). The
  vambrace hides the other hand and the rival's chest until the cut
  opens out (frame 3). Check left wrist roll on Slice at 1.962 s (28.4°
  in 12 ms), bend after frame 1 (50.9° at 2.799 s) and the right wrist
  in Walk (55.8°). These are measurements without a matching image.
  Repeat the steep views with the revised grip in the next manual review.
- [x] Use a centred tap parry and short counter cut in both arena styles.
  In the default bout `Ward02` (2560 × 1440, DLSS Quality), the held
  button expired. Two fresh taps intercepted the attacking sword in the
  front guard after 0.255 and 0.109 s. Both used assistance. The counter
  hit at 0.429 s, 1.9° off edge, for 30.5 HP. Minimum counter clearance
  rose from −8.42 mm in `Ward01` to +11.77 mm in 1,100 samples of the
  final bout. Frames 1–4 show guard, clash, lift and follow-through.
- [x] Take the direction at each attack press. `Ward02` queued a light
  left cut, heavy right cut, quick forward thrust and heavy overhead on
  the back input. All four started. The right and overhead cuts landed.
- [ ] Align the guard with the incoming cut. The current fixed guard
  can meet a strike with the flat. Check the actual contact normal and
  distinguish blade contact from the assisted guard in the review.
- [ ] Check manual timing on F and LT in both arena styles. Inspect
  the distant target behind the guard (frame 1), the bracer at the left
  shoulder (5), left wrist rotation at 6.004 s (26.2°) and the right
  wrist during the thrust at 7.412 s (52.6°). Verify left-cut and thrust
  hits, direct blade contact, diagonal input and the physical stick.
- [x] Give the arena its own map and title entry. Equip the rival with
  the player's harness, helmet, grips, longsword and sword actions.
- [x] Track a visible opponent, show armour and balance, resolve weapon
  contact, interrupt swings and apply impulses to the struck limb.
  Track wear on the helm, torso, arms and legs separately.
- [x] Add flame along the blade and a short burn after contact. Author
  Last Vigil and Iron Verdict in `ArtSource/Knight/Duel.blend` and
  keep the sampled tracks in `Source/Fellwater/DuelActions.inl`.
- [x] In both knight bouts in `Mirror01` at normal speed the rival fell,
  hit the paving and got up with 17 simulated bodies and 16 joints.
  Both executions released the body. The wight fell with 23 bodies
  at 48.8 HP, hit the ground in 0.89 s and rose at 20.6 HP.
- [x] Check the revised guard and camera in `Mirror02` at 1280 × 720.
  The first swing met the guard at 0.454 s (frame 44). The riposte
  dealt 12.9 HP to the torso (49–50). The collar meets the helmet
  in stance. The overhead windup leaves the target visible (153, 362).
  Both bouts ended in victory. The blade ignited, interrupted the
  swing, scorched the arm and dealt six further ticks of 2 HP.
- [x] Show health, plate durability, stamina and short input-specific
  lessons. Check the heated blade and recovery at 1280 × 720 in
  `Weight01`. Stamina fell to 41 and returned to 100. The knight rose
  from the paving over frames 133–165. The wide stance at 69, high
  elbows at 75, bright patch at 88 and low ankle at 150 needed work.
- [x] Lower the rival's guard, limit reach at the shoulders, keep both
  gauntlets with the forearms and roll each boot through ground contact.
  Attach a cooling hot cut to the struck plate or helmet.
- [x] Check the narrower guard and contact in `Weight02` at 1280 × 720.
  Both gauntlets met their sockets in 263 samples per side. Approach
  width peaked at 22 cm over frames 37–73. The two hot cuts are visible
  at 97. The head hit at 111 interrupted the swing. The knight was back
  on his feet at 165.
- [ ] Check the later changes to the trailing boot and gauntlet roll in
  the next play session. In `Weight02` the left boot dragged about 51 cm
  at 147–155. The right wrist bent 102° at 241 on the slash follow-through.
- [ ] Refine the wrist path after Riposte (0.311–0.347 s, 50–52) and
  at the start of Rising (0.145–0.179 s, 167–168). Check the visible
  overlap against the forearm clearance estimates of −60 and −55 mm.
  The second pair is out of shot. Lower the near cuff at the Iron
  Verdict cut (0.514 s, 459). The detached hand is visible at 461.
  The previous flame covered the visor at 366–368 and 427–428.
- [ ] Check critical health, exhaustion, and the 1080p and 1440p HUD.
- [ ] Check entry from the title, defeat and rematch with a physical
  controller and include the arena in the next cooked Windows test.

### Hearth Vale, the ascent and the cube

- [x] Give each of the twelve crofts a separate roof arrangement. Raise
  four upper storeys, light the lane and frame the village with a low
  wall, five openings and a watchtower. Keep the cottages closed.
- [x] Lay 44 broken stretches of paving. Dress the yards and the ascent
  with stores, three wrecks and six woodland finds. Vary the woodland
  colours and add flowering banks in Hearth and Moonfall.
- [x] Replace the Vespers altar fittings and wax, extinguish the tapers
  and remove the two warm point lights in the saved level.
- [x] Share the two-handed push between the cottage thresholds and
  Blackspire. Place each glove on its own board and sound the bolt once
  per attempt. Only the castle gates can advance the story.
- [x] Pull the viewpoint towards the floating cube through ignition
  and the fade, with the spinning face held in the centre of the frame.
- [x] Run `-ThresholdReview` in Development at 1600 × 900. The camera
  closed from 38 to 7.5 cm in 284 samples with no reversal. All 13
  survey stops were grounded. Croft 04 caught the bolt once and
  stayed closed. Release at −212 cm reset the bar and a second push
  at +165 cm reached the cut. See `Saved/Logs/Threshold.log` and
  `Saved/Screenshots/Threshold`.
- [x] Save shader usage flags on eight shared materials and use full
  shadow geometry on the six stretches of road. Confirm in a short
  return to the watchtower that the wall has its stone finish, the
  paving has no triangular shadows and the material warnings have
  cleared. See `Saved/Logs/HearthRoad.log`.
- [x] Keep the first 80 m of oak shading and taper the response of
  distant foliage up to 205 m. In the 1600 × 900 Lane comparison,
  average Rec. 709 luma below the keep fell from 78.6 to 66.3 out of
  255 for the oak pass. The overlook, lane, two-storey cottages and
  watchtower retained their original framing. The six-second descent
  recorded 15 grounded samples with no visible band across the crowns.
  See `Saved/Logs/HearthDistant.log` and `Saved/Screenshots/OakReview`.
- [x] Applied the same distance range to the needles and impostors of
  all 23,377 Hearth spruces. The fixed editor view shows fewer pale
  crowns below the keep. See `EditorNeedlesBefore.png` and
  `EditorNeedles.png` in the same folder.
- [ ] On the next regular Hearth playthrough, check the spruce transition
  in motion. The recorded descent predates the spruce material change.
- [ ] Check for a short afterimage on release in continuous play. The
  screenshots show a faint trail on Peel and EasePressure. The large
  Brace offset in the log is a pre-solve turn of the capsule.
- [ ] Walk the other porches in Free Exploration and check the high
  road at 1440p on the target hardware.

### GreenForest, Hearth and sword review

- [x] Refit the piping and seams to the smoothed upholstery in
  `Saloon.blend`. Export only the leather changes. Check that all 40
  animation tracks and the other 39 geometry groups match the old sedan.
- [x] Correct excessive spruce normal strengths in the story forest.
  Keep the original light rig, shadow settings and tree distances.
- [x] Check the passenger seat from the wheel and compare the two
  spruces beside the road in Development at 1600 × 900. The seam now
  follows the upholstery. Bark changed slightly in the paired views.
  Deep shade remains under the branches. Short FPS samples varied.
- [x] Reuse the existing leather scan for the traveler's jacket. Check
  the cuff and shoulder in the car. Fine grain is visible on the sleeve.
- [ ] Judge seam detail up close and check the darkest bark from the
  walking path. Confirm performance on the original route at 1440p.
- [x] Compare 100 engine captures of Hearth at entry and through four
  matching turns against 158 samples of the game window. The mean
  difference over the cottage on the return turn was 0.43/255 at
  DLSS Quality and FSR 2x, 0.65 with generation off, 0.63 with
  occlusion also off and 1.32 at native TAA without generation.
  Neither view reproduced a recurring flash. Twice the first live
  frame lacked cottages despite an idle streaming queue. Cover the first
  two frames and allow two clear frames before enabling generation.
- [ ] Verify the first visible village frame at the normal arrival point.
  For recurring flashes, record the location, camera motion and settings.
  No repeated material, geometry or shadow failure was isolated.
- [x] Orient both palms against the boards from first contact through
  release. Check Moonfall and Blackspire in Play, including the release
  before the latch and a second push. Keep the original gate timing.
- [x] Move the eyes around the neck when glancing at the shoulder at
  Blackspire. Keep the palms anchored independently of the camera.
  Check heel, midfoot and forefoot support, move the grass contact under
  each boot and exclude ground decals from the armour.
  The 78° gate glance no longer showed the cut edge. Most of that arm
  left the frame. Both boots and the step at the grass edge were visible.
- [ ] Inspect the shoulder with a combined downward and sideways look
  at both doors. Check each boot over a rocky patch and in deeper grass.
  Decorative gravel still has no collision.
- [x] Move the resting right hand outside the thigh plate, widening the
  arc slightly on the backswing. Allow another 1.5 cm by the scabbard
  on the left. The draw blends out of these relaxed poses as before.
- [ ] Check the lowered fingers during an ordinary walk, looking down.
  EarlyReturn frames 00501–00509 and 00551–00556 show the old overlap.
  The new offsets were checked against the resting rig only.
- [x] Restore the paired Blender file and six action tables from
  `650b98a` (28 December). They match `b3871ef`. Restore the ready
  position, hand spacing, attack clocks, grip dynamics, chaining,
  block, riposte and impact response. Preserve the newer story,
  moving guard contacts, foliage, scabbard and articulated gauntlets.
  The Development editor target compiled successfully.
- [x] Check the restored combat sequence at 1600 × 900. The five
  attacks crossed the aim line. The guard intercepted the blade and
  a counter followed. Six inputs produced five hits and an execution.
  The rising return hit stone. See `Saved/Logs/EarlyReturn.log` and
  `EarlyReturn.csv` (3,020 samples). Film 00062 at 0.438 s into
  Backhand showed the left elbow 7.56 cm from the eyes. The arm covered
  the sight. The high cut also obscured the target in film 02235.
- [x] Restore the original single elbow solve while gripping the hilt,
  including the collar and sleeve travel. The editor build passed.
  Offline sampling of the backhand on the UE skeleton, standing at
  −5° pitch without spring lag, put the closest left elbow at 21.98 cm.
- [ ] The film predates the last arm change. Check Backhand, HighCut,
  guard to counter and the execution again in Play. Check for glove
  clipping and a wrist flip on draw and mixed cuts. Check the rising
  cut against a live target, upward look and controller feel.

### Story and environment

- [x] Teach movement, look and flashlight controls on the trail. In the
  1600 × 900 Development check the beam stayed on through a pause,
  went dark on a tap and lit again, then returned to the belt on a hold.
  Drawing after the crows worked. The unlit bend prompted for light and
  the twig sound locked the beam for the story.
- [x] Give the knight 45 to 60 seconds to explore after waking. The
  checkpoint run reached 13.86 m, with control and clear weather at
  44.496 s. The clouds gathered at 45.002 s. The strike followed at
  55.002 s and the cube was visible with control still available.
- [x] Release the gates before the bar lifts, plant both palms again
  and push through the cut. The second plant registered 0.02 cm of
  capsule clearance. Both leaves moved. See `Saved/Logs/PrologueReview.log`
  and the 35 frames under `Saved/Screenshots/Prologue`.
- [x] Match the traveler's boot roll and step sound to the ground contact.
  Offline sampling of both weighted boots on a flat surface covered
  216 combinations of gait, direction and foot. The largest drift of the
  sampled forefoot point during support was 1.04 cm. The Development
  editor build passed. The checkpoint captures predate this adjustment.
- [x] Dim the flashlight reflection on the cuff when the beam leaves
  a nearby surface. The Development build passed. Offline timing
  checks at 30, 60, 90, 120 and 144 FPS kept the probe rate at 20 Hz.
- [ ] Try a slow sidestep and backpedal across the asphalt edge after
  leaving the car. Listen for the change to gravel with no plate rattle.
  Compare the cuff in front of a rock and facing the open trail.
  Check physical controller feel, the belt clip at the bottom of
  the view and the stationary 60-second weather fallback by hand.
- [x] Align rain and foot contacts with the dry shelf and the lower
  impact pool. Offline checks against the survey covered 19,239 rain
  paths and six foot positions along 72 directions. The first flash
  now holds its peak for 16 ms before the weaker return stroke.
  The Development editor build passed.
- [ ] In the next field playthrough, compare the splash in the narrow
  ring of water with the dry shelf. Check the flash, the first reflected
  light and leaf motion after turning back towards the trees.
- [x] Extend existing woodland across exposed hills. The five saved
  levels gained 4,886 trees, including 3,836 fixed-LOD spruces beyond
  walking range. Of 11,577 sample points inside the selected stands,
  6,433 were over 8 m from a trunk before planting and none afterwards.
  Hearth already met the spacing target. Smaller shelves and thorn now
  break up the exposed banks under the castle. See
  `Saved/Logs/FellWoodline.log` for the individual maps.
- [x] Reserve the Hollow approach when rebuilding either forest. The
  bounds check passed all 3,146 saved placements and rejected four
  deliberate obstructions offline. Reordering the levels preserved
  the planting, including all 2,008 saved XY positions in GreenForest.
- [x] Cross the driving route boundary on foot in story mode.
  A single 2.47 m return kept the beam lit and the crows undisturbed.
  The player moved 0.00 cm with forward still held, then walked back
  82.36 cm. See `Saved/Logs/BoundaryReview.log`.
- [x] Leave a jump to the lower rocks at Blackspire uninterrupted.
  The first landing was 19.44 m below the start. A separate fall
  through the ground returned the knight to a firm but obscured spot.
  The follow-up checks leaves and solid obstructions at eye height.
  On the same jump, the return moved 1.92 m back along the approach
  to an open view with firm support. See `Saved/Logs/BoundaryLedge.log`
  and `Saved/Screenshots/Boundary/SafeFooting.png`.
- [x] Extend the local search when no earlier foothold is usable. In
  an offline terrain survey, all 4,525 perimeter samples had a local
  candidate at both the 2 m and 5 m margins. Previously 442 of these
  9,050 searches reached the fallback near the map origin. The survey
  excludes runtime obstacles and foliage. The Development build passed.
- [ ] During free exploration, inspect the opposite lay-by exit, the
  lower slope at the back of the keep and the outer woodland in motion.
  Check the revised fallback near trees and stone after changing
  viewpoints, with no usable trail and then a second crossing.
- [ ] Build and check the last change to recovery between steep faces.
  It covers a capsule suspended within 10 cm for 2.5 seconds in falling
  mode and a held direction after recovery. It postdates the last build.
  Confirm normal jumps, a long descent and leaving the gap sideways.

- [x] Shape the walking lines in all five saved maps, including both
  forest grids and the matching valley and crater profiles. A total of
  245 collision samples on the five active grids differed from the
  surface by at most 0.008 cm. The alternate crater grid was inactive
  during those traces. The story switched to it after the strike.
- [x] Restore readable night shadows with the moon, captured sky,
  aligned lancets and reflected light from stone. Reduce glare on the
  village road and thin the moving veil above the towers. Keep the
  unmotivated forest and night fills disabled.
- [x] Adjust traveler footing, Hollow strides, crow banking, wake-ups,
  palm support and the gate push. In the checkpoint review the Hollow
  covered 9.013 m with no missed foot traces. The cube handoff logged
  0.000 cm palm drift. The valley pickup recorded a 0.37 mm grip gap.
- [x] Walk all four Blackwater legs and reach the ending at Blackspire
  in one 1600 × 900 Development session. The four walks took 30.865 s
  over 4,430 frames, with zero airborne frames. See
  `Saved/Profiling/PolishWood.csv`. The review uses checkpoints.

- [x] Prepare the 1440p loading artwork from editable castle and crescent
  outlines and Alegreya SC lettering. Keep all 90 reflection frames at
  40 ms each. The launcher, map loader and HUD use the same atlas.
- [x] Check one windowed Development warm-up frame at 2560 × 1440.
  DLSS Quality rendered the world at 1708 × 961. The HUD matched the
  native artwork and water tile 73 (zero-based) with zero differing RGB
  pixels. See `Saved/Screenshots/Loading/PreparingGraphics-1440p.png`.
  The run stopped after warm-up. The menu review reported a missing player
  after the viewport closed. The Shipping package remains unchanged.
- [x] Separate the loading caption and bar from the artwork. Use **Loading**
  for ordinary travel and **Preparing Graphics** for shader or pipeline work.
  On a warm 2560 × 1440 Development start, the title, GreenForest preview
  and final streaming frames showed the same **Loading** text. The artwork
  matched the atlas at native size, including water frames 79, 33 and 0.
  At 12 of 24 preview frames the fill measured 180 of 360 pixels. The
  unknown-length stages showed a moving 86-pixel segment. See
  `Saved/Screenshots/LoadingStages`. The launcher parser also handled a
  recorded preparation log with 609 packages and a 2,021-job shader batch.
- [ ] Watch the launcher-to-game and MoviePlayer transitions continuously
  at 1440p on the next cold start. Confirm the graphics caption during a
  sustained live compilation and check the next cooked Win64 build.
- [x] Introduce the original island animation in the Play launcher, during
  map travel and while the scene warms up. The first atlas kept all 90 frames.
  At 1600 × 900, both Development captures in `Saved/Screenshots/Loading`
  matched the source GIF pixel for pixel. All 20 sampled transition
  frames into Hearth Vale showed the caption and background. One brightness
  spike occurred in the menu before selection. See `Saved/Logs/LoadingScreen.log`.
  UnrealPak confirmed the atlas in the local Windows package.
- [x] Build a local Win64 Shipping revision in `Saved/PlaytestFixes/Windows`.
  Cook finished with 1,269 packages. UnrealPak listed all five game
  maps, both valley meshes, the sky and stone materials and four trim
  textures. The staged sedan matches the exported file. The package has
  not been launched or published. The playtest archive remains unchanged.
- [ ] Check the local Shipping build on the story route from **Start Demo**
  and verify the transition to the highway at the target display resolution.

- [x] Keep the sword frame between −54° and +42° while the head keeps
  turning. Shorten lateral steps and brake on release. In the valley the
  FOV stayed at 78° through the draw. The right cuff was 14.1° from the
  forearm at full downward look. A sidestep and jump ended grounded at
  rest. Manual **Unstuck** returned the player to a clear earlier position.
- [x] Keep pushing Blackspire while looking away. The first combined run
  turned the head 78°, lifted the bar at 1.57 s and reached the final cut
  at 2.681 s with both leaves rotated 2.11°.
- [x] Refit the sedan in Blender and keep the 40 animation tracks. Add
  leather grain, perforation, wood and clear coat. Speed up the Hollow
  exchange and separate the elbow lead, wrist and finger contact. The
  review measured 1.111 s to grip and 0.542 cm of palm drift.
- [x] Replace slab-backed scans, seat loose rocks, vary the riverbanks,
  shorten the wall and dress its breaks. Extend planting into distant
  slopes across all five map files, including both versions of the forest.
- [x] Remove floating fill lights, smooth the Green Forest transition and
  move clouds over the night skies. Align both Vespers shafts with the
  moon through the right windows. Strengthen their reach after inspecting
  the first pass. See the final approach in `Saved/Screenshots/Playtest/VespersPortal.png`.
- [x] Limit shadow-map range and resolution independently of foliage.
  The stationary Moonfall test on an RTX 3080 at 1600 × 900, 100% scale,
  sampled each setting for three seconds in Development. These compare
  shadow settings in the same scene, including its updated vegetation.

  | Shadow setting | Engine FPS | p95 frame time | GPU time |
  | --- | ---: | ---: | ---: |
  | Previous Epic cascades | 53.5 | 19.51 ms | 18.05 ms |
  | Current Epic cascades | 113.3 | 9.45 ms | 8.26 ms |
  | Ray-traced shadows | 87.4 | 12.08 ms | 10.91 ms |

  Logs are in `Saved/Logs/PlaytestReview.log` and
  `Saved/Logs/PlaytestWindows.log`. The route uses checkpoints.
- [x] Walk from the road past the six Vespers steps to the altar after
  fitting the slope. The 1600 × 900 Development run took 13.50 s at
  137.8 engine FPS. All six views were grounded, with no airborne
  frames en route. See `Saved/Logs/PolishReview.log`.
- [ ] At 1440p check tree shadows in motion with RT off, distant slope
  coverage, riverbank contact, cliff sharpness and the wall junction.
  Check the grip, sidestep feel and cabin at normal play speed. The
  captures do not demonstrate coverage from every viewpoint.

## Longsword and display settings after 0.9.0

The sword notes in this section record earlier iterations. The restoration
above supersedes their poses, keyed glove controls and acceptance checks.
The display settings still apply.

- [x] Merge the five keyed cuts and display settings with the story
  and low carry adjustments. The combined Development run confirmed
  1280 × 720, rolled back a timed preview, then confirmed 1600 × 900.
  The sword stopped at −54° with the head looking down. FOV remained
  78° through sheathing and drawing. Both chains ran and a forehand
  struck the stone wall. The five wind-ups kept 10.60 cm between gloves.
  See `Saved/Logs/JoinedPlay.log` and `Saved/Screenshots/Joined`.
- [x] Check Hand Posing and AutoGrip against the custom hand rigs in
  Blender 5.3.1. Neither matches the glove controls. Keep the existing
  finger IK in `Cast.blend` and check final contact in Unreal.
- [x] Review the rising cut at 78°. The earlier combined run captured
  four of five crossings and only measured palm centres for framing.
  The current review follows the projected glove outlines through the
  full movement. See the hands revision below for remaining work.

### Hands and two-handed sword revision

- [x] Key the palms, their place on the hilt, finger tension and both
  elbows for five cuts, guard, riposte, stride and two grip changes in
  `Fellwater.blend`. Export the tables with `Tools/sword_cuts.py`.
- [x] Refit the closed glove to the hilt in `Cast.blend`. Add four
  longsword poses and the `GripPalm` and `GripSlant` shapes.
- [x] Open and close the fingers one after another for drawing, stowing,
  fire, the pickup and grip changes.
- [x] Run the combined check once at 1600 × 900. The cuts, duel, fire and
  story steps completed. The largest wrist angle fell from 53.0° to 49.1°.
  The parry did not register while frames were captured at about 30 FPS.
- [x] Rework the ten actions in `Fellwater.blend` and the four closed
  glove poses in `Cast.blend`. Keep the palm seated across the three
  queued returns. Reject a slide over 0.2 mm at these joins on export.
  Move the forehand roll into recovery. Bring the tip forward as it
  drops into the rising return and separate the elbow paths.
- [x] Sample the wight's weapon between rendered frames and check the
  guard at the time of interception. The first live capture registered
  a parry at 211.8 cm with a 31.3 ms step. The four player hits and
  execution completed. See `Saved/Logs/GripPolish.log`.
- [x] Add the independent `animation_guard` review to `AGENTS.md`. The
  Development capture measures both forearms, palm motion, twist, glove
  outlines and edge alignment. Pair the CSV with the same run's film.
  The first capture exposed an arm crossing in Rising and a reversed
  left wrist at the scabbard. Correct the brace and the draw in hilt space.
- [x] Update the sword, review and Blender sections of the README.
- [x] Review the corrected motion in `GripFinal` at 1600 × 900 and 78°.
  The five swings crossed the aim line, a cut hit stone, both idle
  adjustments played and the heavy pair hit the wight. In the five
  cuts, 74 of 564 samples cropped either glove by over two pixels,
  down from 409 of 582. The minimum inner arm clearance in Rising
  changed from −57.8 to +8.4 mm. Stowing peaked at 43.2° and drawing at
  44.6°. See `Saved/Logs/GripFinal.csv` and `Saved/Screenshots/GripFinal`.
- [x] LowReady recorded a weapon parry at 212.8 cm and a riposte hit after
  the GripFinal miss. The separate guard check did not fully raise the
  weapon. The lowered ready pose showed the tip, but 185 of 594 samples
  cropped a glove during cuts. The existing motion set was rejected.
- [x] Prototype a replacement in Blender at 78° using Kevin Iglesias's free
  2H attack and idle. The local Knight2H study has 98 frames at 30 fps.
  No glove-to-glove triangle intersections were detected at integer frames.
  Blade foreshortening and apparent arm crossing still need visual review.
- [x] Move the ready grip closer at 78°, remove the cuff framing offset,
  adapt the free attack for the first two cuts and restage the other
  actions in the same rig. Rebuild Sword study and export ten tracks.
- [x] Review CloseGuard at 1600 × 900. The pommel end stayed outside
  the picture for 624 attack samples. The centre entered for one.
  The lower palm was visible in 54 samples. Median idle elbow flexion
  was 41° right and 40° left. The weapon parried at 211.4 cm, the counter
  landed, all six attacks hit and the execution finished. The raised
  guard stopped the central probe and allowed damage below and behind.
  The highest measured cutting edge error was 27.68°.
- [x] After that capture, limit final wrist swivel in handle space, widen
  the grip, change the return at the left shoulder and carry both downward
  strokes through horizontal. Resample the edited Blender actions. The
  static glove meshes cleared the inspected link and idle adjustment.
- [x] LowGuard moved the neutral grip from 31 to 24.5 cm forward and
  reduced blade elevation from 28° to 16°. At 1600 × 900 the guard
  moved down about 105 px. Both ends stayed visible. All five attacks
  passed the directional test (31/31) and the guard probes read 0/1/1.
  No pommel centre or end was in view across 521 samples. The stance
  check excluded the duel. The right elbow reached just 22° of flexion.
- [x] Turn the shoulders into the low grip and keep extra bend in both
  elbows at rest. IdleFit recorded 79 samples at 1600 × 900. At the
  ready capture the elbows flexed 49.5° right and 49.1° left. The guard
  remained in view near y=740 and arm clearance stayed above 26 mm.
  After the grip adjustment, the four non-thumb finger pads on each
  hand measured within 0.27 mm of the wrap. This repeat covered idle only.
- [x] Upright steepened the resting blade from 16° to 29° without
  increasing the 24.5 cm forward reach. At 1600 × 900 and 78° the
  projected blade leaned about 8° from vertical, down from 19°. The
  guard centre moved from y=740 to about 747. The elbows flexed 46°
  right and 57° left. Both chains passed the directional checks and
  the guard returned low. No pommel centre or end appeared in 808
  samples. The short check did not include a live opponent.
- [x] Correct the forward lean in depth. The previous 8° measured
  the silhouette on screen. The new Blender pose puts the blade
  2.1° forward of vertical along the player's heading, with the grip
  24.5 cm ahead and 21.3 cm below eye level. Rebuild the sword study,
  export the ten tracks and decouple the resting grip from head pitch.
- [x] Vertical recorded 560 samples at 1600 × 900, 78° FOV. Forward
  lean at rest and after looking down and up was 2.07°, 2.25° and
  2.41° along the player heading (0.69°, 0.93° and 1.13° along the
  torso heading). At −88° the sword moved into low carry. At +88°
  only the point remained in view. Arm lengths held at all seven
  checkpoints. Minimum estimated arm clearance was 20.72 mm.
- [ ] Check the centre sightline in person. The blade overlaps the
  reticle at level pitch. At −88° the right glove and guard leave the
  frame in part. Both outline warnings concern framing. The first-person
  view cannot establish shoulder seams or hidden finger contacts.
  Vertical excluded movement, attacks and the duel.
- [ ] Review the remaining Upright warnings at Backhand (2.227 s,
  40.85° edge error), Descending (2.782 s, 47.84° left wrist twist)
  and HighCut (5.660 s, −2.33 mm estimated arm clearance).
- [ ] **Next check** Check the backhand edge (LowGuard 00057–61, peak
  error 60.91°) and thumb clearance (00060–63). Inspect left wrist twist
  on Descending (00086–88, 77.53°), the HighCut clearance warning (00226,
  −3.13 mm) and the new collar motion in mixed links. Check the support
  hand during the spell handoff, stow and execution and repeat the duel
  when reviewing those changes. Keep the target visible in motion.

### Earlier checks on the combat branch

- [x] Revise five two-handed cuts in the existing Blender actions and
  linked study. Keep the original blade, FOV and hit windows. Bring
  the support glove 1.78 cm closer and key its rotation on the hilt.
  Carry the end of each chain link into the next preparation.
- [x] Add a monitor-aware output resolution row and timed confirmation.
  Keep the borderless desktop size separate from DLSS and FSR quality.
- [x] Run the [combined check](README.md#swordplay) from title settings
  through Free Exploration. Confirm 1280 × 720, time out a new preview
  and confirm 1600 × 900. Restart in a window without size overrides.
- [x] Check the revised grip in the valley at 1600 × 900. Both chains
  played, with 10.60 cm between glove centres at all five wind-ups.
  The blade struck the stone wall. The largest measured tip difference
  was 0.188 cm. The cuff gap rounded to 0.00 cm.
- [x] Inspect the left wrist through the descending cut. The new review
  caught all five crossings and the left wrist stayed at or below 43°
  throughout the descending cut. See remaining contact checks above.
- [ ] Check a physical controller, mouse clicks, exclusive fullscreen,
  borderless desktop sizing and a monitor change. Check the new low carry and camera
  while circling an opponent on a slope.

## NPC development

- [x] Save Shepherd's Lane as `/Game/Lab/NPCRoom`. Keep the encounter
  isolated from the story and accessible through Free Exploration.
- [x] Fit Rowan's head, both ears, eyes and clothes in Blender. Export
  28 bones and eight actions. Fit the boots to the lane's collision plane.
- [x] Record nine English shepherd lines with Sound, add four replies
  per page, and remember fear, reassurance and repeat visits until reset.
- [x] Author 17 facial shapes and bake the mouth cues for all nine lines.
  Follow voice playback, blend facial reactions and aim the eyes at the
  player. Build FellwaterEditor without a runtime speech dependency.
- [x] Import seven materials and check both ears, eyes, teeth, collar and
  boot placement in Development. All 19 state samples matched, including
  walking, running, panic, reassurance, death and reset.
- [ ] Check the start of the frightened line and repeated greeting during
  the next play session. The mixer reported an earlier clip's position
  on startup. A clock correction and softer fill at the dark porch were
  added after the play check. Verify lip contact on "black" and the
  rounded vowel in "ewe" against the audio.
- [ ] Check comfort with a physical gamepad and judge face, gaze and
  motion at conversation distance in Shepherd's Lane.

### Hearth Vale residents

- [x] Fit three additional residents to the shepherd rig. Export two
  mesh detail levels, the seated vigil and both chest-carrying actions.
  Share the existing knight harness for the two tower posts.
- [x] Import three rigs with two LODs each and run the six-person
  Development check at 1600 × 900. At the crossroads, 214 frames per
  sample averaged 12.14 ms hidden and 12.13 ms visible. The walker
  reached the aisle from the lane in 11.96 s without leaving the ground.
  The tower and gate used camera cuts. See `Saved/Logs/HearthFolkReview.log`
  and the twelve captures under `Saved/Screenshots/HearthResidents`.
- [ ] Verify the per-boot adjustment at the fence and closer gallery
  view on the next visit. Both changes compiled after the check. The
  original boot samples were up to 2.34 cm off the bank. Leaves obscured
  the close view of the sentries. Check Ellis yielding to the player and
  gripping the crate through a turn, and listen for Rowan's greeting.
- [ ] Review character variety and motion before adding repair work,
  exchanges of goods or more routes. Bram and Ellis have rigid faces.

## Project changes since the 0.8.0 playtest

- [x] Restrict the Hearth refit to terrain planting. Protect the raised
  chancel and check the assigned distant turf before saving the map.
  Keep live grass clear of the final bend and the gate threshold.
- [x] Refine the blade contact order near bark. Combine slope root probes,
  the ascent, Blackspire views, tree traces and two post-landing strikes
  in `-HearthGrassReview`. Keep the leaf sampling run separate.
- [x] Build FellwaterEditor Win64 Development in UE 5.9 and save Hearth
  with two local grass materials and darker moonlight. The editor refit
  covered 284,795 instances in 23 outdoor groups. Before the fit, 219,317
  had at least one root sample over 5 cm above ground. All sampled points
  were below the surface on readback. The existing frame-zero editor
  automation messages are documented in [the review instructions](README.md#apply-the-hearth-changes-and-check-one-route).
- [x] Inspect twelve 1600 × 900 views from the 29 December 2026
  [Hearth review](Tools/ReviewHearth.ps1). The title and Hearth warmed up
  in 3.19 and 3.56 seconds without timeouts. All 399 live grass clumps on
  the forest slope had support at the centre and four edges. The knight
  walked 2.39 m uphill and stayed grounded. The gate approach was clear
  and the distant ridge retained its tree cover through the mist.
- [x] Verify that the blade passes a branch and stops at a trunk. After
  an ordinary fall at the crossroads, two 14 m/s strikes produced two
  impulses and no blocking blade/body pairs. Peak chest displacement was
  0.42 cm with 0.03 cm of lift. The body remained visible.
- [ ] Check repeated strikes after a severing execution on uneven ground
  and judge the darker forest on a native-resolution display.
- [x] Extend Hearth ground cover outside the planted pasture, fill gaps
  between ridge woods and preserve tree density across distance presets.
  The level now has 42,058 instanced trees. Check the gate, both slopes,
  village and outer ridges with `-HearthReview`.
- [x] Weather Blackspire stone and dress the gate and flanks with shrubs,
  ferns, rock shelves, loose stone and dead branches.
- [x] Drive grass pressure from the two feet. Allow the blade to pass
  through branches and shed leaves while retaining trunk contact.
- [x] Soften the oak highlights and transmission in Hearth. Limit ten
  outdoor fill lights and thin the bright mist above the Vespers roofs.
- [x] Let loose leaves fall through foliage, then settle on supporting
  geometry. In two spruce strikes all 16 pieces landed on the terrain
  after drops of 1.76–2.02 m.
- [x] Crossfade location previews and keep the loading overlay over the
  camera changes. Wait for two gameplay frames before interpolation.
- [x] Check title → Hearth → church approach in a 1600 × 900 window
  with FSR frame generation. The final pass sampled 3,909 back buffers
  with no single-frame spikes in the centre strip and no uncovered
  warm-up views. The first pass recorded one dip at a Slate screenshot.
- [ ] Watch for rare or local flashes in longer sessions at native monitor
  resolution. The short back-buffer sample cannot rule these out.
- [x] Seal the Moonfall door, defer the wight's voice until the interior
  encounter and light the fight with two window shafts and drifting dust.
- [x] Add short gamepad pulses for running, brushing branches with the
  sword and pulling it free of wood.
- [x] Keep the eyes clear of the gorget when looking down. Bend the
  elbows through the running stride and bring the moving grip inwards.
- [x] Refit the gauntlet scales and rivets along the finger joints in
  the shared Blender mesh. Keep the grip pads and corrective shapes.
- [x] Press separate heel and toe tracks into the ground for 20 minutes
  per map session. Restore them on the return journey.
- [x] Keep a history of stable ground. Use **Unstuck** to retrace
  several steps. Automatic recovery now handles exits from the playable
  area, falls below the terrain and traps with no way out.
- [x] Check the local Hearth route at 1600 × 900. Both elbows flexed
  with the blade sheathed and drawn. Returning restored 13 prints.
  The pause menu returned the knight to the road. After the cliff jump
  he landed clear of the spruce and stayed grounded for 58 frames.
- [ ] Check the last minute of track fading in a 20-minute session,
  tight gaps on the other maps and finger clearance during casting.
- [ ] Check vibration strength on a physical pad and inspect transitions
  during free traversal in the 0.9.0 Windows playtest.

## Revised story route

The December 2026 development branch uses a separate Green Forest map
based on Blackwater Wood. The 0.9.0 playtest includes the full route
from the highway to Blackspire.

### 0.9.0 playthrough fixes

- [x] Use the traveler's rig in the seat and on foot. Keep both shoulders
  in the export and retain the fitted gloves and the original knight kit.
- [x] Refit the rear bench, restraint hardware, side panels and rear shelf.
- [x] Limit mirror work to visible reflective faces. Keep full scenery
  in the main view.
- [x] Add planted turns for the traveler and the idle, sheathed knight.
- [x] Stabilise the overlapping fog banks on the climb and relocate the
  fir and oak nearest the bend at Vespers. Retain their collision and
  planting depth.
- [x] Account for the off-hand mirror when placing the knight's palm.
- [x] Refit the bottom iron scrolls and trim the board ends at the sill.
- [x] Present the loading surface before story travel, keep the HUD
  covered through warm-up and retire the window before exit teardown.

#### Targeted Development checks

- [x] On an RTX 3080 at 1600 × 900 with DLSS Quality, ray-traced shadows
  and FSR frame generation enabled during play, compare engine frame
  times over the same GreenForest route. Use the reference part of
  `BayReview.log` and the first revision in `BayControl.log`. Discard the
  first run's second measurement, which used the free exploration map.
  The camera check now targets GreenForest on both visits.

  | View | Reference FPS | First revision FPS | Reference p95 ms | First revision p95 ms |
  | --- | ---: | ---: | ---: | ---: |
  | Braking | 59.3 | 64.3 | 29.22 | 26.02 |
  | Pull-off | 33.1 | 40.9 | 34.05 | 33.86 |
  | Idle | 32.3 | 89.2 | 33.18 | 21.56 |
  | Ignition | 43.3 | 91.6 | 42.83 | 24.87 |
  | Outside | 97.3 | 99.2 | 10.96 | 11.82 |
  | Rear three-quarter | 23.1 | 76.9 | 48.69 | 22.61 |

  The rear view averaged 40.77 to 9.47 ms of GPU work, with 229 and 85
  secondary captures respectively. Neither sample reported runtime PSO
  creation or pending resource requests. Generated presents are excluded.
- [x] Start Hearth reviews at the Blackspire gate checkpoint. The normal
  player still explores the village and walks the hill.
- [x] Confirm both palms on the doors and the final cut while looking
  away at the gate checkpoint in the post-0.9.0 review.
- [x] In the first run the automated ascent reached Blackspire in 117.72 s.
  The back-buffer probe found the heading and background on 1,317 sampled
  loading frames and no isolated brightness spikes on 2,968 sampled upper
  strips. The hands braced, the leaves rotated 2.11 degrees, the cut
  fired at 2.682 s and the review exited through the main menu.
- [x] Reduce mirror cost on the moving pull-off. The first change
  staggered captures and used a lighter road surface and tree mesh
  (`MirrorReview.log`, 55.2 FPS, p95 21.21 ms). The final pass used
  simplified instances throughout the reflected woodland. Both runs
  used the same graphics settings and measured the same part of the
  drive as `BayControl.log`. The main view retains full forest detail.

  | View | BayControl FPS | CabinReview FPS | BayControl p95 ms | CabinReview p95 ms |
  | --- | ---: | ---: | ---: | ---: |
  | Braking | 64.3 | 99.0 | 26.02 | 11.47 |
  | Pull-off | 40.9 | 95.8 | 33.86 | 12.05 |
  | Idle | 89.2 | 109.5 | 21.56 | 10.41 |
  | Outside | 99.2 | 106.4 | 11.82 | 10.28 |
  | Rear three-quarter | 76.9 | 99.2 | 22.61 | 11.56 |

  The 574 pull-off frames in `CabinReview.log` peaked at 12.85 ms.
  Average GPU time fell from 20.83 to 8.63 ms. The cabin and left
  mirrors updated at 30.5 and 30.7 Hz with zero double captures.
  The right mirror was out of view. The rear view recorded a 40.33 ms
  peak and one runtime PSO creation in the same sampling window.
- [x] Check both cuffs while steering, the reach, grip, key turn,
  release and withdrawal with the local fitted hands. The lit flank
  confirmed the orange and cream finish. Ignition frames include
  screenshot readbacks and are excluded from the comparison.
- [ ] Check the rear-view spike and native 2560 × 1440 performance.
  Review low-light visibility and turns by hand with mouse and controller. The
  simulated stick turned 119 degrees, but the opposite simulated mouse
  input moved only 7 degrees. Confirm both directions on hardware.

### Vehicle and driver

- [x] Match the supplied three-quarter view with cream upper panels, an
  orange lower body, round headlamps, chrome grille and bumpers, hubcaps
  and two embossed FRW 026 plates. The cabin and hidden sides are original
  interpretations. Keep the driver, key, door and gauge actions editable.
- [x] Add a dedicated 4K finish mask, road spray on sills and wheel
  arches, scratched trim, a brushed metal finish and leather pores.
  Soften the orange and cream, align the door finish and vary the
  roughness and dirt behind each wheel.
- [x] Smooth the wheel angle over road bends and share the engine
  vibration between the chassis, wheel and driver. Add curved edge
  subdivision and local 4K maps to the optional fitting take.
- [x] Match all 575 shared road and path vertices and blend damp litter
  in world space. Carry the far spruce belt to the ridge opposite the bay.
- [x] Survey the damp road with camber, local bumps and shallow depressions.
  Break up the surface with cracks, repairs, worn markings and a soft
  shoulder. Thicken the fog in banks and blend into the forest lighting
  when the driver steps out.
- [x] Set up three rear-facing captures with a separate view for each
  mirror. Stagger the captures and skip mirrors outside the view.
- [x] Extend the verges with staggered belts of trees, brush, gravel,
  leaves, old stumps, occasional litter and three roadside signs. Reserve
  the pull-off, door swing and landing before placing the undergrowth.
  Add low spruce and taller firs across the slopes beyond the first belt.
  Return clumps of grass, leaves, gravel, twigs and litter to the bay edges.
  Extend low debris to the tyre hollows and break up the shoulder material
  with damp patches, gravel normals and scuffed edges.
- [x] Place the stag beyond the deer crossing sign. Follow the shoulder
  with a short glance and duck the engine under a single original cue.
- [x] Keep the driver, car, road, trail and creature on GreenForest.
  Use a short fade after the key turns and resume by the closed driver's
  door on the same map. The Blender door take remains available for polish.
- [x] Fit the worn brown jacket, black jeans, boots and belt light to the
  modern traveller. Preserve the knight's equipment and actions.
- [x] Verify the supplied hands and flashlight against their source archives
  and record [CC BY 4.0 attribution and adaptations](ArtSource/Drive/Hands/SOURCES.md).
  Promote the fitted rig and textures from the local preview to Drive
  content. Remove the alternate stock hands, including the painted
  walking fingers. Keep the original fitted cuff and ignition reach.
- [x] Centre the key bow and ring, retime the thumb and index pinch and
  bake free, flashlight and overhand cube poses from the fitted rigs.
- [x] Run Start Demo at 1600 × 900 in Development with an empty save
  directory on 29 December 2026. The game loaded 40 fitted groups and
  the FNG2 poses. Capture both steering directions, ignition, loose hands
  at rest and in stride, the flashlight draw and the Hollow handoff.
  The same session reached the meadow. The score log showed the title
  fade before the radio and no music cue from ignition off to the field.
  An earlier voice test injected hurt takes at 5.01 and 8.62 s.
- [x] Remove the test calls on waking. Keep the voice clear for dialogue,
  alternate the two hurt takes and roll a 40% chance on eligible hits.
  No hurt event appeared during the 10.6 s meadow check in `ExchangeReview`.
- [x] Dampen steering input and return. With A/D and simulated stick
  input at 1600 × 900, the filtered signal settled to zero after release.
  Braking and pull-off averaged 93.1 and 95.9 FPS in that session.
- [x] Rework matte paint and break up the primer, rust and road spray.
  Inspect the lit side and rear wheel arch in `PalmReview`.
- [x] Slow the offer and reach. In the second Development check the cube
  rested 88.6 cm from the view origin. In 0.9.0 grip occurred 5.723 s after input
  with zero measured displacement from the palm on the transfer frame.
  The first sparks and chime fired, but a checkerboard appeared before
  the black surface and the claws still shared a web.
- [x] Compile the forest material at load in the editor. Import four
  separate curved fingers on the same 28 joints. Reduce torch glare,
  lean over planted feet and move the wrist in stages with a bent elbow.
- [x] Centre the 10 cm cube on the open palm and rework the left-hand
  take in Blender. The 2560 × 1440 Development check reached the valley.
  Grip registered 1.326 s after input with 0.000 cm of drift at the
  palm anchor. The six views show a level offer, separation on lift
  and a visible thumb beside the star after the wrist turns.
- [ ] Check the reveal on a cold cache and claw clearance during the
  approach. Watch the grip at normal speed on a physical controller and
  in the next cooked Win64 build. The earlier glove fit showed up to
  12 mm of overlap. The new stills cannot verify hidden fingertips or
  continuity between frames.
- [ ] Optional later polish of the door take. Review palm orientation,
  the outside grip on the window frame and weight transfer before
  considering the longer exit again.

### Roadside motion and sound

- [x] Bind the tips of the longer guard hairs to the canopy breeze. Keep
  the stag still and limit the nearby flies to the existing dust buffer.
- [x] Add the gravel and suspension takes, spatial contacts, breaths,
  branch breaks and short cues for the four story beats. Reduce the wind
  and wildlife layers as the light goes out.
- [ ] Check perceived tyre weight, the direction of the footfalls and
  the balance of breathing against forest ambience on headphones and speakers.

### Vehicle tutorial prompts

- [x] Use the existing HUD wash, key font, gold outlines and fade timing.
  Show steering and looking first, braking only on approach, then ignition
  and exit at rest. Use the mouse and stick symbols with actual bindings.
- [x] Select the last active device and reject minor stick drift. See
  [Driving prompts](README.md#driving-prompts) for the controls.
- [ ] Check stick response, rumble and device changes on a physical Xbox pad.

### Route acceptance

- [x] **The drive.** Open in the driver's seat of the present-day
  protagonist's old orange sedan, already moving along an empty highway
  in the fog. Allow about **90 seconds** from the first moving frame to
  a full stop on the shoulder, including braking. Cruise at 35-40 km/h,
  slow to 20-25 km/h at the stag and keep it visible for 2-3 seconds.
  Ease back to cruising speed. Let the player steer
  a little in both directions. Gradually limit outward steering near
  the road edges so even sustained input cannot take the sedan off
  the highway. Allow the pull-over onto the
  shoulder by the forest trail. Use vehicle physics throughout the drive
  and stop. Match wheel rotation to speed and let the suspension follow
  the road surface. From the seat, feel the slight lean through the turn,
  the nose dip under braking and the body settle at rest.
- [x] **Engine off and exit.** Author the driver's movements in detail
  in Blender and keep the editable actions. Match the hands to the moving
  steering wheel. Once the car stops, the driver releases the wheel with
  one hand, reaches for the ignition and turns the key. Time the engine
  cutting out and the last vibration through the wheel to that gesture.
  After the fingers release the key, fade to black for the door sounds.
  Fade back beside the closed sedan. Leave it parked on the shoulder
  so the player can look back at it from the trailhead.
- [x] **Green Forest approach.** A narrow path leads into the forest.
  Give the player time to take in the green canopy before a flock of
  crows suddenly takes flight and startles them. Clouds gather
  overhead until the trail goes dark. Show the flashlight prompt. On input,
  the protagonist draws the light from their belt and aims it down the path.
  Tie the grip and beam to the walk cycle and turns, retain free look and
  postpone the encounter until the last bend, about 54 m along the trail.
- [x] **The handoff.** The Hollow crawls out of the undergrowth
  into the beam. Start with 3.65 seconds of spatial sound alone. Stage
  the first stance behind the trees for 0.84 seconds. Follow the curved
  path for 11.56 seconds, bringing the Hollow into the light as it moves
  through the gap. Fit the stalk cycles to the distance over the ground.
  At close range, pause for 1.15 seconds and turn the open palm up over
  3.85 seconds. Gather sparks and reveal the full-size cube surface from
  the palm up. Wait for input. The traveller reaches from the left and
  closes the grip at 1.32 s. Hold for 0.17 s, lift clear of the claws and
  turn palm up before the star pulls the view into the cube. Keep the
  earlier startle, heartbeat and breath cues during the approach.
  The Hollow offers the black cube with stars inside. It never attacks.
  Taking the cube sends the protagonist to Fellwater Valley, where they
  wake as the knight.
- [x] **Fellwater Valley.** Let the player explore after the meadow
  awakening before the storm and lightning strike by the stream.
  The knight takes the cube from the
  crater and turns the bright star towards them for one second to reach
  Moonfall.
- [x] **Moonfall Chapel.** Keep the twilight forest, sword pickup, torch
  puzzle and encounter inside. When the wight dies, finish the cutscene
  and return control to the knight. Let the player walk back outside.
  Once they cross the threshold, clouds gather again and the cube appears
  in the knight's hands. Wait for the player to activate it before travelling
  to Hearth Vale.
- [x] **Hearth Vale and Blackspire.** Let the player explore the village
  at night and follow the winding road uphill to the castle. The player
  starts opening the enormous doors. At the first movement of the doors,
  play a distinct sound and cut instantly to full black. The 0.9.0
  playtest ended there. In source the cut now leads to Blackspire Hall.

### Verification and remaining checks

- [x] The first scripted Play session (`JourneyReview.log`) reached
  the end from **Start Demo**. It positioned the knight near selected
  props and aligned the cube stars. It recorded the torch, door, restored
  control, exit from Moonfall and a 120.18-second ascent without a recovery
  move. This session predates the new Hollow, road pace and gate push.
- [x] The subsequent session (`JourneyFinal.log`) exposed a retained
  material at the GreenForest to Valley transition. The post-process
  instance now belongs to the traveller through a transient Unreal
  property so it can be reclaimed with the level.
- [x] On 29 December the focused `JourneyChanges.log` session started
  at the title, drove 847.3 m in 90.19 s and measured 38.52 km/h before
  and after the 22.32 km/h pass. The stag was visible above the bonnet
  across three samples spanning 1.97 s. The bonnet obscured the lower
  body in the next sample. The tyres stayed 39.9 to 328 cm to the
  right of the divider before pulling off. Four suspension cues and the
  transition to gravel played. All eight roadside groups were found.
- [x] The 1600 x 900 editor game averaged 65.3 FPS over the drive.
  The three visible-view averages were 34.5, 34.7 and 33.1 Hz. Some
  gaps reached 400 ms during capture. These figures describe one run
  with image capture and do not guarantee a minimum frame rate.
- [x] The same session recorded the key release, a black exit frame,
  closed car, walk into the wood and 17 spatial footfalls. The Hollow
  offered the cube after 16.15 seconds. Scripted input accepted it
  after a further 0.97 seconds. GreenForest unloaded and the Valley
  loaded successfully. The review skipped the previously exercised
  middle chapters and started the final walk near the gate. After
  forward input, both palms braced, the bar lifted at 1.58 s and
  the leaves moved roughly 2.1 degrees. All RGB channels were zero
  in the cut frame at the end of the push. The end card followed.
- [x] `TrailReview` sampled both windows at the two reported banks.
  The slope pass added 7,795 young spruce and 1,004 taller firs. Of the
  20 × 10 m cells with ground hits, 320 of 320 west and 315 of 316 east
  received new trees. This measures planting, not visibility per pixel.
  The first walk exposed a conflict with the dynamic leaf contact pool.
  The bay now extends only the baked, static verge groups.
- [x] The corrected pass (`TrailResume.log`, `-SkipBanks`) visited the
  stag and parking bay directly. The mirror stayed clear of the animal.
  Three samples from 3.74 to 1.82 seconds before passing show the full
  silhouette. The bonnet covers part of it at 1.28 seconds. The stag
  material now has Nanite usage saved on the asset.
- [x] The same retry, before the side approach, walked from the driver's door
  around the boot and past the fallen fir. Near 50.1 m it stopped and
  lit the bank before the trigger. There was no Hollow or shadow there.
  The first twig sounded at 53.81 m, 20.34 seconds after drawing the
  light, with no visitor mesh. The two off-screen steps preceded the
  mesh by 2.74 and 1.41 seconds. The moving grip covered 3.42 cm
  laterally and 2.70 cm vertically. Beam origin and lens agreed within
  0.001 cm.
- [x] All 24 body sweeps cleared the 5.90 m approach. The Hollow
  completed five cycles and 20 footfalls without missing the terrain.
  The largest measured horizontal drift during a planted interval was
  0.001 cm at the tracked skin contact points. This measurement excludes
  the swing and release phases. The player received the prompt after
  16.85 seconds of the performance and took the cube at 17.97 seconds
  via simulated pad input. The Valley loaded and the game closed normally.
  No other chapters were repeated in this check.
- [x] The subsequent `ApproachReview` sampled a bend with a steering input
  and release, then advanced directly to the parking bay. The log confirmed
  the three optional 4096 px maps and 6,003 vertices per fitted hand,
  up from 1,640. The wheel and hands share the same transform. A separate
  numerical replay of the highway estimated a drop in rim angle RMS above
  1 Hz from 0.179 to 0.007 degrees without input. This is a calculation,
  not a frame-by-frame measurement of the screen.
- [x] The same check loaded 1,390 pieces of gravel, 253 leaves, 33 sticks
  and 122 tufts around the pull-off. The tallest of the 176 small details
  inside the parking envelope reached 1.56 cm. The driver walked around
  the closed car and onto the trail under normal collision.
- [x] The first side approach in `ApproachReview.log` reached the Valley
  with a 17.97 s handoff. The starting silhouette was still partly
  visible, and one sweep hit a low obstacle near the final stance.
- [x] Moved the start deeper behind the trees, thickened the bank and
  cleared solid stones from the approach. In the final `TurnOnly` check,
  the first sound preceded the visitor by 3.7 s. Solid cover blocked all
  three sight lines at the start. The frames show a partial silhouette
  before the Hollow steps into the beam. All 24 body sweeps along the
  9.21 m curve were clear, with no missed ground traces on the four limbs.
  This check ended normally at the cube prompt before acceptance.
- [ ] Assess the last seconds of the stag pass, dark gloves under the
  flashlight and the readability of both gauntlets at Blackspire.
  Confirm breeze detail in motion and look for occasional tree transitions
  outside the sampled views. The full route has not been repeated since
  the focused changes.
- [ ] Check the route by hand with an Xbox controller, including the
  steering limits, flashlight draw, bend in the trail and release of the
  gate before the bar lifts. Check foliage transitions in motion, the
  balance of sound effects and 1440p frame times on target hardware.

## Dialogue and subtitles · 0.9.0 source

- [x] Add a default-on switch under **Settings → Gameplay & audio**.
  Stage subtitles with the other categories until Apply.
- [x] Read localized Sound Wave cues or timed line segments. Track each
  speaker's audio position, handle interruptions and clear voices at
  world shutdown. Reserve space for story and combat prompts.
- [x] Provide an opt-in [development check](README.md#dialogue-and-subtitles)
  using the existing blackbird clip.
- [x] Build the Windows Development editor target with the travel guards
  intact and reuse the hint font helper. The separate NPC room still
  owns its conversation panel.
- [x] Run one 1600 × 900 game session on 29 December 2026. The Slate
  D-pad and face-button events saved Off at the title and On in pause.
  The blackbird played without a caption at 0.384 s, held at 0.853 s
  through pause and showed its caption at 1.280 s after resume. The
  final frames were clear after completion and a missing recording.
- [x] Match twelve supplied performances to English text and story events.
  Add location reflections, timed multi-cue playback and two alternating
  hurt reactions with a cooldown.
- [x] Run the 1600 × 900 Development journey from Start Demo to Blackspire.
  All twelve takes played once in order. Captures of the master bus on
  each map confirmed the voices and four tracks. Radio gain dropped by
  about 10 dB during speech and faded out with the ignition. The three
  new sliders previewed different values and Back restored the mix.
- [x] Recheck the revised caption position in the cabin with the local
  hand rig. The first two lines cleared the steering prompt.
- [ ] Check the first cooked voice and music assets, hurt variations in
  combat and a named NPC line when available. Check overlapping actors,
  physical controller and mouse input, long translations and persistence
  after a normal relaunch.

## Original score · In progress

- [x] Import the supplied Country Radio, Starting field, House in the woods
  under the moon and Night Village. Position the radio at the dashboard,
  switch it off with the key and duck the mix for speech and danger.
- [x] Add independent Music, Voice and Radio controls to the saved mix.
- [ ] Check individual mutes, saving after Apply and balance across
  headphones and speakers on the next packaged playtest.
- [x] Import Menu of the Damned for the main title. Preserve the full
  stereo take and its natural loop boundary, follow Music and Master
  and fade out before gameplay.
- [ ] In the next shared session, listen from the title into the drive,
  pause and resume, then return to the title. Check for a single music
  source, clean transitions and no meadow ambience under the theme.
- [ ] Develop a recurring motif across the game's arrangements.
- [x] Reserve the house theme for Moonfall. From ignition off to the
  transfer into the field, Green Forest and Blackwater Wood have no
  background music. Keep the existing spatial effects and story accents.
- [ ] Listen through the revised key-to-cube section in the next shared
  playtest. Confirm that Starting field enters only in Fellwater Valley.
- [ ] Score exploration, rising danger, combat and the return to calm.
  Crossfade layers and locations without clicks, abrupt restarts or a
  jump in level. Leave space for dialogue and important effects.
- [ ] Use Sound by default or the established composition workflow.
  Keep editable sources, authorship and licence records for each cue.
  Do not reuse recognisable melodies or recordings from other games.

**Acceptance.** Hear the theme at the title, recognise the motif across
the four settings, and hear the arrangement respond to exploration,
a threat, combat and recovery. Verify smooth map transitions, clear
speech and effects, and music volume after restarting.

## Stillreach

- [x] Add a direct Free Exploration entry after Blackspire Hall. Confirm
  the preview and arrival on the strand with simulated controller input
  in the 2560 × 1440 Development window.
- [x] Give Silver lining the higher forward shading priority. Check the
  water and fog and inspect a 1440p game capture with screen messages.
- [x] Replace the sky plate with a lit volumetric cloud deck. Check the
  zenith six seconds apart in the UE editor and inspect the eastern
  hills for repeated highlights from the low sun.
- [x] Compare Low through Ultra and individual effects at 2560 × 1440
  in Development. Preserve the selected profile. The fixed view shows
  clear changes to shadows, effects, lens diffusion and depth of field.
- [ ] Check fine texture and distance transitions while walking up to
  the new rock beds. Individual differences for those two controls and
  grain were close to the temporal variation on the fixed view. Confirm
  the new thumbnail on entering Free Exploration in a cooked build.
- [x] Replace the portal destination with a separate storm plain. Keep
  the arrival fade, controller handoff and the shared display filter.
- [x] Author two asymmetric spires and a suspended 665 m figure in Blender.
  Match the supplied portrait along the centre of the wider game view.
- [x] Trace the 2.96 km centre line at 2 m intervals. Check the four
  viewpoints at 2560 × 1440 in Development, including short walks on
  the banks and through the shallow water.
- [x] Raise 37 crests on the outwash, place 9,049 outcrop
  and scree instances on the collision surface and carry fog across
  the basin. The new centre line passed 1,481 floor probes and the
  connecting capsule sweeps in the editor. The final Development pass
  captured Strand and three grounded walks of 6.25–6.31 m at Shallows,
  Wash and Cleft in a 2560 × 1440 window. DLSS Quality used 1708 × 961
  with FSR frame generation. The new menu preview uses the Strand capture.
- [x] Carry the stone colour and relief across the distant slopes.
  Check the eastern crest and lower saddle from Strand and Shallows
  for soft patches and repeating rows. Inspect the closer slope at Wash.
- [x] Check the Watcher's 24 s gesture in game from the strand and the
  eastern bank. Lock the animation root to its bind pose. Verify the
  orbiting stones, the eclipse between the hands and the release.
- [x] Match the scanned ledges to the basalt with world-space texture
  projection. Inspect the basin and the west face in Development.
- [ ] Walk through the portal from the crypt, cross the entire basin and
  check the return boundaries, controller input and sustained frame times.
  Verify a cooked build and confirm illustration rights before release.

## Source and Windows builds

- The public `main` branch holds the UE project and editable assets with
  Git LFS. Check individual asset terms before redistribution.
- [x] Add a [VS Code launch profile](README.md#play-from-vs-code-on-windows)
  that builds the current Development Editor target before play and stops on
  build errors. The current profile starts the game in a 2560 × 1440
  window. **Ctrl+Shift+B** uses the same build task.
- [ ] Package the Windows demo after the remaining features are complete.
  Verify launch without Unreal Editor, the story through the portal,
  all seven Free Exploration entries and the separate Duel Arena.

## Upscaling and latency

- [x] Build the NVIDIA DLSS 4.5 preview plugin and the local port of AMD
  FSR 4.1.2 (frame generation 4.0.2) for UE 5.9.0. Keep SDK installs local
  and include a reproducible UE 5.8 to 5.9 AMD patch with the project.
- [x] Add independent upscaling, quality, frame generation and Reflex options
  to the title and pause menus. Check GPU capabilities, suspend generation
  outside gameplay and restore the player's manual AA and scale on exit
  from upscaling.
- [x] Check the valley in standalone Development at 1600 × 900 on RTX 3080.
  DLSS Quality (66.70%) and Reflex On with FSR generation gave 268 ticks
  and 536 presents. Switching to FSR Balanced (58.82%) gave 260 ticks and
  520 presents. Both windows lasted about 3.03 seconds. AMD reported 3.1.6
  for upscaling and interpolation. Pausing disabled interpolation and
  Defaults restored 100% with all optional features off. See
  `Saved/Logs/GraphicsReview.log` and `Saved/Screenshots/Graphics*.png`.
- [ ] Check DLSS frame generation and the automatic Reflex minimum on a
  compatible RTX 40/50 GPU. Check the ML paths on a supported Radeon and
  inspect motion around foliage, the sword and HUD at 1440p. Use release
  plugins validated for the target engine before shipping.

## Free exploration, display and turn performance

- [x] Check a 1600 × 900 window, exclusive and borderless 2560 × 1440,
  with VSync on and off. Save changes through Apply. Keep the launcher
  from forcing a different mode.
- [x] Share the knight, equipment and optional wight encounters across
  all four maps. Verify the armour, draw and opponent spawn in Blackwater.
- [x] Press grass along the stride and retain the parting response for
  taller plants. Fit all twelve Hearth cottages to the knight and check
  the approach to Croft 04. The character reached the steps grounded.
- [x] Warm side and rear views, batch moving grass updates, overlap GPU
  work and cull occluded instances. Check four 360° turns per map at
  2560 × 1440 on RTX 3080, Epic with DLSS Quality, ray-traced shadows,
  Reflex On, no cap and VSync off. The final Development run used the
  working village during parallel environment edits. See
  `Saved/Logs/TurnReviewFinal.log`. Each sample spans three seconds.
  No new graphics pipelines were built during the turns.

| Map | Mean FPS per view, generation off | Worst p99 frame time | Frames over 16.67 ms | Presents/s with AMD FSR 2x |
| --- | ---: | ---: | ---: | ---: |
| Fellwater | 84.6–93.5 | 13.33 ms | 0 / 1060 | 131.8–143.4 |
| Moonfall | 66.3–115.3 | 17.89 ms | 54 / 967 | 113.9–170.3 |
| Hearth | 64.7–98.5 | 18.82 ms | 52 / 1003 | 112.6–149.0 |
| Blackwater | 81.7–89.1 | 14.36 ms | 0 / 1035 | 131.5–140.5 |

- [x] Profile GPU passes near the slowest directions with `-TurnReview
  -NightGPU`. The first capture used native resolution after Unreal reset
  an unversioned settings file. The 1440p Epic DLSS Quality capture in
  `Saved/Logs/NightQuality.log` used hardware-only Nanite rasterization.
  Porch spent 4.34 ms on a single ray-traced shadow pass. Ascent spent
  7.07 ms on triangle rasterization. Copse improved to 5 late frames,
  but Porch and Ascent rose to 30 and 58. Retain the default mixed path.
- [ ] Inspect overlapping shadow casters around Porch and the Nanite
  clusters visible from Ascent before changing any artwork.
  Sustain 60 rendered FPS through turns and continuous walks at the
  same settings. The slowest turn frame took 18.83 ms with generation off.
  Frame generation raised presentation rate but cost rendering time.
  Confirm grass contact on densely mixed fern and grass patches in motion.

## Plant contact and solid scenery

- [x] Inspect the four saved maps, fit 39 convex hulls to 12 scenery scans
  and follow the measured trunks of five tree meshes with 12 capsule sections.
  Keep the chapel and village openings on the existing building collision.
- [x] Enable blocking for wood, stone and roots in play. Separate loose
  stones at least 30 cm across from the small gravel in shared batches.
- [x] Add local plant deformation to the wind materials, including grass
  streamed around the player. Use the path of the boots, shoulder height
  and motion to compress, part and lift the nearby foliage.
- [x] Place a young oak over the hawthorn near the brook and longer ivy
  beneath the first fallen fir. Add contact rustles and short-lived leaves
  or needles emitted from the affected cluster.
- [x] Check four maps in Development at 1600 × 900. All 43,568 tested
  solid instances blocked the player, the material checks covered 553,280
  plant instances and all 16 viewpoint starts were clear. Of 714 sampled
  sweeps, 478 hit the target (291 walkable) and 236 were masked by
  intervening geometry or an initial overlap. No unobstructed sweep missed.
  Moonfall, Hearth and Blackwater walks finished grounded. Brushing ivy
  released three leaves. See `Saved/Logs/BrushPlay.log`.
- [x] Allow the valley review to start on a walkable embankment after
  the original ground check rejected it. On the follow-up walk the shrubs
  and oak shed 13 leaves, the trunk stopped the player without overlap
  and the boulder supported the landing. See `Saved/Logs/BrushWalk.log`.
- [ ] Walk the off-trail slopes and inspect contact at steep rock seams,
  above the brook after the storm and under low branches while running.
  Check leaf sampling on cooked meshes when packaging is available.

## Loading and PC requirements

- [x] Fill the local WindowsEditor cache for the four maps and assets
  referenced by path. The first pass processed 606 project packages and
  compiled 4,025 shaders with three workers. The commandlet took 7 min 42 s
  with no reported warnings or errors. The second pass after material edits
  processed 609 packages and compiled 2,477 shaders in 5 min 42 s, also
  with no warnings or errors. See `Saved/Logs/PrepareGameCache.log`.
- [x] Show project package and shader batch progress in the cache tool.
  The second cache pass reported three shader batches, 261 queue changes
  and a successful four-map check before the window showed **Ready to play**.
- [x] Draw the three other route cameras under the loading overlay, then
  wait for streaming, shader jobs and pipeline creation to settle at spawn.
  Restore the normal upload budget and streaming schedule before movement.
  Prepare the wight mesh and effects on the two free-play duel maps.
- [x] Document [minimum and recommended PC targets](SYSTEM_REQUIREMENTS.md)
  for 1080p at 30 FPS and 1440p at 60 FPS, keeping the graphics preset intact.
- [ ] Check both proposed systems on all four maps, including the wooded
  Hearth ascent, storm and chapel fight. Record frame times, peak RAM and
  VRAM, first launch and repeat loading. Only the RTX 3080 PC has local data.
- [ ] Measure the installed size and repeat the hardware check when a
  packaged Windows build is available.

## Controls guide

- [x] Connect highlighted inputs to their actions with gold leader lines.
  Group movement keys, viewpoints and pause inputs on shared branches.
- [x] Add Keyboard and Gamepad diagrams to Settings at the title and in pause.
  Keep pending settings when the player returns from the guide.
- [x] Verify the keyboard diagram and return to Settings in game at 1600 × 900.
- [x] Verify the Gamepad diagram and centered shoulder labels at 1600 × 900
  using simulated D-pad input. Tabs require a click or navigation input.

## Valley, chapel and village lighting

- [x] Use Blackwater Wood as the reference for foliage, contact shadows,
  wet surfaces and moving mist. Retain daylight and the storm in Fellwater
  and moonlight on the two night routes. Use the player's global frame limit.
- [x] Place 164 decorative instances by the beck, 149 around Moonfall and
  210 in Hearth, including 37 ivy trails on five cottages. Leave these
  details out of the initial collision pass. Add a Rainwash material for
  each route. The later plant contact pass covers the solid scenery.
- [x] Save the maps in Unreal Editor. Verify the three opening views,
  ground detail and walking in one 2560 × 1440 Development session.
  Fellwater, Moonfall and Hearth showed 11, 15 and 35 drifting fog banks.
  Walks covered 194, 197 and 194 cm respectively and finished grounded.
  Opening samples ran at 57.8, 52.1 and 55.1 FPS over about 2.5 seconds
  each. See `Saved/Logs/WeatherPlay.log`. The samples precede the distant
  window and foliage adjustments in Hearth.
- [x] Move the spruce away from Croft 09, keep the near window bars and
  remove their 896 triangles from the distant LOD. Adjust glass emission by
  distance and angle. Apply a local distance fade to leaf colour and
  transmitted light on 4,623 oak instances. Update all three menu previews.
- [x] Compare three 1440p captures of the overlook one second apart. All
  four windows on Croft 09 remain lit in each capture. The final village,
  ascent and gate samples measured 54.2, 47.0 and 55.2 FPS. Both 241 cm
  walks finished grounded. See `Saved/Logs/GlassPlay.log`.
- [ ] Check the glass while moving past the mesh LOD transition and during
  a slow camera pan. Three still frames only sample the fixed viewpoint.
- [ ] Assess the change from sunlight to storm during story play, inspect
  the chapel from the porch and check the full climb for frame pacing.
  Short opening samples do not establish sustained 60 FPS.

## Blackwater Wood

- [x] Create the fourth Free Exploration map. Keep its forest lighting and
  add the same first-person knight, sword and encounter controls as the valley.
- [x] Set four viewpoints along the wet trail. Place two fallen trees, moss,
  hanging ivy, roots, ferns, gravel and leaf litter. Add moving cloud cover,
  canopy wind, leaf drift, 15 local fog banks and a cool dusk grade.
- [x] Build the Development Editor module with a four-part walking benchmark.
  Target 60 FPS at 2560 × 1440 on the RTX 3080 with native shading quality.
- [x] Complete the 59 m route in four walks with camera turns at native
  2560 × 1440 with DXR shadows. Without a cap, section averages ranged from
  55.62 to 72.93 FPS and the lowest section 1% low was 45.73 FPS.
- [x] Record the original 30 FPS baseline through the Free Exploration
  menu. All four sections averaged 30.00 FPS, with
  901 frames total, no frames over 35 ms, no airborne frames and all four
  end points reached. See `Saved/Profiling/Blackwater30.csv`,
  `Saved/Profiling/BlackwaterOpen.csv` and `Saved/Logs/BlackwaterFinal.log`.
- [x] Remove the former 60 FPS forest override and the special review bypass.
  All four maps honour Unlimited or the chosen numeric limit. The pause
  menu can change it in the forest. Keep VSync independent.
- [x] Verify Unlimited through Free Exploration at 1600 × 900, 100% scale.
  Blackwater reported t.MaxFPS = 0 and VSync off. All four legs finished
  at 101.49–136.95 FPS with no frames over 35 ms. See
  `Saved/Logs/FreeFrameLimit.log` and `Saved/Profiling/Blackwater.csv`.
  Save the Nanite usage flag on both wet root materials and set it on import.
- [x] Measure the 60 FPS cap on the RTX 3080. The first pass reached all
  four targets in 1,784 timed frames. The menu-to-play transition took
  3.22 s. See `Saved/Logs/BlackwaterWarm.log`. After the material edits
  the same transition took 3.35 s, including 2.68 s of warm-up. No root
  material warnings recurred. Unreal created 394 graphics/compute pipelines
  during forest warm-up and zero more during the review. No timed frame
  exceeded 35 ms. The texture pool stayed at 4,096 MiB and the temporary
  upload budget returned to 50 MiB.
- [x] Clear the Ridge approach from (54, 1.35) to (59, −0.60) metres.
  The 1440p walker stopped at X = 58.10 m and timed out after 12 s.
  That leg stays excluded from the walking average in the report based
  on `Saved/Profiling/Blackwater60.csv`. Move the obstructing mossy log onto
  the bank and retain its collision. The targeted 1600 × 900 walk finished
  grounded at (58.92, −0.57) m, within 9 cm of the original destination.
  See `Saved/Logs/RidgeClearance.log` and `Saved/Logs/BrushWalk.log`.
- [ ] Review the damp shadows, silhouettes against the fog, the transition
  from the windfall to the high trail and the depth of the distant ridge
  by eye. Check off-trail collisions and longer sessions separately. A
  visual comparison with Alan Wake 2 remains subjective.

## Trails and night lighting

- [x] Add local soil, leaf and stone layers to all three terrain meshes.
  Bring in three Poly Haven scans with tile padding for Real-ESRGAN x4plus.
  Keep the original DirectX normals and mask data.
- [x] Save 25 ground decals in the valley, 20 at Moonfall and 36 in Hearth.
  Fit 2,125 small stones and 696 tufts and herbs to the banks and verges
  in the original planting pass. Preserve the storm crater and the original daylight.
- [x] Add sparse twinkling, occasional meteors and a slow change in the lunar
  disc, halo and directional light to both night locations.
- [x] Give Moonfall and Hearth a shared meteor radiant, variable speeds and
  occasional pairs. Let each part of the trail fade independently after the flare.
- [x] Check all three maps in one 2560 × 1440 standalone session. Each
  walk covered 196 cm and ended grounded. The 2.5 s opening samples ran at
  69.5 FPS in the valley, 55.4 at the chapel and 60.2 in the village.
  See `Saved/Logs/EnvironmentReview.log`.
- [x] Fade ground projections on steep rock faces and give the first meteor
  time to clear startup loading. The night follow-up captured it over both
  maps at 16.6 seconds. Directional intensity varied from 4.04 to 4.25 lux
  in the chapel sample and 4.29 to 4.50 in Hearth. Opening samples ran at
  56.1 and 60.5 FPS. See `Saved/Logs/NightPass.log` and the two
  `*Firmament.png` views in `Saved/Screenshots`.
- [ ] Review frame pacing from the chapel trailhead to the porch and
  inspect the change to distant turf while climbing towards Blackspire.

## Hearth Vale exploration

### Vespers Chapel

- [x] Set the chapel between the crofts at the last bend in the village.
  Join both approaches to the high road. Retain the four existing viewpoints.
- [x] Model the pointed doorway, empty bellcote, open trusses, slipped slate
  and broken windows. Place the font, damaged pews, votive stand and carved
  altar around a clear central aisle. Add ivy, moss, leaf litter and drifting
  dust in the window light.
- [x] Walk from the road up the six rises and between the pews to the
  altar in standalone Development at 1600 × 900. The 64 × 180 cm capsule
  cleared a 210 × 365 cm entrance. The knight stayed grounded through
  the threshold and the 16 cm chancel step. See `Saved/Logs/VespersReview.log`.
- [x] Replace the upper fog volumes with moving mist that fades against
  nearby surfaces. On the final walk, the knight reached the altar in
  13.16 seconds with no airborne frames. The engine averaged 122.1 FPS
  over this route at 1600 × 900. See `Saved/Logs/VespersMistReview.log`.
- [ ] Inspect the smaller return path and the side aisles by hand when
  reviewing the full village walk at 1440p.

### Village and high road

- [x] Add a separate title destination. Leave the village empty until the
  player chooses to spawn an opponent.
- [x] Place the village, upper road and castle exterior on one terrain mesh.
- [x] Keep the building sources editable and reuse the enhanced surface library.
- [x] Adjust moonlight, windows and rock ledges after the first in-game review.
- [x] Check movement and ground contact at the village and on the ascent
  at 2560 × 1440. Both short walks passed.
- [x] Extend planting onto the slopes, add wind to distant turf and animate
  32 local mist banks. Check the village, ascent and gate at 1440p.
- [x] Reduce distant shimmer and compare two fixed village views one second apart.
- [x] Replace the old keep with the Nanite Blackspire exterior,
  carved openings, a wrought gate and separate stone and trim materials.
- [x] Break the gate piers, battlements and a spire in the Blender source.
  Reimport the 833,532-triangle mesh, retain complex collision, and add
  37 ivy trails and 51 moss clusters to the wall ledges.
- [x] Place woodland belts along the switchbacks with persistent crown meshes.
- [x] Add 498 young oaks and 153 mossy rocks inside the bends. Extend
  distant tuft shading from the inner hill across the valley.
- [x] Add moving black-blue smoke with depth clipping at the fortress and
  on the approach. Check both slopes for bright green patches in play.
- [x] Shape 12 overlapping billows with softer edges and thinner smoke
  across the upper towers. Check the view from the village, ascent and gate.
  Before the outer woods, short samples at 2560 × 1440 measured 64, 52 and 57 FPS.
- [x] Extend mixed woodland across the side ridges and outer saddles. Bring
  scrub and young trees up to the margins of the high road. The distant
  treeline held across two fixed village captures one second apart. Short
  walks at the village and ascent stayed grounded. Standalone samples at
  2560 × 1440 measured 62 FPS at the village, 48 on the climb and 57 at the gate.
- [x] Replace sparse infill with mixed stands and thorn cover. On a 3 m
  grid across the forest, 90,687 of 214,157 samples were more than 8 m
  from a trunk before the change, and zero afterward. Road, village,
  castle and boundary clearances are outside the sample. Add a separate
  copse by the first cottage and low planting below the switchbacks.
  See `Saved/Logs/CanopyImport.log` and `Saved/Logs/CanopyEdge.log`.
- [x] Inspect the forest from both slopes and the gate in Development
  at 1600 × 900 with Low view distance and full tree density. The short
  camera samples ran at 59–60 FPS with frame generation enabled. Both
  walks stayed grounded. See `Saved/Logs/CanopyFinal.log`.
- [ ] Recover the remaining frame time on the wooded approach while retaining
  distant coverage. Inspect the ground between the bends during movement.
- [ ] Check individual arch edges and shaded buttresses at walking distance.
  The FBX importer reported some near-zero tangents and binormals.
- [ ] Review the vegetation transitions during camera turns and vary the
  repeated croft silhouettes.
- [ ] Walk the full route to the gate and review frame pacing at 1440p.

## Articulated hands

- [x] Fit the leather lining to a human hand and keep the overlapping
  plates rigid. Share the gauntlet across the story and combat scenes.
- [x] Add four metacarpals, constrained finger controls, five IK targets
  in the Blender workshop and two corrective shapes. Save 20 reusable
  poses with previews in `ArtSource/Knight/Cast.blend`.
- [x] Fit each finger to the two sword grip radii, cube edges and moving
  door plane. New objects need an authored pose and contact surface.
- [x] Use the supplied recordings to time the overhand lift, torch return
  and door press. Move the held cube and wrist together while breathing.
  Let the open fingers relax independently after release.
- [x] Run `-HandReview` at 1600 × 900 through pickup, gaze activation,
  sword, fire transfer and initial door movement. Before the final thumb
  trim, the pickup sampled a 0.13 mm gap before GPU morphs. The wrist
  moved 0.00 mm relative to the held cube and the free palm travelled
  1.81 cm vertically. See `Saved/Logs/HandReview.log`.
- [x] Shorten the thumb tip and its plate by 3 mm. Move the IK target
  and both contact samples with the leather. The FBX importer reports a
  bind pose warning but loads all 21 bones and both corrective shapes.
- [x] Check the trimmed glove in Moonfall with the sword sheathed.
  Raising, charging, lowering and walking passed. The wrist travelled
  4.00 cm sideways and 3.48 cm vertically while walking. See
  `Saved/Logs/ThumbClearance.log` and `Saved/Screenshots/ThumbHiltWalk.png`.
- [x] Refit the fifteen finger plates in Blender, seat eleven brass rivets
  and turn the three thumb segments onto the back of the glove. Check
  the open palm, box grip and door press in the pose workshop.
- [x] Run the refitted gauntlet through cube pickup, sword, fire transfer
  and door pressure at 1600 × 900. The sampled pickup gap was 0.37 mm.
  See `Saved/Logs/FingerPlateReview.log` and `Saved/Screenshots/PlateDoorPress.png`.
- [x] Rebuild the three thumb plates with overlapping edges and a rounded
  cap. Smooth the leather at the joint and inspect the box grip, open
  hand and door press in Blender.
- [x] Narrow the exposed thumb and cap by up to 19%, shorten the tip
  by another 5 mm and adjust the contact samples and workshop IK target.
  Key a lower, relaxed thumb after frame 382 in the cube pickup action.
  See `Saved/Screenshots/SlimThumbPose.png`.
- [x] Keep the reviewed thumb proportions. The final hand review reached
  the door after pickup, gaze activation, sword and fire transfer. The
  sampled pickup gap remained 0.37 mm. See `Saved/Logs/SlimThumbReview.log`.
- [ ] Review the new thumb at the cube bevel and the hilt on a physical
  controller. Check the wrist when changing direction quickly.

## Story demo 0.8.0

- [x] Connect both maps through the meadow awakening, storm, star inspection
  and transition to Moonfall. Keep free exploration on the title menu.
- [x] Gate the chapel encounter on obtaining the sword and lighting the torch.
  Use the paired execution for the scripted ending.
- [x] Add controller prompts, XInput motor cues and the title return action.
- [x] Author the replaceable wall brand and mirror in Blender and integrate
  the atmospheric effects in the real-time renderer.
- [x] Keep the hands below frame during both awakenings. Add black mist,
  pressure-driven door movement and sword stow before the end card.
- [x] Gate presentation of the opening view on render and streaming readiness.
- [x] Replace the strike marker with a shaped stream bed and water surface,
  update collision and tie local rain spray and ripples to drop contacts.
- [x] Stage both wake-ups, fit the two hands to a shared sword grip,
  start the execution earlier and add 8K colour detail to the wight.
- [x] Restyle title and pause menus, settings, loading, story and combat
  prompts and the end card with scalable type and distinct key labels.
- [x] Constrain the pickup and first reverse draw to the porch side of
  the wall. Extend the paired finisher through a resisted thrust, sustained
  contact and extraction with timed blood, audio and motor responses.
- [x] Run the development story route at 1280 × 720. Check the new
  straight-on pickup with a guard-to-tip visibility trace in Moonfall.
  The finisher released its camera after 6.19 s and the sword was sheathed
  before the end card. The review uses scripted positions and button events.
- [x] Seat the cube on the glove, then levitate it at a fixed inspection
  distance. Align the index finger with the star and time the light, sound
  and controller cues to the touch and transition.
- [x] Share the chapel door's finger and thumb poses with the mirrored
  support glove. Key the wrist roll, palm contact and release in Cast.blend.
  Sweep a blue glow up the bevels and let a short burst of stars follow
  the cube. Tie the hand light and audio swell to lift-off.
- [x] Check the pickup, first hover, star alignment and fingertip contact in
  the standalone valley. The first 1600 × 900 capture exposed an overlap
  between the prompt and fingers and weak reflected light on the glove.
- [x] Check the brighter reflection on the palm and the clearance of both
  prompts in a second 1600 × 900 run. The 2.72 s lift sample averaged
  80.6 FPS including captures. See `Saved/Logs/CubeLiftFinal.log` and
  `Saved/Screenshots/CubeRise.png`. The development route uses
  `/Game/Dale/Fellwater?Story -game -StoryReview -CubeReview` and exits
  after the touch, before level travel.
- [x] Match the recorded overhand pickup in Cast.blend. Close the thumb
  and fingers on opposite faces of a 10 cm mirror, turn both around the
  same pivot and stand before releasing it. Keep the existing controls.
  Move first contact to 0.84 s and begin player rotation at 4.60 s.
- [x] Align the pad of the right index finger to the physical star face.
  The first 1600 × 900 pass measured 0.95 mm of glove overlap on pickup
  and a vertex on the fingertip pad within 0.01 mm of the star centre.
  See `Saved/Logs/ReferencePickup.log`.
- [x] Refine the open left palm after release. Raise the thumb base
  toward the index, shorten the thumb and stagger the four fingertips.
  Preserve the reviewed pickup through frame 382. The second standalone
  pass reproduced both contact measurements. The lift averaged 102.4 FPS
  over 386 frames at 1600 × 900 including captures. See
  `Saved/Logs/OpenPalmFinal.log` and `Saved/Screenshots/CubeHover.png`.
- [x] Review the open glove and cuff during hover. The earlier right-hand
  star touch was superseded by one second of gaze activation.
- [ ] Judge the lift on a physical controller and check the small blue
  reflection along the lower bevel while rotating the star into view.
- [x] Grade the impact lip and adjust the pool and rain heights. Add planted
  turning steps, two-way pressure-only hinges, animated loading, native-size
  HUD type and a circular reticle.
- [x] Reduce grass overlaps, distant wind and redundant hill updates.
- [x] At 2560 × 1440, turn in place, walk from 230 cm to the crater without
  jumping, take the cube, traverse the doorway under pressure and return
  from the end card. See `Saved/Logs/GloveRoute.log`. A short down-facing
  grass comparison measured 94.62 to 96.21 FPS at rest and 98.67 to
  101.21 FPS walking 4.4 m. These are local samples with concurrent editor
  activity. The reported severe slowdown was not reproduced here.
- [x] Key the left wrist and thumb to the torch reference. Let the wick
  catch at 1.95 s, then clear the flame and return palm up. With the sword
  stowed, reach for the right-hinged door and press fingertips first.
- [x] Move the casting thumb base 2.4 cm toward the knuckles as the
  sword grip opens. Fit the return pose in Cast.blend to the supplied
  hand footage and keep its finger arc and thumb position in Moonfall.
  Compared the 3.61 s return at 1280 × 720 in play. The right hand
  keeps its existing door press pose.
- [x] Review the Moonfall entrance in play at 1280 × 720. The first pass
  reached 86 degrees and the back room. The follow-up captured the revised
  handoff, fingertip contact and palm pressure before manual exit.
- [ ] Check reverse door pressure from the interior in a single game instance.
  Profile dense grass where a large frame-time spike is reproducible.
- [ ] Check the pickup from both sides of the porch and judge the sound mix
  in the dark room. Confirm the grip and blood effects at normal speed.
- [ ] Test stick precision, vibration strength and timing with a physical
  Xbox Series controller. Review the full route at the target resolution.

## Valley foundation

- [x] Build the game and editor modules, place four playable viewpoints.
- [x] Author the terrain, riverbed, stream surface and daylight.
- [x] Dress the pasture, stream, ridge and distant slopes. Inspect the editor views.
- [x] Add head motion, surface footsteps, positional water audio and gamepad bindings.
- [x] Verify standalone movement, jumping, landing and wall collision. All eight
  sound waves loaded, both ambient loops and alternating grass steps started.
- [x] Compare TSR 80% and native TAA. Keep native TAA for the measured machine.
  The original four viewpoints returned 69.49–75.33 average FPS at native 1440p.

## Environment polish

- [x] Dress the upper and reverse slopes, woodland edges and outer banks.
  Audit every 10 m square in stream coordinates. All 10,000 cells contain
  at least six authored instances in the saved level.
- [x] Add close grass on the walkable hills, verify that it loads above the valley.
- [x] Animate foliage in the breeze and add falling leaves and local insect groups.
  Verify rendered instance movement for all three types.
- [x] Balance the afternoon light, cloud shadows, shafts and bloom.
- [x] Test five native 1440p views including the new Summit stop, then verify
  walking, running, landing, collision and camera settling in the same run.

## Valley sound

- [x] Prepare 18 Sound recordings as 45 editable waves, including six
  ambient loops and varied movement effects. Keep weapon effects with
  the sword component so they follow blade contact and animation.
- [x] Locate leaves and bird calls in tree crowns, insects near flowers,
  water along the channel and ripples near obstacles. Vary wind with
  exposure and add breath recovery, clothing and boot impacts.
- [x] Record and listen to the standalone walk in UE 5.9. All 45 waves
  loaded and all six loops played. The 31.42 s stereo capture at 48 kHz
  covered the bank, wading, a sprint and landing, summit and glade.
  The peak was 0.186 on a scale of 0 to 1. This route skips combat.
- [x] Import nine armour variations, six earth contacts, four leaf steps
  and five menu cues. Blend the plates with gait intensity. Use the
  surveyed roads and ground decals for footsteps and keep Blackwater
  free of armour. Route navigation and button sounds through the effects
  volume, including during pause.
- [x] Record the pause menu, Settings and valley route in standalone play.
  The first recording was silent when the window lost focus. With background
  audio enabled for the capture only, 69/69 waves loaded and the 25.07 s
  stereo mix peaked at 0.178 at 48 kHz. The route covered turf, leaves,
  earth, stone, gravel, wading, sprinting and landing. See
  `Saved/Logs/FoleyCapture.log` and `Saved/Profiling/FootstepMix.wav`.
- [ ] Compare the balance on headphones. Check title hover and sliders by
  hand, then listen at the edge of the night trails and on the village road.

## Sword audio

- [x] Preserve the ten supplied MP3s and edit twelve mono effects for UE.
  Trim the swishes out of contact sounds. Separate the withdrawal from
  the second flesh recording and cut a wood release from splinters and steel.
- [x] Time the scabbard sounds to blade travel. Alternate regular swings
  and soft-tissue hits. Use the contact material for trees, rocks, terrain,
  armour and parries. Keep the original heavy swing and wight voices.
- [x] Listen to the master output with valley ambience. The first pass
  ended before the execution. After lifting the stone decay, moving the
  clash ring earlier and loading these short clips as inline PCM, the
  rapid chain pass triggered all twelve edits. It included an interrupted
  stow, a parry, eight damaging hits and an execution. The 39.08 s stereo
  recording at 48 kHz peaked at 0.301 (−10.4 dBFS) with no clipped samples.
  See `Saved/Profiling/SwordMix.wav` and `Saved/Logs/SwordMixReview.log`.
- [ ] Compare the mix on the intended speakers or headphones, including
  the wet and shingle terrain variants away from the recorded route.

## First-person knight

- [x] Relax the sheathed stance. The ankle targets move under the hips
  and the elbow bend moves behind the wrists. Check the pose in Hearth Vale
  with the sword stowed, drawn and stowed again. The initial 1440p pass
  showed the left elbow 9.7 cm outside the shoulder, down from 16.9 cm.
  The scabbard still appeared detached in that pass.
- [x] Fit a separate leather belt to the plate. Add brass D-rings and
  connect the two hangers to the animated pelvis after foot placement.
  Bring the scabbard mouth 4 cm closer to the left hip at rest.
- [x] Inspect the belt from the side and from above in the 1600 × 900
  Hearth Vale game. Both hangers met the brass rings. Check the shadow
  before and after drawing and stowing the sword. Both stops were grounded.
  The left elbow sat 7.7 and 7.2 cm outside the shoulder, the right 4.8
  and 5.0 cm. See `Saved/Logs/SwordBeltPlay.log` and the `HearthHangers.png`,
  `HearthBelt.png` and `HearthStowed.png` captures under `Saved/Screenshots`.
- [ ] Inspect the left glove and new belt during an uphill sprint and a
  spell cast. The standing review covers the draw and the return to rest.
- [x] Fit the Gothic plate body to the first-person view. Connect the legs
  to actual travel and terrain height, and solve the arms to the grip.
- [x] Model the two-handed sword and closed gauntlet in Blender. Add
  reflective steel, blackened plate, brass and leather to the game.
- [x] Refine the longsword in Blender with a 30.7 cm cross, fluted fittings,
  a leather wrap and a brass maker's mark. Preserve the 107 cm blade,
  hand anchors and animation tracks. Export 28,960 triangles and two
  UV channels. Enlarge a 2048 × 512 steel strip to 8192 × 2048 with
  Real-ESRGAN x4plus.
- [x] Import the sword and refresh both the clean steel and film materials.
  Unreal reported 28,846 render triangles, two UV channels and eight slots
  in `Saved/Logs/LongswordMesh.log`. In the 2560 × 1440 valley review all
  five cuts registered. The centre block stopped damage, the low and rear
  probes got through, and the forehand struck the wall once. Stow and draw
  were sampled in motion. The five-second idle sample averaged 69.59 FPS.
  See `Saved/Logs/LongswordReview.log` and `Saved/Screenshots/LongswordGuard.png`.
- [ ] Inspect the brass mark and the film on the new fuller during a moonlit
  duel. The valley review started with all three clean film surfaces.
- [x] Add draw, stow, guard, a three-cut regular chain and a two-cut heavy
  chain on both input layouts. Keep the view free of combat UI.
- [x] Check the five cuts in open space, guard, stow, stride, draw and
  blade contact with the wall in the development game. The controller
  inputs in this check were injected through Unreal. The stationary
  sample at the wall reached 68.37 FPS at 2560 × 1440 over five seconds.
- [x] Fit fluted vambraces and rolled cuffs to both forearms. Add a 4K body
  colour atlas and a separate wear mask to the blackened steel. The 24-bone
  rig passed the same sword review with all five cuts and one wall contact.
  The new five-second stationary sample measured 68.44 FPS at 2560 × 1440.
- [x] Compare the existing sword pose, guard and riposte references with
  first-person footage from Kingdom Come: Deliverance I and II.
- [x] Move the hands forward in the right stance, turn the edge and tuck the
  right elbow under the high left guard. Match the five cut actions to the
  two glove sockets and preview the guard in Blender.
- [x] Lower the ready grip by 10 cm and bring the point into view. Match
  the entry and recovery keys in Blender. Carry the grip by the right hip
  at steep downward angles and keep the attack arcs independent of this pose.
- [x] Replace the high guard with a diagonal blade across the centre and
  both wrists low on the left. Check incoming point damage against the
  moving blade. In the standalone test the centre hit did zero damage,
  while hits below the blade and from behind each did one point.
- [x] Move the low grip in front of the right hip and guide the left elbow
  around the breastplate. Keep both hands on the hilt while inspecting the
  ground. Compare the Blender pose with the arm joints in the 1440p game
  at the bank, including a draw at 88 degrees down and a step forward.
  The final standing view shows both boots. The forearm stayed in front of
  the cuirass in the inspected poses, with the blade on the right.

## Surface detail

- [x] Rebuild the 100 surface maps identified in `Tools/surfaces.csv`.
  Check package dimensions against the manifest. The 53 maps at 8192 px
  include the colour and normal maps of the broadleaf trunk. The 47 maps
  at 4096 px include its leaves, leaf cutout mask and smaller branches.
- [x] Add a close tree view and resident mip readings to the optional
  standalone review. Retain the original package paths and wind data.
- [x] Check all five cuts, draw, stow, guard and one wall contact in the
  updated game. At the glade tree the game reported 8192 px resident for
  bark colour and normals and 4096 px for branch and leaf colour. The
  five-second stationary wall sample measured 62.92 FPS at 2560 × 1440.
- [x] Clear ten per-texture limits on bank stones, crags, wall and gravel.
  Verify the three shared river stone maps at 4096 px resident, up from
  a 512 px limit. Inspect the two bank views at 52° and 71° down with
  the sword drawn. The centre stays clear in both. The same 1440p run
  covered all five cuts, one wall contact, draw, stow and guard. The
  five-second stationary wall sample measured 64.35 FPS.

## Wight encounter · 0.4.0

- [x] Model the fluted armour, mask, segmented neck, talons and blade in
  Blender. Bind the split knee, jaw and rolling eyes. Import 27 bones,
  14 surface slots, two upscaled 4K maps and the hinged left glove.
- [x] Author Idle, Walk, Run, Alert, Block, Slash, Chop, Stab, Flinch,
  Stagger, Death and Finish as editable Blender actions. Sample at 60 Hz.
- [x] Add one patrol, perception, pursuit, sweeping attacks, guard,
  stagger, defeat and restart. Add spatial breathing, snarl and scream,
  metal sparks, blood spray, attached spatters and ground stains.
- [x] Keep both actors at their current positions throughout the execution.
  Use a reach and clearance check on entry. The first build moved the
  target to 105 cm. That adjustment has been removed. The reference
  animation holds both ankle pivots within 1.7 mm until the cut (frames
  0–28). This measures the Blender curves, not terrain contact in play.
- [x] Complete the standalone duel at 2560 × 1440. The first review
  missed the parry and needed one direct damage event after four strikes.
  After correcting the thrust and removing that fallback, the second
  review parried the opening thrust and landed seven sword hits. The
  execution began at 100.5 cm. Maximum position change for each actor
  during the execution was 0.000 cm at log precision. Both the release
  and final resting pose were captured. The run averaged 60.99 FPS
  over 1,460 frames in 23.94 s, including 12 screenshot requests.
  See `Saved/Logs/WightReview.log` and `Saved/Screenshots/Wight*.png`.

## Title and encounter menus

- [x] Give **Start Demo** initial focus and move all three destinations
  to **Free Exploration** with previews. Return to the selected menu
  item after leaving the location list or settings.
- [x] Replace the title lettering, illustrate the egret emblem and 17
  action and category marks, and apply Alegreya to the menus, settings,
  controller legends, prompts, loading screen and end card. Grade the
  live glade separately from gameplay and retain blur during pause.
- [x] Complete the 2560 × 1440 standalone `-InterfaceReview` route. Back
  restored focus, settings edits were cancelled, and the game started
  at the valley wall without a story or an opponent. Spawn and removal
  passed. Moonfall and Hearth each opened independently. Start Demo went
  through the cube, sword, torch and door to the end card and back to the
  title. See `Saved/Logs/InterfaceReview.log`. Inputs and some story
  positions were scripted.
- [x] Use explicit SVG gradient coordinates for the selection wash.
  Confirm the red stroke, value arrows and spacing in the 1440p menu
  captures after the change (`Saved/Logs/InterfaceMenuFinal.log`).
- [ ] Check the quill hotspot, slider dragging, and physical D-pad focus
  at the TV. Inspect the first settings transition on other resolutions.
  Slate expanded its vector cache once during the final menu check.
- [x] Add a separate pausing **Encounter** menu for spawning one wight
  on clear ground, replacing it or removing it. Keep the original patrol
  start for the automated duel only.
- [x] Add four graphics presets, individual overrides, hardware shadow
  support detection, display controls and three volume sliders.
- [x] Tune the four presets at the Blackwater entrance. Low retains
  moving shadows, atmospheric fog, ground cover and ambient occlusion.
  Share material quality and scene colour format across all four presets.
  In the initial test four 2048 px cascades made High slower than Epic.
  With two 1536 px cascades on High, the final uncapped RTX 3080 review
  at 2560 × 1440 output measured Low 89.59, Medium 78.27, High 67.60 and
  Epic 51.00 FPS. The five-second stationary samples exclude settings
  transitions and capture time. See `Saved/Logs/PresetReview.log` and
  `Saved/Screenshots/BlackwaterPreset*.png`.
- [ ] Check moving foliage, distant shadow transitions and water on the
  other maps, including 1080p on the proposed minimum hardware.
- [x] Verify the earlier borderless menu at 2560 × 1440. The first pass exposed a
  focus change under the stationary pointer and a forced window larger
  than the DPI-scaled desktop. The second pass kept the full settings
  panel in view. High applied shadow quality 2 and ray-traced shadows 0.
  The isolated settings file retained sound effects at 95%. Start Game
  left the meadow empty, Tab paused, Spawn Enemy placed a live wight
  5.5 metres ahead, Remove Enemy cleared it and Exit Game closed the game.
  See `Saved/Logs/MenuReview.log` and `Saved/Screenshots/Menu*.png`.
- [ ] Check mouse and controller feel, speaker balance and alternate
  aspect ratios. Try blocked spawn locations in the woods and on steep banks.

## Two-handed sword revision · 0.9.0

- [x] Refit the eye-level guard to the existing 107 cm blade. Key the
  two attack chains, riposte, guard, walk and two small grip adjustments.
  Inspect the four-slot **Sword study** action and both finger actions in
  Blender. The ten grip tracks contain 102 control poses at 100 fps.
- [x] Implement shared reach limits, elbow and wrist control, a swept
  cutting edge, point-led counter, brief weapon-only contact resistance,
  directional wight recoil and material-specific impact effects in source.
- [x] Integrate the revised story and sword work in the 0.9.0 source
  build. Keep the Blackwater camera and night framing. Build
  FellwaterEditor Win64 Development and run one 1600 × 900
  `-SwordReview -ContactReview -ChainReview` pass on 29 December 2026.
  The armed walk and forehand into a high cut kept both hands on the
  grip at the sampled frames. The blade lodged in wood, came free on E
  and stopped against stone. Redraw took 1.412 s. The close guard probe
  found no blade crossing at the trunk. This section averaged 112.81 FPS.
- [x] Parry and finish the duel in the same pass. Three hits registered
  on thigh, arm and chest armour. The linked descending cut opened the
  execution. Neither actor drifted during the execution. The duel averaged
  82.26 FPS over 1,637 frames including captures. These figures apply to
  this review at 1600 × 900. The 1440p target remains unverified here.
- [ ] Check a point-first riposte, a heavy strike against the wight and
  exposed flesh in hands-on play. Assess grip clearance in quick turns,
  controller response and the sound balance of the four surfaces.

## Blade contact and wight movement · 0.5.0

- [x] Rework twelve Blender actions and expand the wight to 37 bones.
  Add finger, cloth and tear controls, vascular eye backs, slower eye roll,
  directional reactions and knee flexion. Sample the sword against leg
  capsules at 60 Hz. The smallest clearances were 32.34 cm in idle,
  16.87 cm walking, 17.52 cm running and 1.92 cm in the death action.
- [x] Use a driven blade collider, passive resistance, skinned triangle
  contacts, energy-dependent marks, wood extraction and flesh withdrawal.
  Add a white aim point, contextual input prompts, a timed riposte and
  one queued press through impact. Rework both hands on steep cuts and
  lower the scabbard draw path to clear the camera.
- [x] In the 1440p contact and chain review, lodge and pull the sword
  free, strike soil and rock, sheath and redraw, then approach the oak.
  The close-guard segment was clear in the sampled pose. Two regular
  chains reached the descending cut. The first hit left thigh armour,
  exposed right thigh and chest plate in sequence. The duel recorded
  eight damaging contacts, a parry and an execution at 100.5 cm.
  Both roots moved 0.000 cm and enemy yaw changed 0.000 degrees at log
  precision. The contact section averaged 69.13 FPS and the duel 57.18
  FPS with 20 duel captures. See `Saved/Logs/ChainReview.log`.
- [x] Confirm two retained bark cuts after extraction and inspect their
  side views. The 90.9 J and 150.4 J contacts created projection volumes
  with footprints of 15.3 × 3.7 cm and 17.2 × 4.1 cm respectively.
  See `Saved/Logs/ScarReview.log` and `Saved/Screenshots/ScarSide.png`.

## Overcast valley and physical falls · 0.6.0

- [x] Retune the saved valley's sky, sun, fog and exposure. Add contact
  shadows, the knight's helmet shadow and six downstream ripple sources.
  Check the player silhouette, two walking contacts and a stronger landing
  in the brook at native 1440p.
- [x] Rework wrist alignment, glove placement and attack keys. Let the
  camera turn while timber holds the blade. In `StormReview.log` the
  yaw changed by 26.16° while the grip stayed at the same coordinates.
- [x] Stage the knee drop before the hand reaches, slides and closes on
  the mask. Follow the thrust with withdrawal and a shove. In the second
  duel, execution began at 113 cm. Neither root translated and the wight
  did not turn during the animation at log precision.
- [x] Drive the ordinary death and final release with 23 Chaos bodies.
  Correct excessive joint rotation using bind-pose limits and make the
  torn cloth follow the thighs. On the reviewed patch the chest reached
  ground after 0.76 s on stagger timeout and 0.87 s after the shove.
  Inspect `StormBody.png` and `StormSide.png`. The duel averaged 70.14 FPS
  at 2560 × 1440 including three captures, before the close-guard changes.
  See `Saved/Logs/StormLandingReview.log`.
- [x] Split scratches from damaging hits, remove bone-driven hilt motion
  and check the tapered blade after the enemy animates. Tighten the guard
  on approach. At 86 cm the second close-contact pass found no passive
  sticking but recorded three overlapping frames out of 392 on the heavy
  return. The subsequent fix lets the point pivot sideways if straight
  withdrawal remains obstructed.
- [x] Give thrust, slash and chop different commitment distances. Use a
  facing retreat, shorten inward movement and widen the view for the duel.
  Keep the 88–120 cm execution reach separate from normal fighting range.
- [x] Compare five views in `Saved/Logs/RangeFinal.log`. The wight closed
  from 5.50 m, thrust at 2.21 m, backed out to 2.48 m, then slashed
  at 1.73 m. At 1.60 m the face remained visible with the crown of the
  helmet touching the top edge at waist aim. Both enemy attacks and both
  player counters dealt damage. The 677-frame run recorded no residual
  blade overlaps in the monitored range below 2.25 m. The mean was
  56.6 FPS at 2560 × 1440 including five screenshot captures.

## Wight anatomy and movement

- [x] Fit torn skin, exposed tendons, vessels and blood to the Blender
  model. Import the 12 parts with 19 material slots and retain the 16 actions.
- [x] Carry a continuous bend through the four neck joints and soften it
  during the grasp. Drive 11 loose parts independently of the action clock.
- [x] Complete the standalone 2560 × 1440 duel. The extra neck motion
  displaced the head by up to 8.3 cm. The fabric reached 11.0–22.5°
  across seven joints, the plates 4.2–8.5° and the medal 14.2°.
  Guard, parry, five sword hits and execution passed with zero root drift.
  See `Saved/Logs/WightAnatomy.log`. The most recent duel images are
  `WightReaction.png`, `WightStagger.png` and `WightKneel.png` in `Saved/Screenshots`.
- [x] Replace the nine timed sword decals with a contact-driven film.
  The 1440p follow-up recorded clean steel before impact, first transfer
  at 0.30 cm penetration and 5,735 wet texels on withdrawal. Guard, parry,
  five hits, execution and camera release passed with zero root drift.
  The run averaged 52.09 FPS including 21 captures. See
  `Saved/Logs/WightBladeFilm.log` and the EyesMid, Pierce and Shove images.
- [x] Reduce the airborne blood to fine streaks and droplets up to 3.5 mm
  across at rest. Use a 4K Real-ESRGAN thickness mask for stains and
  raise the dynamic blade film to 64 × 1024. Keep contact as the trigger.
- [x] Carry regular cuts, heavy cuts and counters through flesh and armour.
  Limit damage to one hit per swing, shorten the next wind-up and allow
  either sequence to continue. Retain weapon parries and scenery contact.
  Align wounds with the edge and shift the stance after limb damage.
- [x] In the 1440p duel, the clean blade first picked up blood at 0.51 cm
  of penetration and had 20,105 wet texels on exit. Guard, counter, three
  cuts and execution completed with zero root drift. See
  `Saved/Logs/WightCutThrough.log` and `ChainShove.png`.
- [x] Exclude rags and belts from damage. In the follow-up the low cut
  reached the thigh plate beneath the sash. Four contacts produced zero
  recoil from the body. The three cuts continued 52°, 48° and 64° in
  144–158 ms. Stone still interrupted the first arc. The run averaged
  61.81 FPS with four captures. See `Saved/Logs/WightCutsOnly.log`.
- [ ] Judge the rhythm of mixed and sustained heavy chains in open ground
  on the controller. The recorded chain used regular cuts after a parry.
- [ ] Check late fading and the look of the film in the moonlit chapel.
- [ ] Review the sleeve and sash during tight turns and the wave at idle.
  Check frame pacing without captures. The duel averaged 50.43 FPS with
  21 screenshot requests. Cloth uses limited joints without self-collision.

## Wight footwork and attacks

- [x] Add two one-second lateral steps, a high feint into a low cut and
  a descending cut with a rising return. Export 16 editable Blender actions
  at 60 Hz. All twelve previous actions retained their original sample bytes.
  Minimum blade clearance against the leg capsules in the four new clips
  was 29.11 cm before terrain and impact corrections.
- [x] Accelerate and brake along the ground, keep one footfall phase through
  walk and run changes, and circle the knight on approach and withdrawal.
  Keep attack roots stationary and allow a parry to interrupt the return.
- [x] Complete the standalone `-WightFootwork` review in the valley. The
  wight reached 365 cm/s, slowed into a lateral step and accelerated back
  to 365 cm/s as the knight sprinted away. The side frames recorded +72.1
  and −71.9 cm/s. The wight stopped at 2.57 m after the thrust. The low
  cut hit once at 1.08 s for 28 damage. The two following contacts at
  0.57 s and 1.31 s dealt 19 and 22. The run averaged 56.19 FPS over
  1,086 frames at 2560 × 1440 including eight captures. See
  `Saved/Logs/FootworkReview.log` and `Saved/Screenshots/Footwork*.png`.
- [ ] Try parrying the descending cut and sidestepping its return in a
  live duel. Inspect lateral foot contact on a slope with shorter grass.
  The automated knight kept the blade sheathed for the movement review.

## Moonfall Chapel

- [x] Add Moonfall Chapel to the title, retain the valley start, and add a
  pause-menu return to the title. Set the four new views and keep the sword
  sheathed at the trailhead. Use the existing knight, encounter controls,
  forest wind, canopy sounds and surface footsteps.
- [x] Match the portrait composition with a 64° vertical view, a rising
  path, old trees, a chimney, a double arch and a full moon. Extend the
  woods across the widescreen frame. Leave the path free of figures.
- [x] Save an editable hill, six chapel parts and local planting in Unreal.
  Recut the portal, walls and chimney in Blender. Check the colour, normal
  and roughness source maps at 8192 × 8192 in `MoonfallFinish.log`.
- [x] Increase the height fog and add twelve local banks of mist. Adjust
  the halo at the east bank, keep both sky textures resident, and remove
  the extra shadow passes from four diffuse fill lights.
- [x] Travel from the title and walk both arches in `MoonfallReview.log`.
  The first build stopped at the far wall, with a 34.7 cm trace from the
  capsule centre. The initial static view ran at 44 FPS before the changes
  to the lighting and stonework.
- [x] Verify the denser fog and new stonework in standalone play. The
  title menu loaded the hill, the player passed both arches and the far
  wall stopped movement 38.3 cm from the capsule centre. At 2560 × 1440
  the stationary trailhead view averaged 53.29 FPS over 160 frames in
  3.00 seconds without captures (`Saved/Logs/MoonfallFinal.log`).
- [ ] Profile the climb against the 60 FPS target. Review the mist around
  the eaves and stone highlights while moving with a controller.

## Left-hand fire

- [x] Key the 15 finger joints, wrist and fire socket in `Cast.blend`.
  Fit the smaller thumb only during casting. Keep the sword on the
  right or in its scabbard. Suppress sword attacks and guard until
  both hands are available.
- [x] Bind Q and LB for the stance and hold. Keep the charge after
  release. Throw with left mouse or RT. Add two 4K fire flipbooks,
  a moving light, six audio cues, projectile sweeps, a wake of sparks,
  five seconds of burning, smoke, drifting flakes and cooling ash.
- [x] Review in the 2560 × 1440 Moonfall game. In the first run, sparks
  and light were visible but the first held core was missing. Separate
  the palm meshes from the world batches, lift the core above the thumb
  and reduce overexposure. Both 4096 × 4096 atlases were resident in the
  second run. The wight took 40 direct damage and two ticks of 3 before
  the health sample. The stationary torch averaged 74.15 FPS over 2.75 s.
  The complete route averaged 56.27 FPS including eight screenshots.
  See `Saved/Logs/FireFinal.log` and `Saved/Screenshots/Fire*.png`.
- [x] Refine the four fingers in `Cast.blend`, lift the casting hand past
  the sheathed hilt and sync wrist swing to footfalls. Reviewed the open
  palm at two downward angles and full charge looking down in Moonfall
  at 2560 × 1440. The hilt stayed clear of the palm in those views.
  Walking wrist travel relative to the camera was 4.0 cm sideways and
  3.2 cm vertically. See `Saved/Logs/CastClearance.log` and
  `Saved/Screenshots/FireHilt*.png`.
- [ ] Check a short charge, quick cancellation and throw timing by hand
  with Q and LB. Compare the glove in valley daylight. The automated
  night route supplied combat inputs inside Unreal.

## Hollow character assets

- [x] Build the Blender model, skin materials, rig and 16 editable actions
  for a common enemy. Include a continuous reel and individual loops.
- [x] Compare a keyed pose from every numbered scene with its NLA playback.
- [x] Review the animation set in Blender. The first playback received
  positive feedback.
- [x] Import the approved character into `/Game/Dale/Hollow` with the
  skeleton, physics asset, baked materials and 16 separate 60 fps clips.
  The original combat encounters still use the wight.
- [x] Use the four-limb Stalk and Idle clips for the non-hostile Green
  Forest handoff. Match the stride to distance travelled on the trail.
- [x] Compare the head, both knuckles and both toes at one source pose
  per clip. The largest difference was 0.0007 cm. All 53 sync markers
  were present. Play Idle, Gallop and Hammer Fist in an unsaved PIE level
  (`Saved/Logs/HollowReview.log`).
- [ ] If a playable encounter is requested, tune collision and attack
  windows against the knight. The generated physics asset has not been
  tested for combat or ragdoll use.

## Future work

- [ ] Check the new sideways clearance at less than a metre during an
  opposing swing. The previous 86 cm heavy-return case needs a manual
  review after two automated close-contact passes.
- [ ] Check the feel of the grab near both reach limits and on sloping
  ground. Inspect foot sliding, clipping between the sleeve and elbow,
  and seams at the knee during turns. Check the ordinary death and
  the restart after player defeat with the physical controller.
- [ ] Check the cuff seam, elbow and chest edges close up and the temporal
  trails at the fastest point of a cut.

## Earlier combat and valley review notes

For combat, inspect glancing blows as the wight turns at arm's length.
Check the final guard and recovery against a moving pauldron on a slope.
Check gameplay frame time without screenshot capture against
the 60 FPS target. Inspect shallow marks from glancing blows, multi-surface
corners, fast camera turns and the cuff silhouette during heavy cuts.
Check the feel of the follow-up window on a physical controller.

Walk from the wall to the western fold and assess the grass transition on a
continuous climb. Check the look of the light and the breeze at the glade.
Check feel with a physical XInput controller, then review the water footsteps
and ambience at the banks. The automatic traversal uses the same movement
function as player input, with no physical stick or keyboard events.
For the knight, compare the two input layouts in open space to the right
of the wall. Check the release timing of RT, the weight of the RB return
cut and the visibility of both feet while looking down. Compare a head-on
execution at about a metre with an approach from the side. An out-of-reach
attempt should leave both characters free of automatic alignment.
## Windows playtest · 0.9.0

- [x] Package Win64 Shipping from `7ccd71b` and publish the
  [0.9.0 playtest](https://github.com/dantemorrigan/Fellwater/releases/tag/v0.9.0-playtest.1)
  with all archive volumes, runtime prerequisites, credits and SHA-256 checksums.
- [x] Verify the packaged menu, Start Demo, first driving subtitle, steering
  hints and pause menu exit on an RTX 3080 at 1600 × 900. Check all five maps,
  74 direct asset references, 90 runtime files and 88 audio assets in the build
  manifests. Test both archive volumes together.
- [ ] On a second Windows machine, extract all volumes together and check
  the first launch, graphics settings and first voiced line with subtitles.
  Play through the handoff and gate ending on the packaged build.
- [ ] Complete the remaining asset rights review before public distribution.

## Windows playtest · 0.8.0

The 0.8.0 playtest covers the original meadow-to-chapel story,
four exploration maps and graphics settings. The Win64 Shipping build
reached the meadow with DLSS Quality, FSR 2x frame generation and Reflex On
selected. The pause menu retained those choices. Ask testers to finish the
story, revisit the settings after restarting and report hardware-specific
issues with upscaling and frame generation. Public distribution remains
out of scope pending the asset rights checks in the README.
