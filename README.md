# Fellwater

Fellwater is a first-person UE 5.9 demo for Windows. The current source
continues past the gates of Blackspire to the storm plain of Stillreach.
The [0.9.0 playtest](#windows-playtest) ends at the gates.
Start at the wheel of a cream and orange
sedan, follow the trail into Green Forest and meet the Hollow. Beyond
the forest, explore on foot in blackened plate with a two-handed
longsword and left-hand fire magic. Look down to see the armour and
footwork. The original valley is in
`Content/Dale/Fellwater.umap`. The valley uses DirectX 12, SM6, Nanite meshes,
hardware ray-traced sun shadows, Sky Atmosphere, volumetric clouds and a Single
Layer Water material. The stream uses flowing normal maps, refraction and
screen-space reflections. Its bed and banks are part of the terrain collision.

## Source changes since the 0.9.0 playtest

Use [F5 in VS Code](#play-from-vs-code-on-windows) or the
[Windows source build](#windows-source-build) to play the current version.
The project version remains 0.9.0. Both the downloadable playtest and the
older local Shipping revision in `Saved/PlaytestFixes/Windows` predate this
integration. Git tracks the project source. Windows builds are distributed separately.

**Start Demo** follows the story. **Free Exploration** includes
[Blackspire Hall](#blackspire-hall), [Stillreach](#stillreach) and
[Shepherd's Lane](#shepherds-lane-npc-test-scene).
Choose **Duel Arena** from the title to fight the Ashen Knight.
The [graphics audit](GRAPHICS_AUDIT.md) covers the settings and picture
checks. Intermittent full-screen flicker remains unresolved.

- In the source build, follow the right lane on the crown of the highway.
  Double yellow lines mark the winding no-passing stretch, with white lines
  at the edges, following [FHWA MUTCD Part 3](https://mutcd.fhwa.dot.gov/pdfs/11th_Editionr1/part3r1.pdf#page=4).
  The asphalt stands 7 cm above the verge and tapers into the shoulder.
  The driver's right boot follows the accelerator and brake. Tyre marks
  follow the driven line. On foot, wet ground shows a deeper tread through
  shading. The print does not deform the collision surface.
- The traveller leaves a split chevron tread with a grooved heel. The
  knight leaves a leather sole with a welt and separate heel. The traveller
  takes lower, narrower sidesteps and shifts weight smoothly on reversals.
  Light cuts take about 10% longer.
- Press **Left Shift** or click **LS** to start or stop sprinting. Select
  **Settings → Gameplay & Audio → Sprint mode → Hold** and **Apply** to
  sprint only while holding the control. Profiles without a sprint setting
  start in **Toggle**. The choice is independent of the picture preset.
- Follow Ellis to the stack beside the fourth croft. After setting down
  the chest he returns to the shepherds empty-handed. Villager movement
  interpolates every frame. Aiming at a resident hides the reticle and
  blocks sword attacks and spell casts.

- In Blackwater, light through the western cloud break catches the wet
  trail. When the birds scatter, the storm cuts the direct light faster
  than the skylight. The forest floor stays visible under the firs.
- Follow the worn footpath beside the wall, the shale track at Moonfall
  and the twin wheel ruts in Hearth. Damp soil, exposed rock and the
  contact of small stones and leaves follow the local grade.
- Follow the lanterns through the walled village. Try a barred cottage
  door, look for lost cargo along the ascent and press either leaf at
  Blackspire. The knight now moves into the face of the cube
  during the crossings from the valley and Moonfall.
- Beyond the gates, explore [Blackspire Hall](#blackspire-hall). A
  mechanism beside the throne opens a way to the portal beneath the hall.
  Enter it to reach [Stillreach](#stillreach).
- The traveler plants each foot separately on uneven ground. The Hollow
  times his steps to distance. The cube settles into the palm as the hand
  takes its weight, and the gate push carries through into the release.
- Control the flashlight as soon as you step out of the car. Brief
  prompts follow the active device and retire as you learn each action.
  The first minute as a knight leaves time to walk and inspect the armour.
- Look past the first belt of trees. The road, the valley and the
  shoulders of Blackspire now have a second layer of woodland. Rocks
  and thorn mark exposed ground. The crossing and trails stay open.
- The crescent moon and castle appear during loading. Watch the
  reflection move below the island while the next location opens.
  In Hearth the loading screen stays up for the first two live frames
  while the cottages appear. Two visible frames follow before frame
  generation can resume.
- Change **Resolution** under **Settings → Display**. Choose **Keep
  Changes** within 15 seconds or the previous size returns.
- Look right from the driver's seat to inspect the seams around the seats
  and headrests. Outside the car, the spruces use their authored bark,
  moss and needle normals without extra amplification.
- Chain three regular cuts or two heavy cuts. The knight holds the blade
  to the right of the sight. The six combat actions, guard and attack
  timing are back on the 0.8.0 controls from 28 December.
- Tap **Q** with the sword drawn. The left hand opens finger by finger
  and leaves the hilt. Tap **Q** again to bring it back.
- Draw and sheathe the sword with the same field of view. At the limits of
  the guard, continue looking with the head. Sidesteps use shorter strides
  and brake more quickly when you release the stick.
- Keep pressing forward at Blackspire to push while looking to either side.
  Use **Pause → Unstuck** if you need to return to previously visited ground.
- Compare **Settings → Lighting & shadows → Ray-traced shadows** in the same view. When off,
  cascade reach and resolution follow shadow quality. The RT geometry
  pool is 640 MiB. Its 20% warning threshold is 128 MiB. Warnings remain
  enabled. The hand-held flashlight uses shadow maps for nearby Nanite
  surfaces even with ray-traced sunlight. The moving beam lights solid
  surfaces without leaving its previous positions in the fog history.
- In the valley, follow the new pools and gravel bars beyond the ford.
  A shorter spur meets the field wall. Loose stone marks the breaks.
  The distant ground uses a mix of grass, heather and exposed stone.
- The night sky moves above Moonfall and Hearth. Both chapels take
  moonlight from one side. Green Forest fades from daylight into dusk
  without the overhead light at the parked car.
- The sedan has new seat profiles, seams, leather and walnut. When the
  Hollow offers the cube, the left hand takes it from above, lifts it
  clear of the claws and turns palm up before the crossing.

## Windows playtest

The [0.9.0 Windows playtest](https://github.com/dantemorrigan/Fellwater/releases/tag/v0.9.0-playtest.1)
includes the highway, Blackwater Wood, Fellwater Valley, Moonfall and
the climb through Hearth Vale to Blackspire.

Save both numbered **Fellwater-0.9.0-Win64.7z** parts in one folder
(3.38 GB total). Compare the files with **SHA256SUMS.txt** if needed.
Open **.001** in 7-Zip and extract once. Allow at least 8 GB of free
space for the downloads and the extracted game (3.77 GB).
Launch **Windows/Fellwater.exe** and wait for **Preparing Graphics**.
If Windows reports a missing Visual C++ runtime, use the bundled
`Windows/Engine/Extras/Redist/en-us/vc_redist.x64.exe`.
The source archives on GitHub
are for developers. The playtest runs without an Unreal installation.

Choose **Start Demo** for the story or **Free Exploration** for any of
the four maps. Try **Settings** before and during play. DLSS, Reflex,
FSR and frame generation depend on GPU, driver and Windows support.
Please report the map, GPU, driver, resolution, graphics settings and
steps to reproduce any issue. Keep this build within the test group.

## Get the project

The public `main` branch contains the UE 5.9 project and editable art.
See [asset sources](#asset-sources) for credits and redistribution limits.
The tag `v0.9.0-playtest.1` identifies the exact source for the Windows
build. With repository access and Git LFS installed, run the following
in PowerShell.

```powershell
git lfs install
git clone --branch main https://github.com/dantemorrigan/Fellwater.git
cd Fellwater
git lfs pull
```

For DLSS, Reflex and FSR, install the [optional rendering plugins](#optional-rendering-plugins)
first. Follow the [Windows build instructions](#windows-source-build) to compile
the editor modules before first use. The two launchers assume UE 5.9 is
installed under `E:\UE5\UE_5.9`. Adjust their editor paths if needed.

## Open and play

See [Windows system requirements](SYSTEM_REQUIREMENTS.md) for the provisional
1080p / 30 FPS and 1440p / 60 FPS targets and the tested RTX 3080 configuration.

Double-click **Play Fellwater.cmd** to use the saved window mode.
The launcher uses UE 5.9 and prebuilt
Development Editor modules. To edit the map, open `Fellwater.uproject`
in Unreal Editor 5.9 and press Play.

### Play from VS Code on Windows

Open the folder containing `Fellwater.uproject` in VS Code with the Microsoft
C/C++ extension and the [Windows build tools](#windows-source-build) installed.
Build tasks and launch profiles require a trusted workspace. Close any running
copy of Fellwater or Unreal Editor first.

- **F5** runs **Fellwater: Play**. UnrealBuildTool checks the current checkout,
  incrementally builds `FellwaterEditor Win64 Development` and starts the game
  in a 2560 × 1440 window through the loading screen. A failed build stops launch.
- **Ctrl+Shift+B** runs the same build without starting the game.

Saved local C++ changes and saved Unreal assets work without a commit or a
new package. Import changes from external art tools into Unreal first.
Exit from the game menu once the loading screen closes. If UE 5.9 is installed
elsewhere, update the paths in `Tools/BuildFellwater.cmd` and `.vscode/launch.json`.

### Window mode, resolution and vertical sync

In this source build, open **Settings → Display** in the standalone game.
Choose **Window mode**, then **Resolution**. Fullscreen lists modes
reported by the current monitor. Windowed also offers common client sizes
that fit its work area. Borderless fullscreen follows the desktop and
locks the resolution row. The editor controls the viewport during PIE.

Use the arrows, click the row or press left and right on the D-pad.
**Apply** previews a changed output for 15 seconds. Click **Keep Changes**
or select it with Enter or A to save. Choose **Revert**, right-click,
press Esc or B, or wait for the countdown to restore the previous output.
If the monitor is no longer available, the game tries a 1280 × 720 window.
Render scale and DLSS or FSR quality control the internal image separately.

**Vertical sync (VSync)** controls synchronization with the display.
The frame limit is independent. If a DLSS frame generation mode requires
VSync off, enabling VSync switches that mode off. AMD FSR 2x allows both
settings to be selected together.

### Upscaling, frame generation and Reflex

Open **Settings → Graphics → Upscaling & AA** from the title or pause menu in the Windows
DX12 game. Choose the options below and press **Apply**. On a new profile
all three features start off. Unavailable modes are skipped. Use the
[local plugins](#optional-rendering-plugins) to enable them after cloning.

| Option | Choices and behaviour |
| --- | --- |
| Upscaling | Off, NVIDIA DLSS or AMD FSR. One upscaler controls both render scale and anti-aliasing. Switching it off restores the manual choices under Graphics. |
| Upscaling quality | DLAA or Native AA at full resolution, Quality, Balanced, Performance and Ultra Performance where supported. |
| DLSS sharpness / FSR sharpness | Each has a separate 0–100% control. DLSS uses sharpening during tone mapping. FSR uses its own RCAS pass with tone mapper sharpening disabled. Both operate before the HUD. |
| Frame generation | Off, AMD FSR 2x or supported DLSS multipliers from 2x to 6x. This choice is independent of upscaling. Generation pauses in menus and during map warm-up. VSync compatibility depends on the selected mode. |
| NVIDIA Reflex | Off, On or On + Boost. DLSS frame generation keeps Reflex at least On. |

Use **Play Fellwater.cmd** or standalone `-game`. Editor viewports and
in-process PIE keep the built-in rendering path. On RTX 3080, try **NVIDIA
DLSS → Quality**, **AMD FSR 2x** and **NVIDIA Reflex → On**. The AMD plugin
uses its 3.1.6 analytical upscaler and frame generator on this GPU. Its ML features depend on
supported AMD hardware. NVIDIA frame generation requires compatible hardware
and driver support. The game exposes only the generator that owns presentation
for this session. Streamline has priority when it claims the DX12 swap chain.
AMD uses synchronous presentation and redraws the interface between frames.

### Preparing shaders and assets

On a new PC or after changing UE versions, importing assets, editing materials
or clearing the local cache, close Unreal and run **Prepare Fellwater Cache.cmd**.
Wait for **Ready to play**, close the window and start **Play Fellwater.cmd**.
Preparation continues if the progress window is closed early. Check
`Saved/Logs/PrepareGameCache.log` if preparation fails.

This optional pass fills Unreal's local Derived Data Cache for the WindowsEditor
target used by `-game`. It covers project packages including the maps and
assets referenced by path from C++. The gold bar counts packages, then shows
the current batch of shader or asset jobs. A new batch starts its own count.
A moving star marks stages where the engine has no reliable total.

**Play Fellwater.cmd** reuses the cache and shows the animated island until
Unreal initializes. It skips SDK discovery for this prebuilt session only.
Both launchers build `Binaries/Win64/FellwaterCache.exe` if missing. Run
`Tools/BuildCacheWindow.cmd` after editing `Tools/CacheWindow.cs`. This uses
the Windows .NET Framework C# compiler and WPF. Update the engine path in
both launchers if UE 5.9 is installed elsewhere.

The current source build shows **Loading** at startup and during map
changes. **Preparing Graphics** appears for shader or graphics pipeline
work. The launcher reads compile events from the Unreal log. In game,
brief requests lasting less than 0.3 seconds keep the ordinary label.

The gold bar measures the current stage, such as the camera preview
frames or a known batch of compile jobs. A short moving segment means
the total is unknown, including while Unreal replaces a map or adds
work to a queue. The reflection loops every 3.6 seconds. Play starts
as soon as the scene is ready, even midway through the animation.

In the source build, the loading screen uses a 2560 × 1440 layout.
The launcher, Unreal's map loader and the in-game overlay share
`Content/Interface/Canvas/Loading.png`. At 1440p the game draws the
top 640 × 290 pixels of the illustration and the 360 × 64 water strip
at native resolution, independently of the scene's DLSS or FSR render
scale. The original caption below the illustration is outside the
sampled area. The launcher and game typeset the current label separately.
The existing Windows playtest still uses the earlier artwork.

For art changes, edit `ArtSource/Interface/Loading.svg`. The live lettering
uses the bundled Alegreya SC Medium font. Unreal's localized labels are in
`FellLoading.cpp` and the launcher text is in `Tools/CacheWindow.cs`.
Run `python Tools/loading_art.py` with
Pillow, NumPy and `resvg-py` to export the atlas. The exporter traces the
four highlights in each of the 90 frames of the original `Loading.gif`
and renders their contours at the target size. Players need no extra software.

On entering a location the game draws the other route cameras and looks
to either side and behind
the starting point once the overlay has drawn. The player stays in place.
Frame generation resumes after two gameplay frames. Switching viewpoints
or returning to safe ground clears the previous camera history.
Texture requests run more often
with extra temporary upload space during loading. The normal streaming
schedule resumes before play. Free exploration maps also prepare
the wight mesh and impact effects before the first summon.

The local cache holds compiled shader data and processed assets. Graphics
pipelines still depend on the GPU, driver and render pass. The Development
Editor build uses live draws to warm them. The overlay waits for compilation,
streaming, a quiet interval and submission to the render hardware interface.
An unchanged compilation queue has a 25-second timeout, with a five-minute
safety limit for a cold start. Check the game log for `Warmup timeout`.
Unseen effects and movement into new areas can still trigger work during play.

### Fellwater menu and prompts

**Start Demo** is selected when the title opens. The story starts on
the highway to Green Forest. **Free Exploration** opens a
separate location menu. Highlight a destination to see an in-game view
before starting there without the story sequence. The previews crossfade
as you move through the list. The menu stays in place until the first
opaque loading frame when travelling to another map.

| Free exploration | Starting point | Encounter menu |
| --- | --- | --- |
| Fellwater Valley | The stone wall beside the stream | Yes |
| Moonfall Chapel | The forest trailhead | Yes |
| Hearth Vale | The village overlook | Yes |
| Blackwater Wood | Under the first fallen fir | Yes |
| Blackspire Hall | Inside the castle gates | Yes |
| Stillreach | On the strand facing the Watcher | Yes |
| Shepherd's Lane | Rowan's conversation and movement test | No |

The hall entry starts inside the keep on the Hearth map. The standalone
`GreatHall` map is also available for development. Choose Stillreach
directly from the list or take the portal below the hall.

Use **Back**, Esc, right click or controller B to return to the title from
the location list. **Settings** is available at the title and during play.
Choose **Main Menu** while paused to leave the current run. **Exit Game**
closes the game.

Open **Settings → Controls** from the title or pause menu to see the
keyboard and mouse or an Xbox-style gamepad. Red and gold mark the active
inputs. Follow each gold line from its diamond to the action. Keys that
share an action join the same line. Click a tab, use A/D or the arrow keys, or press left/right on the
D-pad. Esc, right click or B returns to Settings with pending edits intact.
The diagrams explain the fixed bindings. They do not remap inputs.

Two egrets frame the falling star above the hand-lettered title. A red
brushstroke and a gold pointer mark the selected action. Menus use
Alegreya small caps, with italic descriptions and bolder key legends.
Story and combat prompts use the same lettering and distinguish keyboard
keys from controller buttons. The round sight has a small star at its centre.

### Shepherd's Lane (NPC test scene)

In the current source build, choose **Free Exploration → Shepherd's Lane**
or open `/Game/Lab/NPCRoom` and press Play. Rowan is a shepherd looking
for a lost ewe in the middle of the night. Ask who is still awake to hear
about the village oven, or follow the sound of a little brass bell.
The lane is separate from the story and the 0.9.0 playtest archive.

| Action | Keyboard / mouse | Xbox |
| --- | --- | --- |
| Move and look | WASD and mouse | Left and right sticks |
| Face Rowan within 3.45 m and talk | E | A |
| Choose a reply | 1–4 or up/down then Enter or E | Y / X / B / A |
| Idle, walk, run, panic | 1 / 2 / 3 / 4 outside dialogue | D-pad up / left / right / down |
| Play death | 5 | Y |
| Reset both actors | R | View |
| Leave dialogue or return to title | Esc | Menu |

Each of the nine voiced exchanges offers four replies. Warn Rowan about
a wolf to make him recoil and run. Approach him again to hear what
happened last winter. Reassure him about the miller's dog and speak to
him again. He remembers the encounter until reset or level exit. The
fall disables conversation until reset. The scene has no quest or save
changes. The conversation panel stays visible independently of subtitles.

Rowan follows the player with his eyes. His eyelids, brows and cheeks
react to the conversation, and his lips and jaw follow each recording's
timed speech cues. The scene uses the existing dialogue player and
requires no external facial animation service.

The [Blender source and export notes](ArtSource/Rowan/README.md) cover
the character, speech and materials. For a Development check, open the
map with `-game -NPCRoomReview -ExitAfterReview -windowed -ResX=2560 -ResY=1440 -ForceRes`.
The review exercises actual input and saves `NPC*.png` under `Saved/Screenshots`.
The final shots target both profiles and the resting, rounded, closed and
open mouth poses. The extra camera angles only appear during review.
The latest changes to speech timing and light at the porch still need
an in-game check.

### Walking through vegetation

In **Fellwater Valley**, press **4** for the glade. Cross the stream and
walk through the hawthorn beneath the low oak beside the larger tree.
In **Blackwater Wood**, follow the right side of the path through the ferns
and under the hanging ivy on the first windfall.

In the valley, Moonfall, Hearth and Blackwater, grass bends under each
boot separately. The leg solver
supplies the contact position and releases the grass as the foot rises.
Taller shrubs and overhead foliage follow the last 0.67 seconds of body
movement. Wind still moves the plants independently.
Brushing leaf clusters can produce a rustle and dislodge leaves or needles
that drift down and settle briefly on nearby surfaces. Leaves knocked
loose by the sword pass through the canopy and slide off steep surfaces.
Their fade timer starts on landing. This is local vertex
deformation and temporary litter. Thin branches and shrubs yield freely,
with no permanent damage or independent rigid bodies for each twig.

Mature trunks have fitted collision sections. Boulders, stone outcrops,
stumps, logs and roots support or obstruct the walker according to their
shape and slope. Loose stones at least 30 cm across in their longest
scaled dimension have collision. Smaller gravel remains part of the
ground dressing. The original chapel and village meshes retain their
doorways, floors and stairs.

### Blackwater Wood

Choose **Free Exploration** → **Blackwater Wood** to follow the wet trail
under the hanging vines, through the hollow and uphill beneath a second
fallen fir. Look down to see the knight's armour. Press **R** or controller
**X** to draw or sheathe the sword. No enemies appear until you summon one.
Use **1–4** or D-pad up, right, down and left to visit the entrance, hollow,
windfall and ridge. Pause and movement controls work as usual.

Blackwater Wood follows **Settings → Display → Frame limit** like every other map.
Choose **Unlimited** and press **Apply** to remove the in-game FPS cap.
VSync is independent and can still limit FPS to the display refresh rate.
The map keeps the same render scale, ray-traced shadows and foliage settings.
In the earlier uncapped Development run at native 2560 × 1440 on a 10 GB
RTX 3080, the four walks averaged 55.62, 58.72, 61.82 and 72.93 FPS.
The busiest sections can still fall below 60. See `Saved/Profiling/BlackwaterOpen.csv`.

With the cache prepared on this PC, selecting Blackwater Wood from Free
Exploration took 3.35 s to reach player control, compared with 15.58 s in
the earlier 30 FPS run. This comparison includes the frame limit change
and intervening scene edits. It excludes initial engine and cache startup.
In the 1440p run capped at 60 FPS, Bough, Hollow and Windfall averaged **58.26 FPS**
combined. The slowest frame took 20.50 ms. The automated walker stopped
at 58.10 m on Ridge, so the average excludes that leg. See
`Saved/Profiling/Blackwater60.csv` and [the remaining checks](ROADMAP.md#blackwater-wood).
The fallen log at the bend now sits on the bank. In a separate 1600 × 900
walk the player finished the climb within 9 cm of the original destination
with collision enabled.

The forest uses a separate rain-cloud sky, 15 drifting mist volumes, moving
crowns, falling leaves, terrain shadows and a mixture of root, gravel, moss
and leaf scans. The material varies surface roughness and the strength of
the normal map across wet patches. The shallow depressions along the
walking line are part of the collision mesh. The grove and the banks use mesh instances placed in the saved level.

Edit `Content/Blackwater/Blackwater.umap` directly. The terrain asset is
`Content/Dale/SM_Blackwater.uasset`. For a fresh import run
`python Tools/blackwater_survey.py` and then run `Tools/blackwater.py` in
Unreal Editor. The editor script creates or rebuilds its named actor groups
and local materials, reusing the terrain asset if it exists. Back up manual
changes before rebuilding. Planting and sky sources live in
`Tools/blackwater_woods.py` and `Tools/blackwater_materials.py`.
Python is only used for authoring.

For the walking benchmark, close the editor and append `-BlackwaterReview`
to the standalone Development game command below. From the title it selects
the forest through Free Exploration. After loading, it steers the player
through four sections of the trail with camera turns, records screenshots
outside the timed intervals and exits. It repositions at each viewpoint.
The review captures the loading overlay as `BlackwaterLoading.png` at the
title, before timing the forest transition. The last run replaces
`Saved/Profiling/Blackwater.csv` and the
`BlackwaterBough`, `BlackwaterHollow`, `BlackwaterWindfall` and
`BlackwaterRidge` PNGs in `Saved/Screenshots`. The CSV includes frame
times in milliseconds, a 1% low calculated from the slowest frames, the
number of frames over 35 ms, airborne frames and whether the pawn reached
each destination. The review uses the same frame limit as normal play.

### Hearth Vale

Choose **Free Exploration** → **Hearth Vale** to start above the village.
Follow the winding road or cross the pasture on foot. Open the gate
at the top of the climb or choose Blackspire Hall to start inside. The twelve
cottage doorways measure about 201–226 cm from top step to lintel, above
the knight's 180 cm capsule. Walk against a cottage door to try it. The
knight braces with one hand and hears the iron bolt catch.
Let go to lower the hand. The bolt holds in both modes. The encounter menu
lets you summon a wight on clear ground.

Four houses have a projecting upper storey. Look for paired dormers,
carved stag heads, twin flues and small lantern towers. Fifteen street
lamps lead through the low curtain wall toward the east watchtower.
Worn patches of stone paving break up the ruts. Past the last arch of
trees, three carts have lost wheels or cargo. The woods beside the road
hold six groups of bones. Silver ferns, lilac and honey-coloured flowers
grow in pockets along the night trails in Hearth and Moonfall.

In the current source build, six people appear when play begins.
From viewpoint **2**, look for Rowan and Bram at the paddock rail.
Approach to hear Rowan ask about his missing ewe. Bram replies with a gesture.
Ellis carries a wooden chest along the verge and stops for passing
travelers. Brother Abel sits in a front pew at Vespers. Two sentries
watch the road from the east tower. These are ambient encounters.
Choose **Shepherd's Lane** for Rowan's interactive conversation.
See the [resident sources and import steps](ArtSource/Hearth/Residents/README.md).

The saved level uses 3.78 lux of base moonlight and sky intensity 3.52.
At Vespers the two shafts enter through the right-hand lancets parallel
to the moon. The altar and votive stand hold cold wax and blackened
wicks. The brass ring on the carved oak cross catches light from the east window.
Both pasture meshes have local night materials.
Their root planes follow the terrain across each clump. Grass that streams
in near the player uses the same materials and checks the centre and four
edges against the slope. The final bend and gate threshold stay clear.

**Vespers Chapel** stands on the left at the bend beyond the crossroads.
From viewpoint **2**, follow the road for about 30 metres. Look left for
the cross above the empty bellcote and the amber window below the eaves.
The broken paving leads to the steps. A second path joins the high road
on the far side of the bend. The remaining door is already open. Walk
between the pews to the star in the floor and the raised altar. Look up
through the damaged roof on the right to see where the ivy came in.

Use **1–4** (D-pad up, right, down, left) to jump to the village overlook,
crossroads, ascent and gate. Open `Content/Hearth/Hearth.umap` to edit the
level. The editable building sources are `ArtSource/Hearth/Cottage.blend`
(including the fence), `TallCroft.blend`, `Roofworks.blend` and `Blackspire.blend`.
The 12 plots use different combinations of storeys, roof work and yard props.
Edit the wall, tower and street lamps in `Watch/HearthWatch.blend`.
The carter's load, bones and worn paving are in `Roadside/Roadside.blend`
and `Setts/Setts.blend`. See the [anatomy credits](ArtSource/Hearth/Roadside/SOURCES.md)
and [Poly Haven prop credits](ArtSource/Hearth/Supplies/SOURCES.md).
The level already includes these changes. To reinstall the groups in an
older Hearth map with Vespers, run [hearth_village.py](Tools/hearth_village.py)
in the editor with Hearth open. It reimports the furniture, replaces
its tagged groups, clears small plants under finds and saves the level.
The installer also runs [hearth_finishes.py](Tools/hearth_finishes.py).
Run that file alone to enable Nanite on the window and metal finishes
and instancing on five masonry finishes without changing the level.
The six road meshes keep their full triangle count in ray-traced shadows.
After reimporting the paving, run [hearth_setts.py](Tools/hearth_setts.py)
to restore those mesh settings without moving the stones.
Keep a copy of any hand edits to those groups before rerunning it.
The survey in `Tools/hearth_survey.py` feeds the initial Unreal import in
`Tools/hearth.py`. Run `Tools/hearth_weather.py` in the editor after that
initial import to replace the original grass strip and add the mist banks.
This rebuilds the planting and mist folders it owns. Then run
`Tools/blackspire.py` in the editor to install the Nanite fortress, gate
lighting and hillside woods. Run `Tools/hearth_veil.py` to install the
inner groves, switchback ground cover and moving smoke. Finally, with
Hearth open, run `Tools/hearth_ridges.py` for the outer woods and the
roadside planting in `Tools/hearth_verge.py`. This last pass replaces
its tagged groups, assigns the local oak leaf material and saves the level.
No Python is needed at runtime.

#### Apply the Hearth changes and check one route

The map and both materials are included in the project. Use a separate
local review branch with Git LFS files present. Close Unreal and Fellwater.
To check the saved assets with an up-to-date editor build, append
`-ReviewOnly` to the command below. To rebuild and reapply the fit, start
with clean packages and run the following in PowerShell from the project root.

```powershell
.\Tools\ReviewHearth.ps1 -Engine 'E:\UE5\UE_5.9\Engine'
```

The [review script](Tools/ReviewHearth.ps1) backs up the existing Hearth
map and night grass packages, builds **FellwaterEditor Win64 Development**
once and runs [hearth_ground.py](Tools/hearth_ground.py) in the
[full editor](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python).
It checks the distant turf expression on the assigned material, seats
existing outdoor plants on the terrain, and sets separate night materials
for both pasture meshes. It leaves the chapel paving, raised chancel,
castle dressing and shared daylight materials alone.
This pass needs no Blender export, planting rebuild or cache cleanup.

After the editor closes, one 1600 × 900 game opens at the title.
`-HearthGrassReview` selects **Free Exploration** → **Hearth Vale**,
visits the slope, walks on the ascent, inspects the gate and returns
to the crossroads for the body check. It exits automatically. This route
skips the separate leaf fall and back-buffer sampling pass. A warm-up
timeout fails the check even if the game proceeds to the next view.
The UE 5.9 editor on the test machine also logged a block of 16
`LogAutomationTest: Error: Condition failed` messages at startup, before
the map script ran. The checker reports this known frame-zero block as a
warning and retains the original log. Game log errors still fail the run.

Open the timestamped directory under `Saved/HearthReview`. It contains
the logs, previous captures and twelve new views on a successful run.

* Compare `GrassLane`, `GrassMoon` and `GrassWoodland` for bright tree
  crowns and readable silhouettes. Inspect roots in `GrassSlope`.
* Follow the ground from `HearthAscent` to `HearthGate`. Look for a bare
  band as the pasture thins in `BlackspireVale`, `HearthCastleSlope`
  and `HearthFarRidge`. Inspect moss, joints and cracks in
  `BlackspireStone` and `BlackspireBreach`.
* Check `WightCorpse` against the two logged contacts. The body must land
  first, stay in view and move at most 15 cm with at most 6 cm of lift.
  The tree traces check that the edge passes a branch and stops at bark.
  They do not measure how much foliage falls.

The log checks cannot judge the artwork. After visual approval, review
`git status` and keep `Content/Hearth/Hearth.umap` together with
`MI_NightGrass_A.uasset` and `MI_NightGrass_B.uasset` in the same folder.
The script leaves the files uncommitted. When resuming with `-ReviewOnly`,
the game log and pictures go into a new timestamped directory.

#### Editing the existing landscape

To refresh just **Outer heath**, call `hearth_ridges.fill_clearings()`
in the Unreal Python console with `Tools` on the import path, then save
Hearth. The tool measures existing trunks, fills between stands, and
checks the result every 3 m. It reserves the village, the road and the
castle courts. The log reports how many forest samples lie farther
than 8 m from a trunk. This measures spacing, not visible leaf coverage.
The placement rules draw on the artist-directed approach described in
[Horizon Zero Dawn](https://www.guerrilla-games.com/read/gpu-based-procedural-placement-in-horizon-zero-dawn)
and [Far Cry 5](https://www.gdcvault.com/play/1025215/Procedural-World-Generation-of-Far).
Fellwater stores the resulting instances in the editable level.

Use `Tools/keep_blender.py` on the edited **Blackspire.blend** without
`--new` to export the fortress. That flag rebuilds the original structure
and omits the sculpted damage. With Hearth open and the legacy FBX
importer enabled, call `blackspire.restore_keep()`, then save the map.
This reimports the mesh and replaces the **Blackspire wall growth** group.

The village chapel is part of `Hearth.umap`. In the Outliner, expand
`Vespers` to edit the building, planting, light, air and ground details.
Its eight FBX sections share the west threshold as their origin.
Edit [Vespers.blend](ArtSource/Hearth/Vespers.blend) in Blender 5.3 and
run `Tools/vespers_blender.py` without arguments to export the collections.
Reimport the changed meshes in Unreal. The masonry, furniture and paving
tools use centimetres. [The site survey](Tools/vespers_site.py) uses metres.
For an older Hearth level without the chapel, run `Tools/vespers.py` in
the editor after the village weather and planting passes. Inspect and save
the level. The installer stops if it finds an existing chapel.

For a scale and collision check, launch the Development Editor executable
with the project path followed by
`/Game/Hearth/Hearth -game -windowed -ResX=2560 -ResY=1440 -ForceRes -VespersReview`.
This starts on the road, walks the knight to the altar and exits. The log
records capsule dimensions, arch clearance and airborne frames. The six
`Vespers*.png` views in `Saved/Screenshots` include the approach, doorway,
nave and altar. The playable door opening is 2.10 m wide and approximately
3.65 m high at its apex. The cross rises 13.03 m above the threshold.
A pawn-only slope follows the six step edges. With the updated trail, the
1600 × 900 Development walk from the road to the altar completed in
13.50 seconds with no airborne frames. All six camera stops were grounded.

Twelve overlapping banks of blue-black smoke roll around the towers
and spill down the approach. The material samples Unreal's built-in
`T_VolumeNoiseShape128` at two scales and takes smaller steps along
the moonlit edges. Wind shears the upper banks into wisps above the gate.
The thickest smoke stays below the towers.
**Thickness** (0.014) and **Speed** (1.0) in `M_BlackspireVeil` control
the overall density and motion. The smoke stops at visible surfaces
and has no collision. Young oaks and mossy rocks fill the inner bends.
The distant ground material shades the existing turf between bends
without adding a separate green tint to the valley.

Hearth Vale has 42,058 instanced oaks and spruces. Mixed stands fill
the gaps between ridge woods, with a lower canopy near the road and
the first cottages.
Their crowns have no distance cutoff. From the last cottages to the gate,
low ferns and thorns grow close to the track, with taller saplings set
back from the walking line. Low greenery bends while mature trunks block movement.
Wind moves the nearby grass and crowns. Beyond the detailed grass draw
distance (157 m before scalability adjustments), the hillside material
carries broader moving patches of colour. Shrubs and trees remain separate
meshes. In play, 35 local mist banks drift and vary in density. The level
uses a neutral mip bias and a wider temporal AA filter to reduce shimmer.
Leaving Hearth Vale restores the previous filter settings.
At entry the loading canvas stays up for the first two live views, then
two unobstructed views precede frame generation. This addresses the first
view with missing cottages. Intermittent flicker in play remains under review.

The cottage mesh keeps the full window frames at close range. Below a
screen size of 0.24 the second mesh LOD omits the thin internal bars.
`M_Wick` lowers the brightness of distant glass, particularly at grazing
angles. The spruce at the last bend stands clear of the lit gable.
`M_OakCanopy` keeps the original leaf shading within 80 m. From 80 to
205 m, a second distance ramp softens the moonlit oak crowns where the
outer woods lack self-shadow. The far colour multiplier is 0.26, light
transmission falls from 43% to 12%, specular from 0.23 to 0.055 and
roughness rises from 0.76 to 0.93. The leaf mask, normal map, wind and
tree placement are unchanged. Run [hearth_canopy.py](Tools/hearth_canopy.py)
in Unreal to upgrade an older Hearth material without saving the level.

Both spruce varieties use Hearth-specific materials for the needles and
their final impostor LOD. They share the oak transition from 80 to 205 m.
The distant spruce materials retain 43% of the original base colour, 16%
of the transmitted colour and 35% of the specular response. The daylight
forest still uses the original materials. To restore missing spruce
overrides after rebuilding the stands, run
[hearth_needles.py](Tools/hearth_needles.py) with Hearth open in Unreal.
It saves the level when it assigns materials.

The old road and church fills remain disabled in the
Outliner. The moon lights the mist. The windows and street lamps add local
light without creating bright discs in the fog. To update the mist above
the bellcote, run `vespers_surfaces.canopy_mist(refresh=True)` in Unreal
Python with `Tools` on the import path.

The village uses Chapel stone and timber. Blackspire adds cut stonework,
iron scrolls and layered pointed arches. Its two stone finishes combine
a generated ashlar colour map with the Chapel rock scans. Chipped joints
use shading derived from the colour map alongside individual bevelled
blocks at the gate. See [stone source and prompt](ArtSource/Hearth/Ashlar.md).
The two damaged buttresses have split stone faces and fallen blocks.
Broken battlements interrupt the skyline. Moss follows the damp stone
and ivy trails from the ledges. Ferns, thorn bushes, broken branches and mossy outcrops
line the approach and continue around the flanks. Edit the **Blackspire banks**
and **Blackspire debris** groups in Hearth. Running `Tools/blackspire_banks.py`
in Unreal replaces both groups and refreshes the stone and pasture materials.
The distant turf pattern covers the valley beyond the road, and the ridge
shrubs fade between 510 and 650 m before scalability adjustments.
Beyond the dense pasture, a moving layer of short grass follows the camera
on walkable terrain. View distance changes the mesh LOD transition distances.
Tree density stays at full strength across presets.
Terrain, rocks and foliage use the project's existing enhanced surfaces.
The local lunar map uses Real-ESRGAN x4plus on Moonfall's 2K LROC source.
The forest panorama retains its original 8192 × 4096 pixels.

### Blackspire Hall

Approach the seam between the castle doors and hold **W** or push the
left stick forward. Both hands press against the oak. With full pressure
the latch releases after 0.55 seconds and the push ends at 2.8 seconds.
The leaves stop at 31.5 degrees each, leaving room for the knight to pass.
Release forward during the push to stop the doors. Press forward again to
continue. The hall and hillside share the same Hearth Vale map.
**Free Exploration → Blackspire Hall** starts in the same hall. The hall is 72 m long and 32 m wide. Follow
the torn carpet beneath the chandeliers or take either aisle. Both stairways
to the upper gallery have collapsed.

The old king sits beneath the east window. Look at the lever to the left
of the throne. Press **E / Y** when **Pull Lever** appears. The handle
turns on its own while you remain free to move and look around. The rail
rises and the stone seal splits in two. Return to the centre of the hall.
Enter the spiral from the throne side, to your left as you face the doors.
Sixty steps lead down
8.4 m. Listen for the shorter echo near the timber supports. Follow the
spent torches and bones to the ring. Stand within three metres and look
at it until **Awaken Portal** appears. Press **E / Y** once to light the
ring. Its 24 runes ignite in sequence. Wind and snow come through the
opening as it stabilises over 3.6 seconds. Walk through the opening to
reach Stillreach. Standing still leaves you in the
crypt. If already pressed against the stone, step back and approach again.

The braziers are cold. Moonlight enters through the broken roof and real
apertures behind the throne. Upper windows outside the accessible rooms
remain decorative. Your eyes adjust as you descend the spiral. Hold
**Q / LB** to bring out details in the stonework and side passages.

Open [GreatHall.blend](ArtSource/Blackspire/GreatHall.blend) in Blender 5.3.
The collections hold linked placements of each master. Run
[hall_blender.py](Tools/hall_blender.py) on the saved file to export the
masters, then reimport the changed FBXs in Unreal. Edit actor placements,
lights and growth in `Content/Hearth/Hearth.umap` for gameplay.
`Content/Blackspire/GreatHall.umap` remains the standalone authoring scene. The
[initial import](Tools/blackspire_hall.py) requires an unused level path
and the legacy FBX importer. The king and ossuary reuse the project's
[CC0 anatomical meshes](ArtSource/Hearth/Roadside/SOURCES.md).

For a Development walkthrough, launch the editor target with
`/Game/Hearth/Hearth?Story -game -windowed -ResX=2560 -ResY=1440 -ForceRes -GreatHallReview`.
The route starts at the gate checkpoint. Inspect the frames under
`Saved/Screenshots/GreatHall` and the log entries for `GreatHallReview`
and `Blackspire audio`. Add `-GateAndCrypt -GripRun=GateCrypt` for a shorter
check of the gate, including a pause during the push, and the descent
with and without fire. It saves six views under `Saved/Screenshots/GateCrypt`
and exits in the passage. To inspect only the descent, start on
`/Game/Hearth/Hearth?Story?InsideKeep` with `-game -GreatHallReview
-GateAndCrypt -GripRun=CryptDescent`. This starts the check at the lever.
For the full route add `-StillreachWalk` to inspect the strand after
walking through the portal. To check only the lever, start at
`/Game/Blackspire/GreatHall?Story` with `-game -GreatHallReview -LeverOnly`.
This check waits for the prompt and records the handle at rest, in motion
and at its stop before exiting when the passage opens.

For the combined Development check, run the editor target with the project
file followed by these arguments on one line.

```text
/Game/Blackwater/GreenForest?Story -game -windowed -ResX=2560 -ResY=1440 -ForceRes -RouteReview -GreatHallReview -SwordReview -WindupReview -MixedReview -ChainReview -StillreachWalk -GripRun=Route35
```

This uses checkpoints for the drive, woodland, Moonfall, combat and
village. The knight walks from the castle gate down to the portal.
Compare the named frames in `Saved/Screenshots/Route35` with
`Saved/Logs/Route35.csv`. The shorter `-RouteFixes` variant skips the
pedal and Moonfall checks. Give a follow-up a distinct `-GripRun` name.

### Stillreach

Choose **Free Exploration → Stillreach** to start on the storm plain.
The portal below Blackspire leads to the same shore. At the strand,
the knight faces two rock spires about 2.5 km away. A 665 m figure drifts
between them. Every 24 seconds the Watcher draws its hands together.
A black hole forms between the palms, gathers orbiting fragments and
collapses in a flash. Wade through the shallow braid and follow the falling ground
towards the cleft. The sword starts sheathed. This is an exploration map
with no onward story trigger.

Two layers of volumetric clouds move at different speeds above the basin.
The low sun lights the clouds and casts their shadows across the shore.
Beyond the water the ground rises in staggered ridges. Broken rock shelves
reach the crest of the eastern headland and leave a passage between the
spires. The ground blends from gravel at the ford to bands of exposed
stone on the distant slopes as you move through the valley.
Height fog covers the valley and 24 drifting banks follow the low ground.
**Effects** controls cloud sampling, the fog grid and the Watcher's ash.
**View distance** controls the sedge, gravel and loose scree. The two spires
and the Watcher stay visible on all four presets. The ledges, ford and
strand use Quixel scans from the project's Medieval Village sample.

Open [Stillreach](Content/Stillreach/Stillreach.umap) in UE 5.9 and press
Play, or build FellwaterEditor and start it directly from the project root.

```powershell
& 'E:\UE5\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\Fellwater.uproject" /Game/Stillreach/Stillreach -game -windowed -ResX=2560 -ResY=1440 -ForceRes
```

| Development key | View |
| --- | --- |
| 1 | Strand, the arrival view |
| 2 | Shallows, just above the ford |
| 3 | Wash, on the eastern bank |
| 4 | Cleft, beneath the Watcher |

For a Development check of the menu entry, launch the default title map
with `-StillreachMenuReview`. It selects the location using simulated
controller input and captures the preview and arrival in
`Saved/Screenshots/Stillreach`.

Add `-StillreachWalk` to the direct map command to capture the arrival and three short movement
samples. The check exits after writing to `Saved/Screenshots/Stillreach`.
The level uses the game's Single Layer Water and footstep ripples,
wind-driven sedges, Nanite spires, low fog banks and a moving storm deck.
Use `-StillreachDrift` separately to capture the gesture and its collapse
from the strand and the eastern bank. Use `-StillreachStone` to inspect
the transition from the spire surfaces to the scanned ledges at two distances.
The shared lens diffusion material lives in `Content/Dale`.

To inspect the sky and compare graphics settings in Development, replace
the map argument with `/Game/Stillreach/Stillreach?quiet?AuditScene=8`
and append `-GraphicsAudit -AuditEnd=8 -StillreachEffects -NoSaveConfig`.
The check captures six views under the current profile, including two
upward views six seconds apart. It then slows world time for a fixed-camera
comparison of individual settings and presets, restoring normal time for
the motion blur pan. Read `Saved/StillreachEffects.csv` for view settings,
render sizes and short frame samples. The `StillreachFX` log compares
pixels in memory against the reference and a repeat of the reference
estimates the noise floor. Add `-SkyOnly` to skip the comparisons.

See the [editable Blender scene and source notes](ArtSource/Stillreach/README.md)
for the hand-defined cross sections, illustration credits, texture provenance
and reimport instructions. The initial [level installer](Tools/stillreach.py)
requires an unused map path. Edit the saved map for subsequent changes.

### Ground detail and night skies

The three routes use different lighting and surface finishes. In Fellwater,
low sunlight passes through the trees above the stream. Mist follows the
water and the gap between the slopes. At Moonfall, silver light picks out
wet roots, mossy rocks and the chapel steps. In Hearth, warm light spills
from the windows onto the verges. Ivy hangs from five cottage roofs.
The locations share a frame limit, editable from the pause menu.

Walk along the stream bank or look down at the edges of either night path.
Loose shale gives way to damp soil and patches of low greenery. Small stones,
grass and herbs break up the silhouette along the tracks. Fallen leaves,
grit and patches of loam are projected onto the ground. These projections
have no collision. The terrain and solid props determine the footing.

At Moonfall and Hearth, cloud banks drift across the zenith. The night
material samples a volume texture at three scales. The moon disc follows
the direction of the shadow-casting light. Clouds obscure stars and a
few stars vary in brightness.
Look up over the chapel or village about 16 seconds after entering the map.
Meteors flare briefly and leave thin, fading trails. A fainter second meteor
sometimes follows a few seconds later. The lunar surface turns
slightly inside the disc. Its glow and the directional light brighten and
dim together. The valley keeps its daylight and story storm.

### Story mode

The road fades into view from the left seat of a 1970s sedan. Follow
the right lane through fog for about 90 seconds. The car cruises at
38.5 km/h, slows to 22.3 km/h at the stag, then gently picks up speed
before pulling onto the shoulder at the forest. Steer within
the lane and look around the cabin. Braking during the approach slows
the car sooner and may extend the trip by a few seconds. After the car
stops, use the ignition prompt to switch off the engine and get out.
After the driver releases the key, the screen briefly fades to black.
You hear the door shut and regain control next to the parked car.

Look down to see the driver's jacket and legs or turn over the right
shoulder to inspect the stitched rear bench, seat belts and door panels.
The same traveler rig carries the jacket, jeans and boots outside. Turn
while standing still to shift weight and step around in either direction.
Outside the car, each boot rolls from heel to toe. Short steps lift clear
of the ground and the stance widens when you step sideways. Walking at
full stick covers 80 cm per step forward and 51 cm sideways.
The flashlight clip follows the jacket hem until the hand lifts it.
Aiming the beam at a nearby surface returns light to the cuff. The
reflection fades as you turn back towards the open trail.
When jumping on foot, the traveler and the knight with the sword sheathed
tuck a knee on the way up and extend a foot before touching down.
Mirrors follow the eye while moving and refresh the reflected foliage
less often when stationary. Their distance budget applies only to the
reflected view.

A deer crossing sign precedes a brief view of a dead stag on the
shoulder. The driver glances over as the engine sound recedes. Steering
remains live. The drive, exit and forest path all take place in one map.
You can walk around the parked car before heading into the wood. Tap
**E** or **Y** to draw the flashlight from your belt. Once the hand
settles, tap the same button to switch the beam off or back on. Hold it
for 0.45 seconds to put the flashlight away, even if it is already off.
Opening the menu cancels an unfinished press. Movement and look hints
appear only on foot and follow the current keyboard, mouse or controller.
The path darkens as the crows take flight. Walk past the fallen fir and
climb the last bend. Switch on the flashlight at the crest. Once the
first twig snaps, the story takes over the light and the action button
becomes available for the cube. Listen for
footfalls in the brush. Look around to find their source. A silhouette
slowly emerges, approaches on all fours and pauses before offering a
cube. Press **E** or **Y** once when **Take the cube** appears. The cube
stays level on the Hollow's palm as the traveller closes a thumb and
fingers around the edges. After a brief pause the traveller lifts the
cube and turns it towards the face. The crossing to Fellwater Valley
continues automatically.

After the four-second awakening, look down at your armour, walk the wall
or run through the meadow. The first 45 seconds of free control are calm.
Once you are nine metres from the waking spot, facing the stream or
approaching the strike site brings the first gust and darkening clouds.
After 60 seconds the change begins wherever you are. The wind rises,
the birds fall quiet, and rain precedes the strike by the stream.
Lightning follows ten seconds after the weather starts changing.
Follow the smoke at the stream. Walk down the lip of the crater and take the black mirror cube.
The knight reaches over the 10 cm cube, closes his left thumb against
the near face and curls his fingers over the far edge. He turns his
wrist palm up as he stands. The glove and cube sway together until release.
Blue light runs up the bevels as the cube lifts. A few stars rise from the
glove and fade as the cube settles into a hover. The open hand continues to
move with the knight's breathing. Rotate the bright star toward the camera
and keep it facing you for one second to activate it. The cube holds its
size and position while the view moves towards the star. The face fills
the view before the fade. The returning cube uses the same movement.
After crossing to Moonfall, take the sword beside the door. Approach the
unlit torch behind the building. Its first spell prompt unlocks fire
for the rest of the journey. Ignite the torch with a charged fireball. The knight turns his
left wrist over the wick and lets the flame catch. As he draws his hand
back, the palm turns up and the thumb relaxes toward the index finger.
Return to the door. Walk against either side to push it. With his sword
sheathed, the knight braces a single palm against the wood. The lift follows
the plank orientation, including when he looks past the jamb. The door swings to the right as you
enter. Push from the other side to reverse it. You can stop, back away
or change direction. Pushing near the free edge gives more leverage.
The camera stays under player control at the door. A recessed lining seals
the gaps between the door, frame and arched head. The wight stays silent
until the encounter starts inside. Two shafts of moonlight pick out dust
and stone in the nave, using the project's ray-traced shadow settings.
Both the sword and the lit torch are required. Enter the back room to trigger
the scripted encounter. When control returns, walk back out through
the door. Turn the returning cube until its star faces you. Explore
Hearth Vale at night and follow the road uphill. Walk into the gates of
Blackspire anywhere along either wooden leaf and keep pressing forward with both hands
planted. Once braced, turning the head moves the eyes around the neck
while both hands follow the gates. Releasing forward
before the bar lifts lets the doors settle back. Walk between the open
leaves into [Blackspire Hall](#blackspire-hall), pull the lever and
descend to the portal. Crossing takes you to Stillreach.
Return to the title via the pause menu. Restarting Story takes you back
to the highway.

| Story action | Keyboard / mouse | Xbox Series |
| --- | --- | --- |
| Move and look around on foot | WASD and mouse | Left and right sticks |
| Draw the flashlight or toggle the beam | Tap E | Tap Y |
| Return the flashlight to the belt | Hold E | Hold Y |
| Accept the cube | E | Y |
| Pick up or light the torch | E | Y |
| Rotate the cube | Move mouse | Right stick |
| Charge the flame | Hold Q | Hold LB |
| Try a cottage door, push the chapel door or open the story gates | Walk against the wood with WASD | Walk against the wood with the left stick |
| Pull the lever or awaken the portal | E | Y |
| Cross the active portal | Walk forward | Left stick forward |
| Pause / resume | Esc or Tab | Menu or View |
| Return from END OF DEMO | Enter or click | A |

#### Driving prompts

| When | Action | Keyboard / mouse | Xbox Series |
| --- | --- | --- | --- |
| Driving | Steer within the lane | A / D | Left stick |
| In the car | Look around | Mouse | Right stick |
| Approaching the shoulder | Brake | S | Left trigger |
| Parked | Switch off the engine and get out | E | Y |

The lower HUD shows only the controls for the current phase. It switches
between keyboard and controller after deliberate input. Small stick
movements inside the dead zone leave the current icons in place.

#### On foot

Turning in place alternates planted boots and short steps, with surface sounds.
The knight samples the ground under the heel, midfoot and ball of each
foot. Grass bends under the sole. Road decals no longer project onto
the armour. Small decorative stones without collision can still clip a boot.
With the sword sheathed, the right hand swings wider on the way back
to clear the thigh plate. The left hangs outside the scabbard.
Xbox feedback uses the two main XInput motor channels for landings, thunder,
the cube, steel, fire, the latch and impacts. No trigger motors are required.
The camera uses a soft vignette, highlight bloom and fine grain weighted
toward shadows. Storm effects and story props are created at runtime.
Lightning switches the stream to a second terrain and water mesh with a
scoured bed, displaced banks and matching collision. The original valley
remains available in free exploration. The return stroke follows the first
flash at 0.17 s. Light fades from the bank into the cube's reflection.
Rain and footsteps use the lower pool level inside the rim. The shelf
under the cube stays dry. Drops already falling over the impact area
check the new bed while rain elsewhere continues uninterrupted.

At each wake-up the knight rolls onto one
shoulder, pauses and rises. The two recoveries have different timing.
A short blink keeps the hands out of view. The sword pickup seats the right
hand first, then brings the left hand to the same grip during the lift.
Each finger closes in sequence. Both wrists follow the hilt as it moves.
Breathing shifts the grip and the raised casting hand. During a door push
the fingertips brace against the moving plank as the elbow settles.
The knight turns along the porch before stowing the sword. A clearance
plane keeps the blade outside the facade throughout the pickup.
The final attack starts during the wight’s approach. Storm and latch sounds reuse project recordings.

### Moonfall Chapel (free exploration)

Follow the winding path through the oaks, climb the stone threshold and
walk through both arches into the nave. The trail is empty on arrival.
The sword starts in its scabbard and the aim dot stays hidden until you
draw, raise your casting hand or summon an opponent. The opening view
uses a 64° vertical field of view to preserve the hill and moon on
widescreen displays. The woods on either side and the chapel interior
extend beyond the supplied portrait view. Fifteen local fog volumes drift
along the hillside and under the trees.
The night soundscape uses wind and nearby foliage, with footsteps changing
between grass, shale and the chapel floor.

### Duel Arena (development)

Choose **Duel Arena** on the title screen for a one-on-one fight in the
Court of Eight. This is a separate map (`Content/Duel/Duel.umap`) in the
source build. It has its own entry outside Free Exploration and does not
advance the story. The earlier Windows playtest does not include the arena.

**Longsword trial** is an optional, steel-only bout. Press **F7** or
**D-pad Up** in the arena to restart in the other style. Rematch and
Restart Duel keep the current style. A fresh visit from the title starts
in the original style. Both styles use the same directional attacks and
timed parry. Quickstep and charging are specific to the trial.

Choose a direction when pressing LMB / RT for a quick attack or RMB / RB
for a heavy attack. The left stick uses the same directions as WASD.
Left (A) starts at the left shoulder, right (D) at the right shoulder,
forward (W) thrusts, and back (S) cuts down from above. The stronger
axis wins on diagonals, with a tie going to the side. Each queued input
keeps its original direction. Release movement for the usual combo.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Quickstep in the movement direction, or back at rest | Left Alt | D-pad Down |
| Parry an incoming cut | Tap F just before contact | Tap LT just before contact |
| Counter within 0.48 s of a clash | LMB | RT |
| Charge the opening overhead cut | Hold RMB, release on gold | Hold RB, release on gold |
| Queue a follow-up while the sword drops | LMB | RT |

As the rival swings within reach, his swing slows by up to 32%. The
player and camera keep their usual speed. Face the attacker and tap
once for a 0.36 s parry. The incoming sword must meet your blade or
cross the short guard zone in front of your torso while the sword rises.
The guard uses a fixed blade angle. It can currently intercept with the
flat, and assisted contact can register before the visible blades meet.
One tap stops one swing. Release before trying again. A successful
parry costs 9 stamina and opens a 0.48 s counter with a short downward
cut. The counter takes priority over direction on a light press.

The trial lowers the point at rest. The knight coils his torso and folds
his elbows to bring both hands back to the shoulder. The blade leaves
the first-person view at full wind-up. Watch the target as the hands
drive forward. The quick opener takes 1.35 s to return to rest
on a miss. The uncharged overhead takes 2.06 s. A queued attack starts
from the follow-through and keeps its own wind-up. The third light cut
stops its lift near the temple. The heavy overhead draws both hands
farther back with a larger turn of the shoulders. The heavy thrust also
pulls back farther than the light thrust. Each forearm follows its own
grip point as the sword turns onto the opposite edge for the backhand.

The step costs 18 stamina. It moves the capsule and grants no immunity.
A tap still makes a normal heavy cut. Holding through the lift with 40
stamina available spends 11 more than the usual 29. The sword releases
automatically if held too long. A charged hit on the raised blade breaks
guard without dealing health damage. The knight can still be hit around
the guard. The trial keeps the sword drawn and ends at zero health, with
no spells, fire, sheathing or paired executions.

The player retains the Fellwater armour, sword, gloves, camera, footwork
solver and two-handed grip. The trial, directional cuts and arena counter
share a motion table for the stance, guard, four steps, slice and
return, descending and heavy
chops, thrust and counter. The rival keeps his own attacks. For a short
Development check use `/Game/Duel/Duel?KitDuel -game -windowed -ResX=2560
-ResY=1440 -ForceRes -DuelReview -GripRun=KitTrial -log=KitTrial.log`.
The CSV action indices 0–5 correspond to Slice, Return, Drop, Chop, Thrust
and Counter in this mode. The check records up to six frames in one bout,
including steep views down and up. Inspect `KitReview: held` and
`Duel: blade contact` in the matching log for expiry and press timing.
Add `-KitArms` with a distinct run name for side and first-person shots
of the loaded Chop and Slice in the same bout. With `-KitArms -KitLinks`
the two side views cover the counter and backhand. Use `-KitArms -KitEdges`
instead to queue three light inputs followed by two heavy inputs. Compare
the two overhead lifts in profile and the return in first person.
For the default arena use `/Game/Duel/Duel?quiet -game -windowed -ResX=2560
-ResY=1440 -ForceRes -DuelReview -WardReview -GripRun=Ward -log=Ward.log`.
Inspect the held input after expiry, the two taps and the short counter.
The log distinguishes direct contact from an assisted front guard.
The remaining inputs pick left, right, forward and back in sequence.
`KitReview` logs the edge angle at actual cutting contacts. In the CSV,
`edge_deg` measures the moving blade in the active window (0° edge-on,
90° flat, −1 when unmeasured). The last seven CSV fields
give the grip and tip in centimetres from the eyes in the player's yaw
frame and the torso turn in degrees. A straight elbow reads zero. Compare
the loaded and contact poses, allowing the blade to leave the frame.
The trial still has first-person visibility issues. Looking steeply up can
bring the bracers across the grip. The lower glove can leave the frame
when looking down. On the rising backhand the near bracer can briefly
cover the other glove and the rival's chest. Inspect the supporting
wrist as the first cut changes direction.

The default bout uses these controls.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Toggle target lock during a fight | Middle mouse | Press right stick |
| Quick cut or heavy cut | Left or right click | RT or RB |
| Kindle a drawn blade | C | B |
| Parry, then counter at the clash | Tap F, then left click | Tap LT, then RT |
| Finish a staggered knight at close range | E | Y |
| Rematch after the result appears | Enter | A |

Your health and armour are at the upper left. The red bar tracks health,
silver shows remaining armour and the shorter green bar tracks stamina.
On the opponent's display the gold line shows balance. An arena lesson
appears briefly when relevant and retires once learned for this session.

Quick cuts cost 15 stamina, heavy cuts 29 and a parry 9. A riposte is
free. Sprinting drains 13 per second. At zero, walk and let the green
bar recover to the first notch before sprinting, guarding or starting
another cut. Stamina recovers more slowly under guard.

The helm, torso, arms and legs wear
separately. Repeated hits open a zone to greater damage. A heavy strike
or riposte can knock an unbalanced knight off his feet. Step in when
he staggers at zero health. Face him from about a metre away to use
**Last Vigil** with bare steel or **Iron Verdict** with a burning blade.
Use **Restart Duel** in the pause menu to reset both fighters mid-bout.

Heat travels from guard to point. The cutting edges glow more brightly
than the fuller, with small tongues of flame following the blade.
The enchantment lasts up to 12 seconds and needs six seconds to recharge.
Drawing magic into the left hand or sheathing the sword puts the flame
out. The cooling metal can still glow for 0.72 s after the fire damage
stops. Landing a cut refreshes a short burn. The cut on a plate follows
the struck joint or helmet and cools over 2.4 seconds. Edit the blade
and contact materials in `Tools/duel_steel.py` and `Tools/duel_scorch.py`.
Lock and fire also work in free encounters. Losing sight of an opponent
for half a second or moving beyond 22.5 metres releases the lock.

The rival uses the player's plate, helmet, grips, longsword and Blender
cuts. Edit the two finishing actions in `ArtSource/Knight/Duel.blend`
and export them with `Tools/duel_actions.py` to `DuelActions.inl`.
The knight's 17 Chaos bodies follow the fighting pose under active
control. Between strikes the rival lowers the guard toward his belt.
Both hands share a grip limited by the reach of the shorter arm in
each pose. Steps and turns transfer weight between planted boots.
Knockdowns and death release the pose drives. Joint limits and damping
remain active. A surviving knight gathers his legs and rises from
a crouch at the position where his pelvis came to rest. The head
and sword hand can separate during the paired finishes. Plate wear
leaves marks and reduces protection. The plates stay on the harness.
The player's armour uses one shared durability value. The player retains
the first-person defeat camera. In Iron Verdict the near vambrace can
briefly hide the cut to the sword hand.

For a real-time Development check, open `/Game/Duel/Duel` with
`-game -DuelReview -GripRun=Mirror -log=Mirror.log`. The first bout
tests a guard, counter and bare steel. The second includes sheathing
and drawing the sword, magic and a burning finish. The third checks a
wight's fall and recovery. Add `-KnightOnly` to stop after the knight bouts.
Match `DuelFilm` in the log with `Saved/Screenshots/Mirror` and the
`film` column in `Saved/Logs/Mirror.csv`. The review supplies combat
inputs directly and exits on completion or timeout.

For the separate movement and heating check use `-DuelReview -WeightReview`
with a new `-GripRun` and log name. It captures the approach, a change
of direction, impact, recovery and the end of the enchantment. The
`DuelWeight` records give world positions in centimetres for the hips,
chest and ankles, plus facing and blade heat at each captured frame.
`DuelCuff` gives the distance in millimetres from the gauntlet socket
to the wrist bone, the wrist angle in degrees and the elbow drop in
centimetres. Side 0 is the rival's right. Check these against the
silhouette in adjacent frames, especially as the blade crosses the body.

### Encounters and controls

On any free exploration map, open **Encounter** with **Tab** or **View**. The game pauses while you
choose. **Spawn Enemy** places a single wight on clear ground 3.1–5.5 metres
ahead. If the path is blocked, resume and turn toward an open area.
**Respawn Enemy** replaces the current wight. **Remove Enemy** clears the
encounter. Both actions restore player health. A failed placement leaves the
existing encounter intact. Defeat and the starting point shortcut return you to
free exploration. The menu is unavailable during an execution or defeat.

### Image calibration

On the first standalone start with standard sRGB output, **Image calibration**
opens before the title menu. Existing profiles without a calibration record
start with neutral levels. To revisit it, use **Settings → Display → Image
calibration** from the title or pause menu.

1. Adjust **Black level** until the two birds are just visible. Keep the
   steps below them distinct.
2. Adjust **White level** until you can distinguish all five bright bands.
3. Use **Gamma** to match the centre grey to the fixed side patches.
   Check the gradient and choose **Preview** to see the game scene.

Use the sliders or the directional pad. Up and down move between controls,
left and right adjust the selected value. A or Enter selects an action.
B or Escape returns from Preview. **Reset** restores 0, 0 and 2.20 in
the current draft. **Continue** saves only the calibration and completion
flag under `[Fellwater.ImageCalibration]` in `GameUserSettings.ini`.
On later visits **Use settings** stages the levels until you press **Apply**
in Settings. **Back** cancels the current calibration edit. Picture presets
and the main **Reset** keep your saved calibration.

The game adjusts the shadows, highlights and midtones after tone mapping,
before drawing the HUD. The endpoints stay fixed. The neutral curve skips
the extra shader pass. HDR output and custom output gamma paths bypass
the SDR controls. The game does not change desktop or monitor settings.

The Development check below needs a fresh, isolated `Saved/CalibrationReview.ini`.
It exercises first entry, Preview, Reset and Continue, reads the saved file
and reopens the title in the same process. It cancels a second edit in
Display and measures High and Ultra on the same short valley pan.
It exits automatically. The sample values +3, −2 and 2.35 exercise the
controls and are independent of the player's calibration.

```powershell
& 'E:\UE5\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\Fellwater.uproject" /Game/Dale/Fellwater -game -windowed -ResX=2560 -ResY=1440 -ForceRes -CalibrationReview "-GameUserSettingsINI=$PWD\Saved\CalibrationReview.ini" -log=CalibrationReview.log
```

### Picture settings

Select a category on the left, or use Q/E, Page Up/Down or LB/RB.
Use the arrow keys or D-pad to move and adjust. Enter or A activates a row.
**Display** shows refresh rate and output status alongside resolution, window
mode, VSync, frame cap and image calibration. **Graphics** groups the preset
and texture settings under **Quality**, with separate **Lighting & shadows**,
**Upscaling & AA** and **Post-processing** pages. **Gameplay & audio** includes
sprint mode, subtitles and the volume sliders.

Edits follow you between pages. **Apply** or Y saves all categories together
in `GameUserSettings.ini`. On Windows the game writes a sibling file before
replacing the previous profile. Changed display modes and resolutions require
**Keep Changes** within 15 seconds. **Discard**, Esc, right click or B drops
pending edits and restores the mix. **Reset** stages defaults for the next
Apply. See the [graphics audit](GRAPHICS_AUDIT.md) for measurements and limits.

The compact menu fits an inset 1920 × 1080 design surface to the output
viewport. The page and its hit targets scale together. At 1440p the menu
and arena bars are about 12% smaller than before, action prompts 10%
smaller and subtitles 6% smaller. Text uses the final output size even
when the 3D scene renders at a lower resolution.

Low uses two 768 px conventional cascades in the forest with a 42 m
sun-shadow reach. This prevents a bright patch on the first trail bend.
Other maps retain their existing shadow ranges.

In **Upscaling & AA**, switch **Upscaling** off to choose **Off**, **FXAA**,
**TAA**, **TSR** or **SMAA**. Unreal 5.9 includes SMAA.
MSAA requires forward shading and is unavailable in this deferred project.
DLSS and FSR take over anti-aliasing and render scale while active.
Frame generation, Reflex, window settings, VSync, frame limit and audio
stay independent of the picture preset.

Choose a preset and press **Apply**. High targets 60 FPS at 2560 × 1440
on the reference RTX 3080. The short valley sample met this target on
High. The earlier cinematic Ultra preset exceeded the 16.67 ms frame budget.

| Preset | Reconstruction | Sun shadows | Anisotropy | Fog grid (pixel size × depth slices) |
| --- | --- | --- | --- | --- |
| Low | TAA, 70% | 1 cascade up to 768 px | Auto, 4x | 24 × 32 |
| Medium | TAA, 80% | 2 cascades up to 1024 px | Auto, 8x | 20 × 40 |
| High | DLSS Quality or TSR at 75% | 2 cascades up to 1280 px | 16x | 16 × 48 |
| Ultra | DLAA or TSR at 100% | Hardware ray tracing or 3 cascades up to 1536 px | 16x | 12 × 64 |

High uses 10% DLSS sharpness, 25% lens diffusion, Standard bloom at 0.30,
0.04 grain, no chromatic aberration or depth blur, and 0.20 motion blur.
Ultra keeps full-resolution reconstruction, the higher shadow and fog
settings, 10% DLSS sharpness and Standard bloom at 0.30. It uses 0.02
grain and disables lens diffusion, chromatic aberration, depth of field
and motion blur. An exact match for the previous Ultra preset upgrades
automatically. Custom profiles retain their selected effects. Convolution
bloom remains available with a supported platform and kernel. FSR sharpness
starts at zero.

**Anisotropic filtering** offers Auto, Off, 2x, 4x, 8x and 16x. Auto follows
texture quality at 4x, 8x, 16x and 16x. A manual value survives a texture
quality change. Reselecting a full preset restores its own filtering choice.
With shadows enabled, turn **Ray-traced shadows** off to compare **Shadow maps**
and **Virtual shadow maps** on supported hardware. Virtual maps remain
opt-in. The grass that receives tree shadows can have its own casting disabled.
The traveller's flashlight uses shadow maps even when sunlight uses ray
tracing. This keeps the beam from tracing simplified tree and rock meshes.
The moving beam also skips volumetric scattering to avoid trails in the fog.

**Lens diffusion** softens edges independently of bloom. Adjust bloom intensity
from 0 to 1, film grain from 0 to 0.20 and chromatic aberration from 0 to 0.30.
**Cinematic depth of field** offers Off and Far only, with half the distance
blur radius at 100 m. **Motion blur** offers Off or 0.20–0.40. The story can
still add brief optical effects during scripted events.

Low retains ground cover, ambient occlusion, atmospheric clouds and dynamic
shadows. **Off** remains a separate manual shadow setting. You can still
override the render scale (50–100%), anti-aliasing or individual groups.
The menu shows **Custom** when these differ from the selected preset.
Older settings retain manual AA and render scale. The old Epic quality
index is now called Ultra. Older profiles start with Auto filtering, retain
their bloom strength and use the nearest available motion blur level
while preserving Off. Reselect a preset to adopt its full settings.
At a frame cap, a lighter preset may reduce GPU time without increasing FPS.

Before the Ultra lens changes, the calibration review recorded the following windowed 2560 × 1440
output on an RTX 3080 with frame generation and VSync off. The camera
panned for two seconds on each preset. The sample excludes the first
0.25 seconds and screenshot time. These figures describe this view only.

| Preset | Input resolution | Frames | Frame median / p95 (ms) | GPU median / p95 (ms) |
| --- | ---: | ---: | ---: | ---: |
| High, DLSS Quality | 1708 × 961 | 139 | 12.67 / 13.25 | 12.10 / 12.56 |
| Ultra, DLAA | 2560 × 1440 | 88 | 20.16 / 20.73 | 19.53 / 19.98 |

For a separate shadow and anti-aliasing check, use an isolated settings file
and one 2560 × 1440 window. The camera pans over the same view on High,
High with virtual maps and Ultra. Check the resolved upscaler, camera
properties, shadow method, frame and GPU timings in `Saved/Logs/PictureReview.log`
and up to six `Saved/Screenshots/Picture*.png` captures. Loading the saved
options again within this session does not verify a cold restart.

One RTX 3080 Development run at 1600 × 900 used a two-second pan per
mode with frame generation and VSync off. Sampling excluded the first
0.25 seconds and the screenshot. Both map methods used the same 1° sun
with ray-traced shadows off. The virtual maps added 0.35 ms of median
GPU time here. Ultra changes multiple settings at once.

| Mode | Frames | Frame median / p95 (ms) | GPU median / p95 (ms) |
| --- | ---: | ---: | ---: |
| High, DLSS Quality, conventional maps | 177 | 9.79 / 10.77 | 9.22 / 9.82 |
| High with virtual maps, DLSS Quality | 172 | 10.19 / 11.09 | 9.57 / 10.04 |
| Ultra, DLAA, ray-traced shadows | 136 | 12.86 / 13.85 | 12.10 / 12.73 |

```powershell
& 'E:\UE5\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\Fellwater.uproject" /Game/Dale/Fellwater -game -windowed -ResX=2560 -ResY=1440 -ForceRes -EnvironmentReview -PictureReview "-GameUserSettingsINI=$PWD\Saved\PictureReview.ini" -log=PictureReview.log
```

For a Development check on the dark trail, close other game sessions and run
the command below from the project root. Keep the window focused. The check
writes a separate `Saved/NightTrailReview.ini` profile. It compares both sole
patterns and the same flashlight view with inherited ray shadows (`RayControl`),
Ultra and High. It then runs the same path with frame generation off and on
and checks Shift in both sprint modes and L3 in Toggle.

```powershell
& 'E:\UE5\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\Fellwater.uproject" /Game/Blackwater/GreenForest?Story -game -windowed -ResX=2560 -ResY=1440 -ForceRes -NightTrailReview "-GameUserSettingsINI=$PWD\Saved\NightTrailReview.ini" "-abslog=$PWD\Saved\Logs\NightTrailReview.log"
```

For a targeted follow-up, add `-NightTrailDetail` and use `NightTrailDetail.log`.
This measures sidesteps without a screenshot pause, then runs with DLSS
Quality, RT sunlight and FSR 2x and captures the settings menu. See
`Saved/Screenshots/NightTrail` for the frames. The log counts abrupt
one-frame changes across a grid sampled from the final SDR game window.
Local shimmer, sustained brightness shifts and physical display behaviour
can escape this check. GPU readback adds overhead to frame times.

For a separate Development comparison, close the editor and run the following from
the project root in PowerShell. The review applies all four presets in
sequence at the forest entrance, takes a screenshot before each five-second
sample, restores the original video settings and exits without saving edits.
See `Saved/Logs/PresetReview.log` for FPS and p99 frame times and
`Saved/Screenshots/BlackwaterPreset*.png` for the matching views.

```powershell
& 'E:\UE5\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\Fellwater.uproject" /Game/Blackwater/Blackwater -game -windowed -ResX=2560 -ResY=1440 -ForceRes -BlackwaterReview -PresetReview -log=PresetReview.log
```

**Master volume**, **Music**, **Voice**, **Radio**, **Ambience** and
**Sound effects** have separate sliders. **Apply** saves the mix.
**Discard** restores the previous levels. **Apply** also saves subtitles.
Moving the selection with the mouse, keyboard or D-pad makes a short
parchment sound. A small metal clasp clicks on activation, on return
and when you release a volume slider. These sounds follow **Sound effects**
and remain audible while the game is paused.

| Action | Keyboard / mouse | XInput controller |
| --- | --- | --- |
| Pause or open Encounter in free exploration | Tab or Esc | View or Menu |
| Walk and look | WASD and mouse | Left and right sticks |
| Run (Toggle by default, Hold optional) | Left Shift | Left stick click (LS) |
| Jump | Space | A |
| Draw or put away the sword | R | X |
| Raise or lower the casting hand | Tap Q | Tap LB |
| Kindle or strengthen a fireball | Hold Q | Hold LB |
| Throw a lit fireball | Left mouse | RT |
| Regular cut, repeating three-cut sequence | Left mouse | RT |
| Heavy cut, alternating high and rising cuts | Right mouse | RB |
| Hold guard | F | LT |
| Riposte within 0.48 s of a parry | Left mouse | RT |
| Pull the blade out of wood | E or either attack | Y or either attack |
| Execute a staggered wight | E | Y |
| Return to wall or trailhead and clear encounter | 1 | D-pad up |
| Valley — brook, ridge, woodland glade | 2, 3, 4 | D-pad right, down, left |
| Moonfall — porch, nave, copse | 2, 3, 4 | D-pad right, down, left |
| Blackwater — hollow, windfall, ridge | 2, 3, 4 | D-pad right, down, left |

Viewpoint shortcuts and manual enemy spawning are disabled in the story.

On foot, you can explore the lay-by and follow the path into Blackwater
Wood. The highway beyond the bend is part of the drive. If you walk
out of the playable area, the view dims briefly and you return to
recent stable ground. If a branch blocks your view, the game looks
back up to 5.5 m for a clearer place to stand. Without a usable trail,
the game checks nearby ground for firm footing, room to step away and
an open view. A second crossing within five seconds puts you farther
inside the boundary. Release the direction or turn to move away from
the edge. You can still jump down to the shelf below Blackspire.

The same safeguard catches a fall through terrain or a player wedged
between steep faces. It allows a jump to continue as long as you are
moving. For a longer retreat, use **Pause → Unstuck** after
walking on stable ground. The game checks that the capsule fits and
the ground still supports it. Health, equipment and encounter progress
are preserved. Changing viewpoints starts a new path.

## Dialogue and subtitles

The 0.9.0 source includes twelve recorded English lines, two uncaptioned
hurt reactions and timed subtitles. An opponent's damaging hit has a
40% chance of a reaction when the voice is free and the three-second
cooldown has elapsed. The two takes alternate on playback.

At the title or in pause,
open **Settings → Gameplay & audio → Subtitles**. Click the row or an arrow, or use
the D-pad and A. The default is **On**. **Apply** saves
`Subtitles=1` or `Subtitles=0` under `[Fellwater.Menu]`. Speech
continues with subtitles off. Returning from pause shows the current cue.

The gameplay HUD centres up to two lines below combat prompts and raises
them above story prompts. Long translations use successive two-line pages.
An optional name appears in gold. A new line replaces the same actor's
previous take. Between actors, the newest active cue takes precedence.
The earlier recording keeps playing and can regain the screen in a gap.

### Hero and location audio

[The hero's lines](Source/Fellwater/FellLines.cpp) use stable `FellHero`
localization keys and cue times measured from each take. Each story line
plays once per map visit. The game leaves room for the stag between the
second and third lines. Damage alternates between two reactions with a
three-second cooldown and never interrupts an active voice.

| Scene | Audio | Speech triggers |
| --- | --- | --- |
| Drive | Country Radio, a mono source at the dashboard with a narrow band, soft saturation and pitch drift | Dream, DreamsStay, ForestCube, DejaVu and Here at 2.9, 5.9, 22, 39 and 55 seconds |
| Green Forest and Blackwater Wood on foot | Forest ambience, footsteps, breathing and story effects only | No narration during the encounter |
| Fellwater Valley | Starting field | Waking up and looking down at the armour |
| Moonfall | House in the woods under the moon (Shadowfall) | House hint, sword pickup and first conjured fireball |
| Hearth Vale | Night Village | Looking toward Blackspire, then making progress up the road |

**Menu of the Damned** loops at the main title and its submenus.
**Music** and **Master volume** control it. The meadow ambience pauses
at the title. The theme fades out under the loading screen when you start
a game or enter free exploration. Pausing gameplay keeps its own mix.

The ignition key cuts the radio before the driver steps out.
[The score](Source/Fellwater/FellScore.cpp) fades in on entry, dips under
speech and danger cues and fades out before story travel. The five tracks
and fourteen vocal takes were supplied for this project. The original MP3s live under
[ArtSource/Audio/Performance](ArtSource/Audio/Performance) with short
IDs. The game reads the imported Sound Waves in `/Game/Dale/Audio`.
Keep both `Score` and `Dialogue` in the cook via the existing
`/Game/Dale` rule. The source recordings and assets use Git LFS.

To revise these takes, run `python Tools/prepare_fell_audio.py` with
NumPy and FFmpeg available. This prepares 48 kHz PCM16 WAVs in
`Saved/VoiceImport`. The speech chain trims rumble and sibilance, keeps
breaths intact and adds short reflections for each setting. With the
editor and game closed, run the editor Python commandlet on
[import_fell_audio.py](Tools/import_fell_audio.py) to import those WAVs.
Only the five music tracks loop. To update just the title, pass
`--title-only` to the preparation script and `-FellTitleOnly` to the
editor commandlet. The stereo title asset keeps the full 229.992 seconds,
including its natural decay into the next play.

### Adding a recording

1. Supply a short ID, the words and the take. Mono 48 kHz PCM WAV is
   preferred. Other source formats can be converted later. Separate clips
   and long takes with approximate segment times are both fine.
2. Import the WAV as a non-looping Sound Wave in
   `/Game/Dale/Audio/Dialogue` and name it after the ID. Dynamic loads by
   ID require the waves to be cooked. Keep the `/Game/Dale` entry in
   `DirectoriesToAlwaysCook` or explicitly include the dialogue folder if
   that rule changes. Verify the first voice asset in the next packaged
   build. In **Info → Subtitles** enter
   English text and start times in seconds. Keep stable localization keys
   such as `<ID>.01` in the `FellDialogue` namespace. A blank cue ends
   the preceding text early. The last cue ends with the recording.
3. Include [FellDialogue.h](Source/Fellwater/FellDialogue.h) and call
   `World->GetSubsystem<UFellDialogue>()->Play(Actor, {LineId, Speaker, {}})`
   at the story or NPC event. Use an empty `FText` to omit the name.
   Pass a preloaded `USoundWave*` as the third argument to avoid loading
   at the event. To supply explicit timing instead of the asset cues,
   set `FFellLine::Cues` to entries such as
   `{0.3f, 2.1f, NSLOCTEXT("FellDialogue", "Demo.01", "[Birdsong]")}`.
   Times are relative to the start of the file. An end of zero means
   the next cue or the end of the file. Use `Skip(Actor)` to interrupt
   the line and its audio together.

**Development check.** In gameplay, open the console with the tilde key.
`Fell.Dialogue demo` plays the existing blackbird clip with a demo label.
`Fell.Dialogue <ID>` uses the same text as story playback, for example
`Fell.Dialogue ForestCube`. Other IDs use the imported asset's cues.
`Fell.Dialogue stop` skips the player's line. No demo runs automatically.
Use a working audio output. Timing follows Windows audio playback callbacks
and is unavailable with `-nosound`.

For the automatic review, add `-MenuReview -SubtitleReview` and
`-GameUserSettingsINI=<absolute path to a fresh SubtitleReview.ini>` to
a windowed Development game. The review toggles the switch through Slate,
checks both values on disk, plays the blackbird in Fellwater Valley,
pauses mid-clip, resumes with the caption and checks a missing ID. It saves
six `Subtitle*.png` captures under `Saved/Screenshots` and exits. The
missing recording warning is expected. This route passed at 1600 × 900
with the UE 5.9 Windows editor running in game mode.

To sample the story mix through the gate checkpoint, use `-JourneyReview -JourneyMix -ExitAfterReview`
with `-saveddirsuffix=JourneyMix01` in a windowed Development game.
The review changes three volume sliders, cancels with Back and selects
Start Demo. Check `Saved_JourneyMix01/Profiling` for up to 75 seconds of
the master mix per map, `Screenshots` for menu and subtitle frames, and
the log for playback order and warnings.

## Story assets

The story uses `/Game/Blackwater/GreenForest`, a separate copy of the
wood with a highway and trailhead. The original Blackwater map remains
available in Free Exploration. The road mesh and its centreline use
[the same survey](Tools/forest_road.py). The suspension samples four
contact patches on the road's collision mesh. The longitudinal path and
stop are assisted. Springs drive lateral motion, pitch, roll and heave.
The 847 m drive follows the measured arc length of the centreline.
The speedometer, engine pitch and wheel rotation share one speed curve.
The driver follows the sweep of the road over 16 m. A/D and the left stick
share a damped input with separate limits for steering and centring.
The assisted line allows 46 cm of correction either way. Both hands and
the steering wheel move together, with engine vibration applied to
the chassis. The leather cuffs taper inside
the gloves. During shutdown, the torso leans toward the dashboard and the
elbow follows the wrist while the fingers turn the key.
The lay-by has dark tyre hollows, damp grit and broken
edges of dry grass, gravel and sod around the contact patches.
Each mirror renders from its own position. Moving mirrors target 32 Hz,
stationary ones 8 Hz. At most one mirror updates per engine frame.
The most overdue visible mirror goes first. Only reflected views use
the compact road and trail survey and simplified woodland instances.
Rebuild `Content/Drive/MirrorGrade.bin` with `python Tools/mirror_terrain.py`
after changing either survey. The suspension still samples the original road.
Dust drifts past the glass. Occasional insects leave a brief trace on
the curved windscreen.

The piping and stitching in `ArtSource/Drive/Saloon.blend` follow the
smoothed upholstery on both seats, the bench and all four headrests.
Only the leather geometry changed in `Content/Drive/Sedan.bin`. The
forty part animations and the rest of the interior are unchanged.

The same character stays in GreenForest throughout the exit. The driver
releases the key, the image fades out over 0.54 seconds, and the closed
car stays put while the walk capsule is enabled beside the driver's door.
The view fades back over 0.60 seconds. The full door animation is retained
in Blender for further work. The first map change after the drive starts
when the player takes the Hollow's cube.

The two terrain meshes share 575 surveyed edge points and a cross-slope
at the trailhead. Both sample the same wet leaf litter in world space across
the boundary. The original [Blackwater survey](Tools/blackwater_survey.py)
remains available for exploration. Green Forest loads a low-detail spruce
belt over the ridge. At entry it fills gaps between existing instances,
avoids the pull-off and stag, and staggers the distant cutoffs in the fog.
GreenForest shares a material instance for each spruce finish at runtime.
Negative flatness values on the bark, moss, branch and leaf normals are
clamped to zero. Overly glossy needles use the neighbouring spruce's
specular and roughness values. Only the elevated moss on the arches
uses neutral albedo controls and a normal strength of 1.2. These overrides
are local to the map.

The traveller's jacket retains the original 2K colour and surface maps.
The shoulders, sleeves and lapels also use the existing [Brown Leather
scan by Rob Tuytel](https://polyhaven.com/a/brown_leather) under
[CC0](https://polyhaven.com/license) for fine pores and roughness.
The new detail samples the coachwork textures at six times the atlas
frequency. The garment mesh, stitching layout and hand rig are unchanged.
The original seam can still look soft in extreme close-up. See
[the source notes](ArtSource/Drive/README.md) and the `-JacketMaterial`
option in `Tools/green_forest.py`.
Two extra instance groups cover the rising ground on both sides of the
highway. They use shorter spruce and full fir silhouettes without collision
or shadow casting. The pull-off reuses the verge meshes around its edges,
leaving the car, landing and trail clear. Use
[the editor script](Tools/green_forest.py) for the map, road materials
and roadside instance groups. Keep the trail opening clear of the
body, the driver and the fully open door. The [road signs](Tools/road_signs.py)
use original artwork. [Verge dressing](Tools/road_edge.py) reuses the
project's gravel, branches, leaves and stumps. The damaged
[stag](ArtSource/Drive/Deer/SOURCES.md) uses the existing blood material.
The camera reads its location from the `HighwayStag` tag. The tips
of the longer guard hairs respond to `MPC_GlobalWind`. Ten flies share
the same particle buffer as the drifting dust. Five lift away when the
sedan approaches. The trees, grass and bushes retain their existing wind
materials. During the handoff, the Hollow drives the local foliage contact
field with the position of its body, knuckles and toes.

The flashlight and its light share a single transform at the lens.
Travel after collision advances the step cycle. The wrist follows the
stride and look direction with a damped spring. The Hollow stays out of
the scene until the walker reaches the crest and the first sounds play.
It begins behind a stone bank and spruce trunks to the left of the trail.
The camera turns towards the opening between the branches. The creature
walks through the gap and down the slope. Distance along this curve drives
the stalk animation.
The four support points use terrain traces and hold their world positions
through the loaded portion of the step. These adjustments apply only to
the Green Forest performance.

The [Blender scene and export notes](ArtSource/Drive/README.md) cover
the vehicle, opening door, hand positions and camera tracks. In game,
the sedan uses orange and cream enamel with a clear coat. The seats have
separate bolsters, piping, stitched cushions and adjustable headrests in
the source scene. The upholstery uses a perforation pattern from a real
car seat, a leather normal map and a 4K finish mask. Walnut grain follows
the console and dashboard. The door and shell share panel coordinates in UV3. The 4K wear mask breaks up
road film, exposed primer and local oxidation on arch lips, door seams
and sills. For the first import, follow the [trim instructions](ArtSource/Drive/README.md)
and use `Tools/playtest_sedan.py`. Rebuild just the material with
`Tools/green_forest.py` and the `-SaloonFinish` switch. Add `-ForestManifest` to build the
forest cube material in the same editor session. The driver
on foot uses [a separate walking rig](ArtSource/Walker/README.md). See the
[crow source](ArtSource/Forest/README.md), [audio credits](ArtSource/Audio/Journey/SOURCES.md)
and [gate export](ArtSource/Epilogue/export_gate.py). Keep the cooked
maps and the Drive, Forest, JourneyAudio and Epilogue runtime files together.

The vehicle mixes a recorded engine and road bed with four short
suspension events. The gravel take starts as the right tyres cross the
asphalt edge. During the exit, the cabin mix gives way to wind, foliage,
insect and distant bird layers. The forest quiets before the crows take
off and again as the Hollow approaches. Its steps use four positional
contact voices with two extra channels for twigs and brush. The
traveller's pulse quickens over 10.4 seconds, with five short breaths
and gaps for the creature's movements. The
original short score cues mark the stag, the Hollow, the pull into the
cube and the release of the gate bar. See the [recording notes](ArtSource/Audio/Journey/SOURCES.md)
for provenance and mix instructions.

The modern traveller uses [First Person arms by DJMaesen and Flashlight
by MAR.COS.](ArtSource/Drive/Hands/SOURCES.md), both under CC BY 4.0.
The fitted gloves follow the wheel, pinch the ignition key and relax
with the gait on foot. The right fingers close around the flashlight.
The Hollow opens its palm over 3.85 seconds. The traveller reaches over
the level cube with the left hand. The index finger and thumb lead the
grip, which closes 1.32 seconds after input. After a 0.17 s hold, the
traveller lifts the cube before drawing it closer and turning palm up.
The Hollow lowers its empty hand once the cube clears the palm. Both
hands, the cube, sound and light share one animation clock.

Keep `Content/Drive/Sedan.bin` together with `Content/Drive/Hands` when
staging. The shot, 30 fps animation and 4096 px hand maps load from
the same content paths in Development and Shipping. Changing the save
directory cannot select another model. Restore missing files with
`git lfs pull`. The [driver export](ArtSource/Drive/README.md#driver-export)
describes the editable source. The knight retains his separate equipment
and animations.

In Development, `-game -JourneyReview -ExitAfterReview` selects **Start Demo**
from the title and saves frames in `Saved/Screenshots/Journey`. It drives
and walks the new chapters using scripted input. It also positions the
knight near the crater and chapel props and aligns both stars. On entering
Hearth Vale the review starts at the Blackspire gate checkpoint and
pushes the doors. The village and climb remain playable in normal games.
This check does not measure coverage of that walk.
Add `-JourneyChanges` to that review to check the drive, handoff and
Valley arrival, then skip directly to the Blackspire approach. This
development shortcut saves to `Saved/Screenshots/JourneyChanges` and
omits the meadow, chapel and village walk. For a shorter forest check,
use `-JourneyReview -TrailReview -ExitAfterReview`. This Development
review samples separate drive segments, stops at the parking bay, then
walks the entire trail and exits in the Valley. See the frames in
`Saved/Screenshots/TrailReview` and the support measurements in the log.
Add `-SkipBanks` to go from the stag directly to the parked car.
For the parking and gate check, use `-game -JourneyReview -BayReview
-ExitAfterReview` in a 1600 × 900 window. This Development route samples
the last part of the drive twice in one session. The first visit uses the
previous mirror policy. The second uses the current one. Both use the
same driver and road. The log separates braking, pull-off, idle, ignition,
exit and rear views. The review then goes directly to the gate checkpoint,
pushes the doors and returns to the menu to quit.
It skips the Hollow, Valley and Moonfall. Screenshots and short raw
400 × 225 BGRA clips go to `Saved/Screenshots/BayReview`. Add `-BayControl`
to sample only the current parking setup before the same gate check.
That route writes to `Saved/Screenshots/BayControl`.

Use `-game -JourneyReview -CabinReview -TrailReview -ExitAfterReview` to
inspect the modern hands from the wheel to the cube. Frames and close-ups
go to `Saved/Screenshots/DriverHands`. Add `-saveddirsuffix=DriverHands`
for a separate save directory. Adding `-JourneyMix` records the master
mix and continues to the meadow. No damage voices are injected on waking.

Use `-game -JourneyReview -ExchangeReview -ExitAfterReview` to sample A/D,
a simulated left stick, braking, both sides of the handoff and the first
10.6 seconds in the meadow. Add `-TurnOnly` to skip to the parked car,
inspect the flank and rear wheel arch, then go directly to the last bend
and stop after the lift. Frames go to `Saved/Screenshots/ExchangeReview`
or `Saved/Screenshots/PalmReview` respectively.

Use `-game -JourneyReview -MirrorReview` for the parking section alone.
The log includes per-mirror rates and the number of frames that rendered
more than one mirror. Replace `-MirrorReview` with `-CabinReview` to check
the cuffs while steering both ways, the key turn and the lit side of
the parked car. Neither mode takes screenshots during braking or pull-off.
Exclude `KeyWithShots` from performance comparisons. Frames are stored
under `Saved/Screenshots/MirrorReview` or `Saved/Screenshots/CabinReview`.

Alternatively, add `-ApproachReview` for a short steering sample, the
parked car and a walk through the concealed turn. Those frames go
to `Saved/Screenshots/ApproachReview`. To isolate the approach, append
`-TurnOnly`. The review then starts at the parking bay, positions the
walker at the last rise and exits at the offer. It saves to
`Saved/Screenshots/TurnOnly`.

Before the extra slope planting, the December 29 drive averaged
65.3 FPS at 1600 x 900 in the editor game with screenshots enabled. Visible mirrors
averaged 33.1 to 34.7 updates per second with occasional gaps up to
400 ms. In the later forest check the stag cleared the mirror, with
partial bonnet occlusion just before passing. Glove detail is difficult
to see in the darkest flashlight and gate shots. See the [route checks](ROADMAP.md#verification-and-remaining-checks)
for coverage and test limits.

Run `Tools/crater.py` in plain Python to prepare the survey grids, then
in Unreal Python to create the two impact meshes. Existing assets are skipped.

The wight’s Patina4K and Sinew4K packages keep their original names but
now contain 8192 × 8192 colour textures. To rebuild the detail layers, run
`Tools/PrepareWight.ps1 -UpscalerDirectory <Real-ESRGAN folder>` with
the NCNN Vulkan executable and x4plus weights, then run
`Tools/wight_detail.py` in Unreal. Keep the 4K originals in ArtSource/Wight.
The runtime mip depends on distance and texture streaming.

The cube uses four stereo cues edited from two original Sound effects.
`Tools/cube_audio.py` prepares the source recordings in `ArtSource/Storm/Audio`
and imports them as inline PCM in Unreal. Cloth, metal and water contacts use
the existing project library. The effects volume controls the entire sequence.

The editable wall torch is in `ArtSource/Moonfall/Chapel/Brand.blend`.
Run `Tools/brand_blender.py` on that file without `--new` to export changes.
Import with `Tools/brand.py` using the project's legacy UE FBX importer and
a renderer for material compilation. The model uses the chapel surface scans
and the licensed fire atlas documented in `ArtSource/Fire/README.md`.
`Tools/storm.py` contains the material graphs for the cube, rain, lightning
and scene distortion. The cube uses the bevel in
`ArtSource/Moonfall/Chapel/Mirror.blend`. Import the FBX with
`Tools/mirror.py`. `Tools/gloom.py` builds the dark interior mist and imports
the storm graph module. Run `Tools/storm.py` with `-CubeOnly` for the
mirror and lift particles alone. Running `Tools/gloom.py` with that flag
also rebuilds the interior mist.

## Left-hand fire

Tap **Q** to free the left hand. A drawn sword shifts to the right
hand. A sheathed sword stays on the belt. Cuts, guard, drawing and
executions are locked until you tap **Q** again. Pull a lodged blade
free before switching. A committed stroke or draw finishes first.

With the sword drawn, the fingers open one after another before the palm
lifts and the sword swings aside. The point dips as one wrist takes over
the weight. On the way back the sword leads. The palm lands on the wrap
in front of the chest before the fingers close, the little finger first.

Hold **Q** from either stance. After 0.18 seconds the spark catches,
then grows over 1.35 seconds. Release to keep the current size and use
its light while walking. Hold again to finish charging. Aim with the
centre point and click **left mouse** to throw. The ball leaves the
gauntlet 0.27 seconds into the cast. An empty hand stays raised, ready
for another charge. Tapping **Q** with a lit ball puts it out.

Looking down with the sword sheathed guides the casting hand over the
guard and inside the pommel. The hand swings with each step and steadies
as you release a throw. The fire follows the wrist.

A full hit deals 40 damage plus up to nine ticks of 3 damage during
the next five seconds. A smaller charge travels more slowly, gives off
less light and deals less damage. Flames follow a struck wight. On scenery,
the impact leaves a burning patch that hurts the wight in contact
with it. Smoke and ash rise as the light dies away. Up to 32 scorch
marks last two minutes each in the current level. Fire does not spread
from one object to the next.

## Swordplay

The current source uses the early combat controls from `650b98a`.
The 0.9.0 Windows playtest download has a different sword revision.
The source retains the newer story, gauntlet and equipment interactions.

The knight starts with the sword drawn in the valley.
It starts sheathed in Moonfall, Hearth, Blackwater Wood, Blackspire Hall and Stillreach
in Free Exploration. Press once per cut. Tap again as
the blade accelerates to queue the next cut. Forehand, backhand and a
descending finish form the regular sequence. A high cut and a rising
return form the slower heavy sequence. You can switch attack types during
a chain. A single follow-up can be queued through the end of any cut,
including a riposte or finisher. The hands stay up and the next wind-up
is shorter. Hold guard to cancel the queued cut.
A successful parry opens a short window for a riposte from the guard.
The point leads, then the grip rolls through the return.
An attack input with the sword stowed starts the draw. The scabbard
hangs from two leather straps on the left hip. Each strap connects a brass
ring on the fitted belt to an eye on the scabbard. The belt moves with the
pelvis as the knight steps and turns. The left hand tips the scabbard clear
as the right hand draws the blade. Press R or X again to reverse the
1.48-second motion. On the way in, the point slows at the mouth of the
scabbard and again before the blade is home.

At eye level the ready key puts the grip centre 43 cm forward, 17 cm
right and 24 cm below the eyes. The blade points 39° above horizontal.
At 78° FOV the hilt stays on the right. Looking down from 24° to 60°
brings the grip into low carry. Holding guard moves both hands to the
lower left and angles the blade across the view. The palm centres sit
12.38 cm apart. The arms follow the simulated grip and the fingers
fit the wrap at runtime. Running, walking and breathing move the hands
with the blade. The lower hilt can enter the picture during attacks.
Some loads take the hands outside the frame. Check visibility during
the backhand and the high cut in particular. The last Play check
predates the return to the original elbow calculation for the sword.

Look along the fuller in guard to see the small brass orb and cross on
each face. The fuller runs out into a central ridge towards the point.
The 30.7 cm cross has fluted tips and a small sun at its centre. A raised
band divides the leather grip between the hands. The tang is peened over
the end of the fluted pear pommel.

The blade is 107 cm long from guard to point. The weapon follows a two-hand
grip with a simulated 2.15 kg mass, limited torque and angular damping.
Movement slows during a cut. The camera and torso follow the turn slightly.
The white centre point helps with aim. The sweep follows the blade from
just above the guard to the point. Edge alignment is a diagnostic value.
The blade uses a kinematic collider for loose physics bodies. During free
movement a contact constraint shifts and turns the grip at obstacles.
As the wight closes in, the knight draws the hilt back and raises the point.
At rest and in guard, the hands clear the wight's moving armour. During a
cut the edge sweeps the animated surface and scores one damaging contact
per stroke. Loose rags and belts let the edge reach the surface beneath
them. A slow brush can leave a scratch. A damaging
hit on flesh or armour carries through the target. The player can still
queue a cut during contact. Blood follows the edge out
of a wound. An intercept by the wight's weapon can stop the strike.
Scenery constrains the blade throughout the swing. A committed
cut into a tree can lodge there until you use **Pull free**. You can turn
your head while the hands stay braced against the lodged blade.
The energy and angle of impact set the size of cuts in bark, soil and
stone. Wood splinters and stone sparks start at the point of impact.
Up to 96 scenery marks persist in the current world. Wounds and
scratches follow the struck bone. The HUD hides in menus and executions.
Once the guard is up, frontal point damage is deflected if the incoming
path crosses the simulated blade. The wight's attack follows the keys
between rendered poses. The guard must be raised at the time of contact.
The distance from the grip to the
contact determines the reaction. A hit below the blade can get through.
Step right into the meadow for a clear swing. Close to the starting wall,
the end of a forehand can hit stone before a second cut starts.

The six action tables and the matching Blender file are the original
Fellwater sources from the 0.8.0 playtest. See the
[current review](ROADMAP.md#greenforest-hearth-and-sword-review).

### The wight

Summon the masked swordsman from **Encounter**. It can spot you or
hear you sprint. It builds speed on open ground and brakes into a
sidestep, keeping its mask turned towards you. Watch which foot opens
the stance to read the direction of the next step.
Keep the incoming blade across your own to parry.
Counter during its recoil. Step away from the point or cut beneath a high
guard. A strike on plate throws sparks. Exposed tissue bleeds and a blow to
the head deals extra damage. The leg can buckle, with the pelvis moving
away from the struck side. Hard limb hits leave a lowered arm or a shift
of weight off the injured leg after the initial flinch. The neck, arms, jaw, cloth and fingertips
follow the movement with different delays. The knight has 100 health.

A wave travels up the four neck joints while the wight is alive. Its mask
tilts less than the neck and the wave subsides in the knight's grasp.
The split hem, sash, torn sleeve and lining trail changes of direction.
The shoulder plate, hip plate, lowest collar ring and medal have shorter,
limited swings. These are spring-driven joints without cloth collision.

The daylight camera keeps its 78° field of view through the draw and
duel. Night exploration retains its 64° vertical framing. The sword's
reference pitch stops at 54° down or 42° up. The head can continue to
88° either way. Aim around the waist to see the whole stance
at thrust range. In close guard the knight leans back up to 8 cm.
At arm's length part of the opponent can still fall outside the frame.

| Distance between centres | Behaviour |
| --- | --- |
| Beyond 3.32 m | The wight accelerates into pursuit. It slows on approach and leaves the chase below 3.15 m. |
| Around 2.22 m | A thrust can start here. Step sideways once the wight commits. |
| Around 1.88 m | **Feint.** The sword rises as if for a chop, pauses above the shoulder and sweeps low for 28 damage. Watch the knees and step out of reach as they bend. |
| Around 1.81 m | **Double cut.** A descending cut for 19 damage rolls into a rising backhand for 22. Parry the first to interrupt both, or evade the return before countering. |
| Around 1.74–1.92 m | The wight can also start a slash or overhead chop. Step in to counter as it recovers. |
| Below 1.57 m | The knight shortens the forward step. The wight tries to back away when free, or cuts if cornered. |

These distances guide the footwork. Actual damage requires blade contact.
After an exchange the wight can step back towards 2.53 m while facing
the player. It alternates the direction of its arc between exchanges.
Retreat and circling remain available at full input strength for the player.

When the wight reels and drops its guard, stop attacking. Face it with
your sword drawn and step to about a metre away. Press **E** or **Y**
when **Execute** appears. Its bar shows the time left in the 2.8-second
stagger. The move requires a clear approach on nearly level
ground, both characters facing each other and enough reach for the left
hand. The allowed distance between their centres is 88–120 cm. Neither
character slides into a preset position. A further cut or an expired
window gives the ordinary death instead.

In the 6.2-second execution, the wight drops to its knee before the knight
reaches up. The gauntlet slides along the mask and the fingers close in
sequence. The blade meets resistance, stays in contact for about 2.45 seconds
and comes free on the second pull. The knight shoves the wight away.
Story and free combat share the timing, impact sounds, blood effects,
camera movement and controller pulses.
The execution transfers blood to the player's sword when the point passes
the moving entry point on the mask. The immersed length coats both flats.
Drops run with gravity and blade acceleration and leave streaks on withdrawal.
The steel shows through thinner areas. Airborne drops narrow as they stretch,
round off in flight and fade close to the camera. Surface stains use a
separate 4K thickness mask for dark pools and translucent edges.
Both sides share one surface simulation. The marks fade between 18 and
31 seconds after extraction. Ordinary cuts still use their own wound effects.
The first-person view follows the performance until control returns.
This sequence contains graphic violence. The right shin and boot separate
at the cut. Chaos simulates the final fall, the dropped weapon and ordinary
deaths. The blade tests the fallen pose and transfers a limited impulse
to the struck body part once per swing. The render bounds follow the
simulated pose, including the weapon and any detached shin.
Other limbs cannot be severed. Patrol movement uses local ground,
sight and clearance checks.
Obstacles, steep banks and very close contact can break the approach.

## Walking in the valley

Movement resumes on the first step after changing viewpoints. Camera sway and
footfalls follow travel distance. Running increases the amplitude, landing
compresses the view and blocking movement lets it settle. A full sidestep
uses 78% of forward speed with a 58 cm step and a wider stance.

With the sword sheathed, the knight stands upright with his feet under
his hips. At rest his hands hang beside his thighs, the left clear of the scabbard.
When running, each arm swings with the opposite foot and the forearms
fold up towards the ribs. With the blade drawn, both hands carry the
same hilt closer to the chest. Looking down moves the eyes forward over
the collar as the torso leans into the run.
The armour casts the same pose on the ground. Drawing the sword with **R**
or **X** on Xbox shifts his weight into the fighting stance.

Each boot leaves a separate impression on soft terrain. Look for the knight's
rounded heel and tapered toe or the traveller's grooved rubber tread. Gravel, leaves and turf take a
lighter mark. Water, timber floors and solid props receive no new prints.
Tracks persist for 20 minutes of play on the current map, fading during
the last minute. Walking out of sight releases their render components.
Returning restores the remaining lifetime. Reloading the map clears them.
The editable decal is `/Game/Dale/Knight/M_Bootprint`. Running
`Tools/bootprint.py` in Unreal replaces its graph using the existing mud
scan and contact profiles from `SK_Harness` and `Traveler.bin`.

A light breeze passes over the grass, shrubs, spruce and deciduous trees.
Near the stone wall, look for blue butterflies over the flowers. Mayflies
hover over the stream. At the fourth viewpoint, watch individual leaves
turn as they drift down from the two crowns. Each new leaf starts with
its own motion history. Nearby groups check for changes in view more
frequently as you run towards them. The effects run during play.
Low sunlight under a moving cloud layer combines soft directional shadows
with sky fill, contact shadows and eleven drifting mist banks. The exposure
is fixed. Low and higher retain dynamic shadows.

### Listening in the valley

Turn at the brook to hear the channel and the smaller ripples around rocks
from different directions. Tree crowns carry leaf rustle and occasional
bird calls. Grasshoppers gather near the flower patches. Climb out of the
sheltered valley and the wind rises above the meadow ambience.

Boots sound different on turf, packed earth, fallen leaves, loose gravel,
solid rock and shallow water. Each footfall varies in pitch and uses a
different take from the previous one on that surface. On the Hearth Vale
road, walk from the packed centre across the gravel wheel tracks into the
grass. In Blackwater Wood the peat trail gives way to rustling leaves.
After the drive, the boot touching down selects the sound at the edge
of the asphalt, gravel and peat. The plate rattle begins with the knight.

With a gamepad, running sends a short pulse at each footfall. A branch
strike gives a light tick and freeing a lodged sword gives a stronger tug.
The knight's plates shift softly at a walk. Ease the left stick forward
for lighter steps. As you accelerate into a run, the armour gives a louder,
denser rattle. The sound follows foot contact and falls silent when you
stop. Listen for grass brushing
your legs, the creak of a belt on takeoff and the heavier landing.
Breathing builds during a sustained run and eases off after you stop.
In the valley, lower **Music** to hear the field ambience on its own.

### Sword sounds

Draw and stow have separate sounds timed to the blade sliding in the
scabbard. Reversing direction fades the current sound and picks up at
the new blade depth. Regular cuts alternate between two short passes. Heavy attacks
keep the longer swing. A miss plays only the air movement. A hit adds
wood, stone, armour, flesh or crossing blades at contact. Pulling the
blade free has its own sound. A low cut into the terrain uses the local
turf, shingle or water sounds. Adjust **Sound effects** to change the
level of combat and movement together.

### Development checks

For a short integration check, use the [VS Code launch profile](#play-from-vs-code-on-windows)
with `-GraphicsAudit -AuditRestart -AuditLayout` and
`-GameUserSettingsINI=<absolute path to Saved/GraphicsAudit.ini>` appended
to its arguments. Use a fresh audit profile and preserve earlier
`Saved/Screenshots/Audit*.png` captures first. The check requires a
2560 × 1440 window. It visits the title, settings, the start of the drive
and the idle arena HUD, then exits with `FellLayout complete` in
`Saved/Logs/Fellwater.log`. It skips first-run calibration and combat input.
Older display tests below deliberately switch resolutions.

For a loading check, append `-JourneyReview -LoadingStagesReview -ExitAfterReview`
to the 2560 × 1440 Development launch. It selects Start Demo and stops
when GreenForest is ready. See `Saved/Screenshots/LoadingStages` for the
title, halfway point of the camera pass and final streaming check. A
graphics frame is saved only if the game observes sustained compilation.

For the Hollow handoff, append `-JourneyReview -HandoffReview -ExitAfterReview`
to the 2560 × 1440 Development launch. The check selects Start Demo, skips
to the parked car and the last bend, then uses the regular interaction
prompt. It saves six views in `Saved/Screenshots/Handoff` and exits after
the valley awakening. The `Handoff` log times use the Blender clip clock.
The `cube accepted` line reports elapsed time since input.

Use `/Game/Blackwater/Blackwater -game -PolishReview -windowed -ResX=2560 -ResY=1440 -ForceRes`
after the project path for a single Development pass. The four forest walks
lead into a checkpoint review of the drive, handoff, valley movement, storm,
Moonfall, Vespers and gate. This route skips sections of the story and
positions the player near some interactions. See `Saved/Screenshots/Polish`
and `Saved/Profiling/PolishWood.csv`. The CSV covers the forest walks only.
For a closer view of the holster, jump, cube and gate interactions, start on
`/Game/Blackwater/GreenForest?Story` with `-game -PolishReview -Closeups`.
It starts at the parking checkpoint, goes directly from the chapel door
to the gate and saves frames in `Saved/Screenshots/Polish/Closeups`.

For just the trail controls, the full weather interval and a release
before the gate bar lifts, start `/Game/Blackwater/GreenForest?Story`
with `-game -PrologueReview -windowed -ResX=2560 -ResY=1440 -ForceRes`.
Keep the window focused during the flashlight sequence. It uses in-engine
input events, pauses mid-press, and jumps from the first twig to the
field and from the strike to Blackspire. Inspect `Saved/Screenshots/Prologue`
and the Prologue log entries. Other story reviews skip the quiet interval
when they place the knight near the cube.

For the perimeter check, use the same starting map and replace
`-PrologueReview` with `-BoundaryReview`. It walks out along the highway,
holds the movement key after the return, reverses direction, then jumps
from the shoulder of Blackspire. Only after landing does it place the
player below the terrain to exercise the safety return. To isolate
the cliff, start in `/Game/Hearth/Hearth?Story` with the same flag. See
`Saved/Screenshots/Boundary` and the `Boundary:` entries in the log.

For the combined Development check, start the editor executable with
`/Game/Blackwater/GreenForest?Story -game -PlaytestReview -windowed -ResX=2560 -ResY=1440 -ForceRes`
after the project path. Use a separate `-GameUserSettingsINI=<absolute path>`
for timings. Add `-NoVSync` to compare uncapped rates.
The review samples the car, forest handoff, sword, manual recovery and
stream, then compares shadow modes at the Moonfall trailhead and walks
through Vespers before pushing the gate while turning the head. It uses
checkpoints and skips the intervening story beats. Look in
`Saved/Screenshots/Playtest` and the game log.

The updated levels, meshes and materials are saved in `Content`. For
authoring, open `Tools/apply_playtest.py` through Unreal Editor with
`-ExecutePythonScript=<absolute path>` and `-FellRefit=HearthLight` to
adjust only village lighting. Other choices include `MoonfallLight`,
`Sky` and `Sedan`. A plain map name also applies terrain and woodland
edits. Use `-FellRefit=HearthWoodline` or another map name with the
`Woodline` suffix to replace only the groups tagged `FellWoodline`.
Edit the planting areas and outcrops in `Tools/woodline.py`. The groups
appear under `Ground detail/Woodline`. Background spruces use a fixed
3D mesh LOD with no distance cutoff. Only trees more than 11 m beyond
the walking boundary qualify for this layer. Each map has its own seed
so reordering maps leaves the planting intact. In both forests the tool
checks the rotated bounds of each new mesh against the player's stop and
the Hollow's turn, with 1.18 m of clearance. If a group intrudes, the
previous layer stays in place. Check hand-placed objects separately.

Use `-FellRefit=HearthTrail` or another map with the `Trail`
suffix for the surface pass alone. Edit the station, lateral offset and
half-width in metres and depth in centimetres in `Tools/terrain_finish.py`.
The terrain vertex alpha stores the remaining height from 1 (uncut)
to 0 (4 cm down). `Tools/terrain_surface.py` adds the matching wetness,
slope and scan details. Back up the working maps before using these tools.

Use `/Game/Dale/Fellwater?Story -game -HandReview` in a Development Editor
build. The route takes the cube, waits through a full breath, rotates the
star, travels to Moonfall, picks up the sword, transfers fire and pushes
the door. It exits after the door starts opening. See `HandReview:` and
`Cube: grip gap` in the log and the eleven gameplay captures under
`Saved/Screenshots/Hand*.png`. The gap samples skinned vertices before
GPU morphs. Frame times include screenshot capture.

Use `/Game/Dale/Fellwater -game -EnvironmentReview` in a Development Editor
build for one pass through the valley, Moonfall and Hearth. It samples the
opening frame rate on each map, walks forward, checks ground contact and
saves views under `Saved/Screenshots` before exiting. Search the log for
`EnvironmentReview` and `Moonlight`.

Use `/Game/Moonfall/Moonfall -game -FireReview` after the project argument
in UnrealEditor to review the left hand, lighting, release, floor burn,
ash and a direct hit. This Development check feeds combat input directly
and exits after recording eight views under `Saved/Screenshots/Fire*.png`.
Add `-CastClearance` to focus on the sheathed sword. This shorter route
raises and charges the hand while looking down, lowers it and walks
with it raised. It logs wrist travel and saves four `FireHilt*.png` views.

Use `-MoonfallReview` on the default valley map in a standalone Development
game. It selects Moonfall Chapel via Free Exploration, measures the stationary
view without screenshot captures, walks up the hill, checks the end wall,
then returns control at the trailhead. Look for `MoonfallReview` in the log
and `MoonfallMenu.png`, `MoonfallTrail.png`, `MoonfallPorch.png`,
`MoonfallNave.png` and `MoonfallReturn.png` under `Saved/Screenshots`.

Use `-MenuReview` in a standalone Development game for one pass through
the title, settings, free exploration, spawn, removal and exit. It captures
`Menu*.png` under `Saved/Screenshots`. The default pass cancels its preset
edit. Pass `-GameUserSettingsINI=<absolute path to a fresh MenuReview.ini>`
to test applying High with isolated settings.

Use `-InterfaceReview` by itself on the default map to extend the menu
check through the valley, chapel and Hearth Vale, the story and the return to the title.
It uses scripted controls and the story review's positioning shortcuts.
Captures go to `Saved/Screenshots/Interface*.png`. The game exits at the end.
Add `-MenuOnly` to stop after the title, settings, location list and return.

Use `-SwordReview -ContactReview` for the tree strike, extraction, steep
downward cuts and scabbard check. Add `-ChainReview` to open with the
ready stance, an armed walk and a light-to-heavy link in the meadow.
The same pass approaches the oak in guard and ends with a duel using rapid input.
Contact frames depend on actual collisions. The review saves
`Impact*.png` and `Chain*.png` in `Saved/Screenshots`. Check `ChainReady`,
`ChainWalk` and `ChainLink` for grip placement. `ImpactRearmed` shows
the animated gloves after drawing. The `right` and `left` flags in
`ContactReview` report the static fallback meshes, which stay hidden
when the animated gauntlets are in use.
Use `-SwordReview -ScarReview` to place two cuts at different heights
and energies on the same tree, then inspect the bark from both sides.

Use `-SwordReview -StormReview -ChainReview` for the combined check.
This turns the view during a tree bind, wades and jumps in the brook,
then times out a stagger after two test damage events. A separate patrol
in the same run uses sword input for the duel and execution. See
`Storm*.png` in `Saved/Screenshots` and the `Wight Chaos` log entries.
Adding `-BrookReview` replaces the tree test with a shadow view and
limits the duel captures to the physical fall. Use `-SwordReview -BrookReview`
alone to end after the water check.

Use `-SwordReview -GlanceReview` for close contact only. The knight
walks up to the wight, turns the resting blade across its chest and away,
then attempts two light cuts and a heavy cut. The log records the grip
relative to the previous view, residual blade overlaps and recoil. See
`Glance*.png` in `Saved/Screenshots`.

Use `-SwordReview -RangeReview` to observe the pursuit, thrust, retreat
and feint before stepping in to counter. This saves `Range*.png` at a
consistent aim height and logs distance, health and blade overlaps.

Use `-WightFootwork` by itself in the valley for a short standalone duel.
The knight puts the sword away, sprints back during the first approach
and then stands still. The review logs local forward and lateral speeds,
hit times, health and frame rate. See `Saved/Screenshots/Footwork*.png`
and the `WightFootwork` entries in the game log. The run checks for one
low hit and two separate hits from the double cut.

Use `-WightReview` in a standalone Development game for one duel from
the wall. The review drives guard, movement, sword input and the execution
request. It writes `Wight*.png` to `Saved/Screenshots` and logs actual hits,
parry, maximum actor displacement during the execution, and frame rate
including captures. Add `-ChainReview` for a sequence of rapid inputs
and `Chain*.png`. The log measures blade rotation and recoil roughly
140 ms after each hit. Add `-CutsOnly` to stop at stagger and save just
the `CutsHit*.png` and `CutsStagger.png` frames. Run this separately
from the other reviews.

Run `-SwordMixReview` by itself with sound enabled in a standalone
Development game. It records tree contact and release, low cuts, stowing,
drawing, an interrupted stow, a swing at the wall and a rapid chain
against the wight in one pass. The game replaces
`Saved/Profiling/SwordMix.wav` with the Unreal master output and exits.
Add `-LogCmds="LogTemp Verbose"` to log each sword and wight sound,
its gain and playback pitch. The normal walking mix is saved separately.

To check the display settings and the cuts together, close other sessions
and launch from the project root. Set `$ue` as in the
[Windows source build](#windows-source-build). The first line creates an
empty `Saved/TurnReview.ini`, which keeps the test away from your own
settings. The display check only accepts this file name.

```powershell
New-Item -ItemType File -Force "$PWD\Saved\TurnReview.ini" | Out-Null
& "$ue\Binaries\Win64\UnrealEditor.exe" "$PWD\Fellwater.uproject" -game -windowed -ResX=1600 -ResY=900 -ForceRes -DisplayReview -WindupReview "-GameUserSettingsINI=$PWD\Saved\TurnReview.ini" -log=WindupReview.log
```

The display check opens Settings, confirms 1280 × 720, lets the next
preview expire and confirms 1600 × 900. It then selects **Free Exploration
→ Fellwater Valley**. Look for `DisplayReview`, `WindupReview`,
`SwordReview` and `GripReview` in the log and `Display*.png`, `Load*.png`,
`Cut*.png`, `Carry*.png` and `Spell*.png` in `Saved/Screenshots`. Use
`-SwordReview -WindupReview` to inspect the cuts directly. The review
measures each angle between the forearm and the wrist-to-grip line when
the blade crosses the view axis. It also logs the largest angle sampled
during the strokes. The low carry check reports sword pitch and the FOV
range while sheathing and drawing.
The tip measurement compares the blade component with the grip used by
the sweep. It does not measure damage to an enemy.

After the cuts, `-WindupReview` walks and runs with the sword, frees the
left hand to throw a fireball and raises it again with the sword sheathed.
For a short Development check use `-SwordReview -WindupReview -ReadyReview -GripRun=LowGuard`.
This records the neutral stance, both chains and
the return from guard, then exits before stowing or entering the duel.
Compare `KnightReady.png` with `KnightReturn.png`. The CSV includes
the initial stance in this mode. Add `-IdleOnly` and a fresh run name
to stop after the stationary pose and elbow measurements.
For the head movement check, use `-PitchReview -FilmReview` instead
of `-IdleOnly` with the same Development flags and a fresh run name.
The camera moves from level to −88°, back to level, then to +88° and
back. The log records the camera pitch, FOV, forward blade lean along
the player and torso headings, and arm segment lengths at seven poses.
The pitch check exits before any attacks.

For a Development check of both doors, start at
`/Game/Moonfall/Moonfall?Story -game -PolishReview -Closeups -DoorReview`.
This goes from the chapel sword and torch to Blackspire by checkpoint.
Start at `/Game/Blackwater/GreenForest?Story` to include the jacket and
the tree arch first, or at `/Game/Hearth/Hearth?Story` to start at
the gate checkpoint. See `Saved/Screenshots/DoorReview` and the
`DoorReview` log lines. A negative back.X means the back of the glove
faces away from the wood. Origin.X is the glove pivot in plank space,
not fingertip clearance. Adjacent triggers can share a frame.

For the village and the cube, run
`/Game/Dale/Fellwater?Story -game -PolishReview -Closeups -DoorReview -ThresholdReview`.
This Development route starts beside the cube, skips the Moonfall walk,
samples the village and ascent, walks into a locked cottage and tests
both gate leaves away from the seam. To omit the cube, start on
`/Game/Hearth/Hearth?Story`. Match `Saved/Screenshots/Threshold` to the
`Cube dive`, `Threshold:` and `Threshold,` rows in the log. The last rows
record the capture name, hand, reach, seconds under load, glove pivot
in centimetres relative to its contact point and glove back direction.
These measurements precede the hand solve for the current frame. A fast
turn can rotate both glove pivots with the capsule before the palms
are reseated. Check the rendered hands before diagnosing a slide.

For a canopy comparison, start on Hearth with the same flags and add
`-CanopyReview`. The knight walks down the first bend for six seconds
between the overlook and lane shots. The route stops at the watchtower.
Compare `Village.png`, `Lane.png`, `Storeys.png` and `Watch.png` under
`Saved/Screenshots/OakReview` with their counterparts in `Threshold`.
The `Descent` frames and `Oak walk` log rows sample the moving camera.

Add `-VillageReview` in standalone to compare the same turn before
the gate with the player's settings, without frame generation, without
instance occlusion and with native TAA. Passes 2 and 3 use pass 1 as
their baseline. The test restores the original settings before the
gate and writes `Saved/Screenshots/VillageReview`. Add `-SwordReview`
to continue to the valley after the gate.

The full review writes `Saved/Logs/GripReview.csv` at the end. Use
`-GripRun=CloseGuard` to name the CSV and its matching screenshot folder.
Each row samples a frame from
just before the first cut. Each row has the time, film frame, cut and its
clock, the draw, guard, casting and recoil state and the speed of the point
in cm/s. For each hand it adds the wrist angle in degrees, the elbow
position from the eyes and the palm position along the hilt in cm, and the
palm on screen in pixels. Each finger has its tension from 0 to 1 and the
gap in cm between its nearest pad and a cylinder fitted to the wrap. A
thumb can rest against another finger. The left gaps read 0
while that hand casts. The `GripReview` log lines sum up the four direct
finger contacts per hand, palm slide, elbow jumps and time the palm
centres spend in view during the cuts. Inspect the thumb separately in
the capture. Its distance to the wrap does not measure finger contact.

The remaining columns identify the action and record wrist twist per
frame, signed palm travel in mm, projected glove margins in pixels,
cross-arm clearance in mm and the angle between the edge and the stroke
in degrees. A negative margin means a cropped glove. A blank margin
means the outline was unavailable. An edge angle of −1 means there was
no measured cutting motion. The final six fields give right and left
elbow flexion (0° is straight), then screen X/Y for the pommel centre
and end in pixels from the top left. Points outside the viewport keep
their coordinates. Blank pairs indicate missing or near-clipped projections.
Search the log for `GripReview inspect`.
Review flagged poses and adjacent frames visually. The outline samples
skinned vertices without morph offsets or occlusion. The clearance uses
inner arm and hand capsules and finger joints.

Options for `-SwordReview -WindupReview` include the following.

- `-ChainReview` adds a duel with the wight at the end. The table is saved
  after the duel.
- `-HeavyReview` with `-ChainReview` follows the counter with a high cut
  and a rising return. The log distinguishes a queued return from a hit.
- `-MixedReview` adds a light to heavy to light sequence before the duel.
- `-GripRun=Pass01` uses `Saved/Logs/Pass01.csv` and saves the sword and
  duel images in `Saved/Screenshots/Pass01`. Pick a fresh name each time.
- `-HandReview` needs `-ChainReview`. After the duel it continues in the
  same session with the cube, sword pickup, torch and door.
- `-FilmReview` holds the game at a fixed 60 Hz step and saves its frames
  as JPG files in `Saved/Screenshots/Film`. It starts just before the first
  cut and films the duel at close range. The `film` column in the table
  holds the file number, or 0 for a frame without a picture. Saving slows
  the game down, so leave this option out when measuring frame rate.
  `-LiveDuel` restores the variable time step during the duel. Every run
  starts again at `00001.jpg`. Use a fresh capture folder.

Launch with `-SwordReview` for a single input and contact check. The review
injects controller button events through the player controller, then a
keyboard step and a mouse cut at the wall. It saves eight `Knight*.png`
views in `Saved/Screenshots` and logs the cuts, guard, draw state, hit
speed and a short stationary frame-rate sample. During guard it sends
three test hits through the damage handler. The centre strike should
be deflected and the low and rear strikes should pass. It exits after the pass
unless `-KeepPlaying` is also present. A physical controller still needs
hands-on testing, especially the trigger travel and stick response.
Add `-SurfaceReview` to `-SwordReview` to visit the glade and riverbank.
This records `GladeDetail.png`, `BarkDetail.png`, `BankStones.png` and
`BankDetail.png`. The game logs the top resident mip widths for the
trunk, branches, leaves and three shared river stone maps. At the bank,
the player looks down 88 degrees, stows and draws the sword, then steps
forward. Compare `BankGrip.png` and `BankStep.png` against `KnightArmed.png`.
The log records the left shoulder, elbow and wrist relative to the player.

In a standalone Development game, add `-FellAudioReview` to record a
short walk from the meadow across the water, followed by a run, jump,
hilltop and glade. This mode takes over movement, replaces
`Saved/Profiling/FellMix.wav` with the Unreal master output and exits.
Use it separately from the timing and sword reviews. The recorded sound
comes from the game only. Bird calls and step variations change each run.
The MP3 preview alongside the WAV is a separate export.

Use `-FellAudioReview -FootstepMix` for the shorter menu and movement pass.
It opens the pause menu and Settings, resumes, walks along the wall,
crosses the brook and sprints on the ridge. It saves the master output
to `Saved/Profiling/FootstepMix.wav` and leaves the original valley mix intact.
Keep the window focused or add `-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0`
for that run to prevent a silent capture when switching windows.

### Optional rendering plugins

Install these **before** building, with Unreal closed. The checkout excludes
vendor SDKs and generated binaries. The project can also build without the
plugins. Use the exact versions below for this development configuration.

* Download the [NVIDIA DLSS 4.5 UE 5.9 Preview 2 beta](https://developer.nvidia.com/rtx/dlss)
  (plugin 8.9.1, Streamline 2.14.16). From the archive's `Plugins` folder,
  copy `DLSS`, `StreamlineCore`, `StreamlineDLSSG`, `StreamlineNGXCommon`
  and `StreamlineReflex` to `Plugins/NVIDIA/`. Keep source, shaders,
  configuration, content, `Binaries/ThirdParty/Win64` and the SDK license.
  Exclude each plugin's `Intermediate` and prebuilt `Binaries/Win64` folders.
  UE 5.9.0 must recompile the modules. This beta is for development only.
  The tested ZIP has SHA-256
  `774182B2ABACB536DB1E46B3B272919BF77BD4DD65D2C2C2A1142A5BDAB41576`.
* Download [AMD FSR 4.1.2 for Unreal](https://download.amd.com/gpuopen/UE-FSR-4_1_2.zip)
  outside the repository. In PowerShell, from the project root, run
  `.\Tools\InstallFSR.ps1 -Archive "$HOME\Downloads\UE-FSR-4_1_2.zip"`.
  This verifies the selected files, keeps the Win64 DX12 runtime and
  license notices, then applies the local UE 5.9 port to AMD's UE 5.8
  sources with Git. It refuses to replace an existing `Plugins/AMD/FSR`.
  See the [AMD integration guide](https://gpuopen.com/learn/ue-fsr/).

### Windows source build

To rebuild from source on Windows, install Visual Studio 2022 Build Tools with
the C++ toolchain and Windows SDK. In PowerShell, from this folder, set
`$ue` to your engine directory and run

```powershell
$ue = 'E:\UE5\UE_5.9\Engine'
& "$ue\Build\BatchFiles\Build.bat" FellwaterEditor Win64 Development "-Project=$PWD\Fellwater.uproject" -MaxParallelActions=4
& "$ue\Binaries\Win64\UnrealEditor.exe" "$PWD\Fellwater.uproject" -game
```

For the RTX 3080 display check, close Unreal and use the following in place
of the usual launch. It drives the settings menu, samples the valley
with both upscalers, Reflex and FSR frame generation, restores defaults in
the isolated test file and exits. The test expects the AMD presenter and
both vendor plugins. It counts engine ticks and RHI presents separately.

```powershell
& "$ue\Binaries\Win64\UnrealEditor.exe" "$PWD\Fellwater.uproject" -game -windowed -ResX=2560 -ResY=1440 -ForceRes -GraphicsReview "-GameUserSettingsINI=$PWD\Saved\GraphicsReview.ini" -log=GraphicsReview.log
```

For the extended camera turn profile on the RTX 3080, close Unreal and
run this Development check with both rendering plugins. The menu review
checks confirmation and timeout in a window before the profile starts.
The first line creates an empty settings file for the test.

```powershell
New-Item -ItemType File -Force "$PWD\Saved\TurnReview.ini" | Out-Null
& "$ue\Binaries\Win64\UnrealEditor.exe" "$PWD\Fellwater.uproject" -game -windowed -ResX=1600 -ResY=900 -ForceRes -DisplayReview -TurnReview "-GameUserSettingsINI=$PWD\Saved\TurnReview.ini" -log=TurnReviewFinal.log
```

Each of the four locations has four viewpoints. At each one the camera turns
360° in three seconds on Epic with DLSS Quality, first without generation
and then with AMD FSR 2x. In `Saved/Logs/TurnReviewFinal.log`, `fps` counts
game frames per second, `presents` includes generated frames and `late`
counts game frames taking longer than 16.67 ms. Loading and screenshots
are outside these samples. The check also draws the sword in Blackwater
and walks up to Croft 04 in Hearth.

For a shorter GPU profile, use the same executable with
`/Game/Moonfall/Moonfall -game -windowed -ResX=2560 -ResY=1440 -ForceRes -TurnReview -NightGPU -log=NightGPU.log`
after applying Ultra and selecting DLSS Quality in the menu. Omit `-DisplayReview`.
The camera visits Porch, Copse and Hearth Ascent with frame generation
off. After each turn it returns near the slowest sampled direction and
runs Unreal's `ProfileGPU`. Look for `TurnReview:` in the log to verify
the resolution, preset, DLSS state and frame limit before comparing runs.

For timing, append `-FellProfile -NoVSync -NoScreenMessages` to the game
command. Close the editor first on a 16 GB machine. Each view has a warm-up
followed by a ten-second sample. The game writes `Saved/Profiling/FellProfile.csv`
and five PNG files in `Saved/Screenshots`. Summit is a profiling camera above
the pasture and tests the extra grass layer. A movement sequence checks walking,
running, landing and obstruction by the wall before exit. Repeating the command
overwrites these outputs. The 1% low is the reciprocal of mean duration for
the slowest one percent of frames. The measurements cover fixed viewpoints.

## Environment performance before the knight

The measurements below are from the Development Editor executable in standalone
game mode on Windows with an i5-14600KF, RTX 3080 10 GB and 16 GB RAM.
All columns use native 2560 × 1440, high-quality TAA, Nanite, DXR sun
shadows, volumetric lighting and SSR. VSync and the frame cap were off.

| View | 0.1.0 FPS | 0.2.0 first FPS | 0.2.0 final FPS | Final 1% low | GPU median (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Wall | 69.49 | 67.50 | 67.45 | 63.33 | 14.43 |
| Brook | 71.04 | 67.82 | 66.73 | 62.35 | 14.57 |
| Ridge | 75.33 | 73.05 | 72.57 | 67.97 | 13.37 |
| Glade | 71.26 | 66.57 | 65.61 | 59.05 | 14.81 |
| Summit | — | 66.08 | 65.42 | 61.94 | 14.82 |

The main GPU cost at the wall was ray-traced sun shadows. The final pass
uses a 220 m ray-tracing culling radius and corrects the small meshes'
colour response in direct light. Individual GPU captures at the wall put
the ray-traced shadow pass at 3.00 ms and 2.42 ms respectively. The mean
wall frame rates were nearly identical. Two short samples cannot isolate a
small change from ordinary run-to-run variation.

`Saved/Profiling/FellProfile.csv` contains the final frame times and
`UplandsInitial.csv` the first pass. The original 0.1.0 test with TSR
at 80% internal resolution is in `TSR80.csv`. The new Summit sample
loaded 7,643 grass patches over 137 cells near the camera.

## Scope and limitations

The sword is driven by the hands. The scabbard and the paired execution
use authored tracks. The gauntlet's slip and squeeze use timed finger
motion and damped contact with the mask. The final fall uses constrained
physics. Long grass can hide the neck and loose armour can overlap
at extreme joint angles. Scenery contact depends on available collision meshes.
Fast motion, deep corners and very close views can still reveal clipping.
Outside attacks, the overlap check covers the tapered blade from just above
the guard to the tip. It excludes the crossguard and pommel. During the execution
the paired animation controls penetration.
Surface damage uses decals and leaves the underlying geometry intact.
Blade and plate reflections use direct lights, the skylight and screen-space
reflections. Off-screen geometry does not appear in those reflections.
The standing bank view shows both boots with the sword drawn. A stride
can take the trailing boot out of view. Fast cuts can leave
a short TAA trail, and a cuff edge can show when the wrists turn. The
elbows and breastplate retain some uneven edges from the original mesh.

The 1 km² valley has finite edges and no perimeter gameplay. Coverage counts
the pivots of saved mesh instances per 10 m cell along the meandering stream.
It does not measure visibility or uniform density. The wall and beck remain
the most densely dressed locations. In play a second layer of short grass
follows the player across the hills, excluding the immediate banks and very
steep slopes. It is populated in small batches after teleporting. Short grass
uses instances with conventional LODs and no individual ray-traced shadows.
In both locations, runtime planting removes overlapping grass clumps,
limits animated wind to the nearest 17.5 m and adjusts grass LOD distances.
Some transitions and repeated vegetation can be visible when moving quickly.
Water motion is optical. Steps and landings deflect the surface normals
in expanding rings carried downstream. There is no fluid simulation or
off-screen ray-traced reflection. No Lumen GI is enabled. Timing excludes
loading and shader warm-up. Some HighResShot captures in the editor showed
blue highlights at the waterline. They did not appear in the reviewed game
captures. A complete walk across the level, physical controller input and
the final speaker balance still need human review.

## Editing

### December playtest changes

The five saved levels already include the refit. The two forest maps
are the story and free exploration versions of Blackwater. Keep the
survey tools for the original layout. After rebuilding that layout,
apply the final passes with [apply_playtest.py](Tools/apply_playtest.py)
in a fresh editor session with a clean working copy and the current
FellwaterEditor modules.

- Run `node ArtSource/Drive/Finish/prepare.cjs` with Sharp available to
  recreate the texture inputs. See the [car sources](ArtSource/Drive/README.md).
- Add `-FellRefit=all -ExecutePythonScript="<project>/Tools/apply_playtest.py"`
  to the editor command line. The script saves materials and levels and
  exits. Select a subset with e.g. `-FellRefit=Sky,Moonfall`. Other steps
  are `Sedan`, `Fellwater`, `Hearth`, `GreenForest` and `Blackwater`.
  The map passes disable unmotivated lights, replace two rock scans with
  exposed undersides and fit stones against the terrain. The valley pass
  also trims the uphill wall, adds rubble at breaks and remaps the banks
  on the normal and impact terrain. The ford and impact site stay fixed.
- The new valley channel follows `Source/Fellwater/Public/FellBeck.h`.
  The shared width and centre drive the vegetation, steps and rain.
  Retain the original UV0 survey on both meshes. The editing tools
  use it to prevent a second displacement.


After reimporting scenery, run `Tools/solid_props.py` in Unreal Editor to
fit the rock and wood collisions. `Tools/brush_materials.py` installs the
vertex response from `Tools/brush_contact.hlsl` alongside the wind graphs.
Six player vectors share `MPC_GlobalWind` with the existing breeze. The
two sole positions carry pressure in alpha. The other four describe
body position, travel history, motion and facing. Run
`brush_materials.apply_herbs()` to refresh just the four plant masters.
The contact debris in `FellLeafContact.cpp` samples leaf triangles once
per mesh in the Development Editor build. A cooked build needs those mesh
buffers accessible on the CPU or equivalent saved contact points.

For a standalone Development check, append `-BrushReview` to the
windowed game command. It travels through the four locations, checks
player collision bodies and viewpoint clearance, samples capsule sweeps,
walks through the planting and attempts a boulder landing. See
`ContactReview`, `FellSolids` and `LogFellLeafContact` in the game log
and the resulting PNGs in `Saved/Screenshots`. A masked sweep means
the trace started inside geometry or another surface obscured the target.
Use `-BrushReview -BrushWalkOnly` to isolate the valley walk, landing
and final Blackwater climb without the map survey.

The four-map survey found blocking bodies on all 43,568 solid instances
checked and contact materials on the batches containing 553,280 plant
instances. All 16 viewpoint starts were clear. The walking checks cover
selected paths. See [the contact review](ROADMAP.md#plant-contact-and-solid-scenery)
for the sampled sweeps, the valley approach and the remaining terrain checks.

The level, terrain, water ribbon, vegetation instances, wall sections and
materials are saved UE assets. No Python scripts run at play time.
`Tools/topography.py` stores the surveyed profiles in metres. `Tools/dale.py`
contains layout data and editor operations. These operations rebuild groups
and can replace hand edits inside them. Work on a backup when regenerating.
The editor-only `FellwaterTools` module imports the weighted grids and creates
editable instanced mesh components. Edit the surface graphs in `/Game/Dale`.

### Moonfall source

Open `Content/Moonfall/Moonfall.umap` to edit the chapel, the individual
framing trees, the grouped ground cover, lighting, fog pockets and four
viewpoints. The surveyed terrain mesh is `/Game/Dale/SM_Moonfall`.
The **Blue hour** folder contains the main directional light, the skylight,
the portal light, diffuse fills and a layer of volumetric height fog. Twelve
local fog volumes here and three in **Atmosphere/Breaks in the weather**
follow the path, building and outer woods.
The sky has its own moving cloud and lunar projection material. Adjust
**Moon radius** and **Sky luminance** in `M_BlueHour`. The stone, earth
and grass controls are in `M_MoonfallRainwash`, derived from `M_MoonfallFooting`.
The hill is a finite clearing
surrounded by steep woodland. There is no separate quest or NPC on the trail.

The six parts in `ArtSource/Moonfall/Chapel/Chapel.blend` share a pivot
at the outer threshold. Re-export with `Tools/chapel_blender.py` in Blender
5.3, without `--new`, and reimport the affected FBX files in Unreal.
`Tools/chapel.py` binds the surface scans to the vertex colours. Use
`Interchange.FeatureFlags.Import.FBX=False` for the legacy FBX factory.
The profile and path weights are in `Tools/moonfall_survey.py`.
Run that file to generate the grid for an initial terrain import. Existing
mesh packages are retained. The level operations in `Tools/moonfall.py`,
`Tools/moonfall_wood.py` and `Tools/moonfall_materials.py` replace the
corresponding actor groups or material graphs. Back up hand edits first.

The chapel material uses fractured stone faces, surface normals at two
scales and a roughness map. Adjust **Grain strength** on the masonry
materials for the smaller pits. The stone packages keep their original
4K and 2K names so existing references remain intact. To rebuild the 8K
source mips from a fresh import, run `Tools/PrepareChapel.ps1 -UpscalerDirectory
<path>` with [Real-ESRGAN NCNN Vulkan](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0)
under PowerShell 7, then call `chapel.finish_stone(dale.ROOT/'Saved/MoonfallWork')`
in Unreal Python with the Tools directory on the module path. This processes
the full 4096 px colour input with x4plus and reduces its 16384 px output to
8192 px before blending detail into the original 8K colour photograph.
The tangent normals and roughness come directly from 8K scans. The processed
textures are stored inside Unreal packages. Playing does not require an
upscaler. Reimporting the smaller JPGs alone will reset the source mips.

### Hollow character assets

Open `Content/Dale/Hollow` in Unreal Editor 5.9. The folder contains
`SK_Hollow`, its skeleton and generated physics asset, two skin materials,
six texture maps and 16 Animation Sequences. Double-click
`Animations/A_Hollow_Gallop` to preview the four-limb run. The
`Timing` track carries the source contact and performance markers.
Green Forest spawns this character at runtime. The approach uses Stalk
and Idle, with the right arm posed to present the cube. The Hollow stays
out of the combat menu. Moonfall still uses the wight.

Open [Hollow.blend](ArtSource/Hollow/Hollow.blend) in Blender 5.3.
Press **Space** over the viewport to play or pause the 36-second
`00  All motions` reel. Use **Shift + Left Arrow** to rewind. The scene
selector at the top right also offers one loop per action. Choose
`05  Gallop` to study the knuckle-supported run from the side with
**Numpad 3**. Choose **Material Preview** to see the mottled skin.

| Scenes | Actions |
| --- | --- |
| 01–03 | Idle, Listen, Threat |
| 04–08 | Stalk, Gallop, Circle left, Circle right, Evade |
| 09–12 | Right swipe, Rising rake, Hammer fist, Pounce |
| 13–16 | Hit left, Hit right, Stagger, Death |

The scenes share two meshes, materials, a 28-bone armature and the 16
editable Actions used by the NLA reel. The locomotion cycles run in
place at 60 fps. Select the rig in a numbered scene to edit its keys.
The [portrait](ArtSource/Hollow/Hollow.png) shows the idle pose.
The design follows the [supplied reference](ArtSource/Hollow/Reference.png).
Hidden anatomy and motion are interpretations.

The FBX files, baked textures and clip metadata in
`ArtSource/Hollow/Unreal` are the reimport sources. To rebuild them,
run `blender -b ArtSource/Hollow/Hollow.blend -P Tools/hollow_export.py`
from the project root. Append `-- --clips-only` to skip the texture bake.
For the first import, `Tools/hollow.py` uses the legacy FBX factory
with `Interchange.FeatureFlags.Import.FBX=False`. Use **Reimport** on
existing assets after edits. Check timing markers if a clip changes length.

For Green Forest, run [hollow_palm.py](Tools/hollow_palm.py) in Blender
5.3 on the original Hollow scene to export `SK_HollowOffer.fbx`. It
replaces the distal part of the right hand in memory with four separate
clawed fingers. Use `Tools/hollow.py -ForestHand` in the Unreal editor
for the first import. This mesh shares the original skeleton, clips
and materials. Other encounters still use `SK_Hollow`.

### Valley and character source

- `Tools/overcast.py` sets the base daylight and cloud instance. Restore
  the low sunlight with `Tools/weather_polish.py`, then finish with the
  `Fellwater` map pass in [the refit](#december-playtest-changes). The stream
  material stores up to six overlapping disturbances in custom primitive
  data on SM_Beck. Adjust **Footfall strength** in M_Stream. The material
  code is in `Tools/water.py` and `update_stream.apply()` updates the graph.
- `Source/Fellwater/WightRagdoll.cpp` defines the masses, collision shapes
  and joint limits relative to the bind pose. The skin follows Chaos
  after each physics step. **Death** and the end of **Finish** in Blender
  remain motion studies. The game hands the fall to physics at death or
  3.54 seconds into **Finish**. The initial kneel and the grip are animated.
- The hidden **SM_HelmShadow** in the knight's Blender file comes from
  `Harness.glb`. Its pivot is the Head joint. The game uses the mesh to
  cast the helmet shadow without drawing the visor over the camera.
- Open `ArtSource/Knight/HarnessFit.blend` beside `Fellwater.blend` to see
  the visible helmet seated 6.8 cm lower on the Head bone. The assembly
  links the existing armour and adds the editable `SK_ArmingCoat` shoulder
  caps, collar, continuous torso lining, sleeves to the cuffs and breeches.
  Export the coat and Armature at 0.01
  scene scale, -Y forward, Z up, without animation or leaf bones. Run
  `Tools/knight.py -ArmingCoatOnly` with the legacy Unreal FBX importer to
  reimport only the coat using the harness skeleton and existing finishes.
- `ArtSource/Knight/KayKit.blend` retains only the motion rig and 76 actions
  from [Kay Lousberg's KayKit Adventurers 1.0](https://github.com/KayKit-Game-Assets/KayKit-Character-Pack-Adventures-1.0/tree/672074b73ba276876a19e8816ecdc5241817ab47/addons/kaykit_character_pack_adventures/Characters/gltf)
  ([CC0](https://github.com/KayKit-Game-Assets/KayKit-Character-Pack-Adventures-1.0/blob/672074b73ba276876a19e8816ecdc5241817ab47/LICENSE.txt)).
  The source was `Knight.glb`. Run `Tools/kaykit_duel.py` in that Blender
  file to export `Source/Fellwater/KitCuts.inl`. Nine actions drive the
  trial. The exporter adapts the weapon socket, shoulder turn and shield
  hand to a two-handed grip, mirrors the return and retimes the attacks.
  No KayKit character mesh or weapon is required by the game.

- Open `ArtSource/Wight/Wight.blend` in Blender 5.3. Unhide Armature and
  choose a **Wight |** action in the Action Editor. Use frames 0–270 at
  60 fps for **Finish** and enable the **Execution - first person**
  collection for the paired glove, sword and right hand. The hidden
  collection contains the nominal contact poses. The game solves the
  shoulders and wrists against the opponent at the actual distance.
  The 12 mesh parts share 48 bones. Preserve the 37 named animation tracks.
  The 11 child bones for loose fabric and metal start in the bind pose.
  `WightMotion.cpp` layers their movement and the neck wave over each
  sampled pose in Unreal. Blender previews the underlying action.
  **StrafeLeft** and **StrafeRight** loop over frames 0–60. Each covers
  72 cm with right and left contacts at frames 0 and 30. Travel drives the
  phase shared by walk, run and side steps. **Feint** spans frames 0–111
  and **DoubleCut** spans 0–126. Keep the hit beats in `FellWight.cpp`
  aligned with the blade passes at 1.08 s and 0.58/1.27 s respectively.
- Edit the fitted belt, brass rings and buckle in `ArtSource/Knight/SwordBelt.blend`.
  Export the selected mesh as `SM_SwordBelt.fbx` with the existing pivot.
  The D-ring positions in `FFellScabbard::FitHangers` and `Tools/scabbard.py`
  are measured from this pivot. Keep them aligned when moving the fittings.
  `ArtSource/Knight/Scabbard.blend` contains the paired draw preview.
  `FellDraw.inl` supplies keys for the preview and the game. Run
  `Tools/scabbard.py`'s `author(export_meshes=False)` in Blender to rebuild
  the preview library after changing those keys. Back up manual changes
  first. Append the scene named `Longsword - draw and sheathe` from the
  rebuilt library to open it in a new file. `Tools/wight_scars.py` enables
  CPU access on the wight mesh and builds missing cut materials in Unreal.
- Run Blender with the edited file and `--background --python Tools/wight_export.py`
  from the project root to export the bind FBX and resample the Actions
  into `Content/WightMotion/Actions.bin`. The UE pose component reads
  those tracks on spawn. Use **Respawn Enemy** to load edited tracks.
  `Tools/wight_motion.py` contains the body poses and the exporter.
  `Tools/knight_finish.py` builds the legacy `SK_Reach` glove and paired preview
  from `FellFinish.inl`. Use `Tools/wight.py` with the same commandlet flags
  as `Tools/knight.py` below to create missing packages. The importer
  assigns the wight material slots. Add `-RefitWight` to reimport the FBX,
  rebuild the tissue and rag materials and retain CPU access for sword hits.
  Reimport edited textures from the Content Browser.
- Run `Tools/blade_blood.py` with the Unreal Python commandlet after the
  knight materials exist to create the three player sword finishes.
  `BladeFilm.cpp` supplies a 64 × 1024 transient texture in blade space.
  The film uses eight samples per centimetre from the guard.
- To rebuild the blood transfer mask, run `Tools/PrepareBlood.ps1
  -UpscalerDirectory <Real-ESRGAN folder>`. ImageGen supplied the grayscale
  `ArtSource/Wight/BloodTransfer.png`. Real-ESRGAN x4plus adds detail before
  the script resizes the result to 4096 × 4096 for mip streaming. Reimport
  `BloodTransfer4K` if the asset already exists. Run `Tools/wight_fx.py`
  via the Unreal Python commandlet with `-RefreshBlood` to rebuild the two
  blood shaders. This leaves the spark material alone.
- `ArtSource/Knight/Fellwater.blend` contains the original sword study.
  The five cuts and riposte use 100 fps. Keep the grip and torso keys
  in `Source/Fellwater/FellCuts.inl` in sync with the study. The eight
  columns are frame, three coordinates in cm, elevation, yaw, edge
  rotation and torso turn in degrees. `FellSword.cpp` sets the guard,
  carry and timing. `FellHarness.cpp` fits the two wrists and solves
  the arms and legs. The five-slot exporter `Tools/sword_cuts.py`
  belongs to the later rig and cannot export this study.
  The game retains the mirrored `SK_Gauntlet` hands from `Cast.blend`
  and the existing armour. See `Harness.glb` for the full model.
- For `SM_Longsword.fbx`, export evaluated copies of the **Longsword**
  collection in guard space. Strip the grip parent and the 14.1 cm Z offset
  from the copies. Join with **Bilateral fuller** active, triangulate faces
  with more than four corners and export with −Y forward and Z up. UV0
  carries the tiled finish. UV1 (**Grain**) assigns a separate band to
  each side of the blade. Keep the Edge, Steel and Fuller slots for the
  dynamic film.
- To regenerate the blade grain from Metal 009, run
  `Tools/PrepareLongsword.ps1 -UpscalerDirectory <Real-ESRGAN folder>`.
  Real-ESRGAN x4plus enlarges a 2048 × 512 strip to 8192 × 2048.
  **Fine polish** blends 12.5% of the enhanced colour into the steel.
  The normal and roughness maps retain their original direction. Run
  `Tools/knight.py` with `-RebuildSword` and the commandlet flags below
  to replace the mesh, grain map, blade finishes, iron and grip cord.
  This also refreshes the three blood film graphs. Back up any manual
  edits to these assets first.
- The ready-to-use assets live under `/Game/Dale/Knight`. To recreate missing
  packages, run `Tools/knight.py` with the Unreal Python commandlet,
  `-AllowCommandletRendering` and
  `-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False`.
  Existing materials are preserved by default. Reimport changed files in the
  Content Browser. The optional `-RebuildPlate` flag replaces the graphs of
  M_Harness and M_Charcoal, enables their trim materials for skeletal meshes
  and reassigns the armour slots. Back up hand-edited graphs first.
- Adjust Anthracite on M_Harness and Tint on M_Charcoal to tune the plate
  colour. Exposed steel and Scratch roughness control the wear. On the body,
  the original metallic mask keeps these marks off cloth and leather.
- `Tools/highlands.py` holds the ridgeline and grove layout, the outlying
  banks and the groundcover binding. In the editor, `highlands.audit()`
  samples the actual placed instances into `Saved/Profiling/FellCoverage.csv`.
- `Tools/ground.py` authors the pasture base. Adjust Exposed soil and
  Scree relief on the active `M_DaleRainwash`. `Tools/breeze.py` binds the tree materials to
  MPC_GlobalWind and sets per-family animation distances.
- `ArtSource/Wildlife/Meadow.blend` holds the original folded leaf, butterfly
  and mayfly meshes. The four FBX parts use centimetres and vertex colours.
  For a new export, centre each part on its local pivot before exporting.
  The FBX wing extends along negative Y after import into Unreal.
  `Tools/wildlife.py` imports and places the actors. Select a group in
  **Meadow life** to tune Count, Radius or Seed in the Details panel.

## Surface resolution

The additional scans in `ArtSource/Footing` use 4K colour maps, 4K DirectX
normals and 2K surface or leaf masks. To prepare missing files, run
`Tools/PrepareFooting.ps1 -UpscalerDirectory <Real-ESRGAN folder>` in
PowerShell 7. It verifies the Poly Haven downloads, wraps the 2K diffuse
tiles for x4plus inference and filters the result to 4K. Normal and mask
maps retain the original scan data.

The terrain overrides `M_DaleRainwash`, `M_MoonfallRainwash` and
`M_HearthRainwash` in `Content/Footing` keep the original terrain graphs.
Adjust **LeafCover**, **ShaleCover** and **Damp** on each material.
The near layer fades between 16 and 49 metres. Wet patches darken the soil
and soften the normal map where the surface holds water. They follow the
stream bank, the woodland track and the wheel ruts respectively.

To install in a clean copy, run `Tools/footing.py` in Unreal after the terrain
and wind passes. It opens and saves the valley, chapel and Hearth maps, reuses existing Footing
materials and replaces its own tagged drifts and verge groups. Reimport
changed textures in the editor. Run `Tools/night_sky.py` to rebuild the two
sky graphs. The runtime light modulation is in `FellMoonlight.cpp`.

To rebuild the base weather and planting, open each of the three levels in
Unreal Editor, run `Tools/weather_polish.py`, inspect the viewport and save.
Then run the [final refit](#december-playtest-changes) on the affected maps.
The weather pass alone restores the old outdoor fills and glowing mist.
For lighting alone use `-FellRefit=FellwaterLight,MoonfallLight,HearthLight`.

The base pass updates the level lights and post-process volume, assigns the
Rainwash material and replaces its own tagged actors. Back up hand edits
to these groups first. The individual placements are in `Tools/beck_banks.py`,
`Tools/chapel_banks.py` and `Tools/village_banks.py`. The existing
`FValeMist` code animates tagged movable fog volumes in play.

In Hearth the same pass calls `hearth_canopy.install()` for the oak
material and `hearth.glazing()` for the windows. The latter adds the
window LOD to a single-LOD Cottage import. It checks the frame dimensions
and triangle count against `Tools/hearth_blender.py` before saving.
The full mesh remains LOD 0. Run `/Game/Hearth/Hearth -game -HearthReview`
to compare the fixed view in `Hearth.png`, `HearthTemporalA.png` and
`HearthTemporalB.png` under `Saved/Screenshots`. The review returns to the
overlook after visiting the ascent and gate. Check `BlackspireStone.png`
and `BlackspireVale.png` for close and reverse views. Inspect the damaged
buttress in `BlackspireBreach.png`, then compare `HearthNorth.png`,
`HearthSouth.png`, `HearthCastleSlope.png` and `HearthFarRidge.png`
for gaps on the outer slopes. The sword sheds leaves
or needles on branch contact and can lodge in the trunk. The log reports
`TreeContactReview` for separate trunk and branch traces. Use
`/Game/Moonfall/Moonfall?Story -game -StoryReview` to check the closed door
and encounter. Add `-ExitAfterReview` to either review for automatic exit.

Run `/Game/Hearth/Hearth -game -ShadowReview` in Development to check the
knight's stance. The game steps back onto the road, looks down, draws the
sword and sheathes it again. It saves `HearthShadow.png`, `HearthDrawn.png`
and `HearthStowed.png` in `Saved/Screenshots`. The side view in
`HearthHangers.png` shows both straps. The last frame, `HearthBelt.png`,
shows the belt from the player's perspective before the review exits.

For the village lighting and transition check, launch the Development
Editor with `/Game/Dale/Fellwater -game -LeafReview -windowed -ResX=2560 -ResY=1440 -ForceRes`.
The route selects Hearth from the title, looks towards the moonlit trees
and church, cuts a spruce branch and follows the debris. See `Leaf*.png`
in `Saved/Screenshots` and the `LeafReview` log entries. The flash check
samples a 960 × 8 strip of the SDR back buffer. It flags isolated changes
in the mean green channel above 8 levels out of 255 when the adjacent
frames agree within 3. Small local changes can escape this check. Add
`-LeafMenuShots` for title and location screenshots only when reviewing
the artwork. Slate draws an extra frame for each of those captures.

Run `/Game/Hearth/Hearth -game -RunReview` for the movement check. It
records both elbow ranges with the sword sheathed and drawn, captures
the downward view and side profile, uses **Unstuck**, then leaves
and revisits the first tracks. The final jump checks that the knight
can land below Blackspire without a safety return. See `Run*.png` in
`Saved/Screenshots` and the `RunReview` entries in the game log.

The 100 maps listed in `Tools/surfaces.csv` are stored in their original
packages. Asset names such as `tree_small_02_diff_1k` are stable references.
The trunk now uses 8192 px colour and normal maps. Its branches, leaves
and leaf cutout use 4096 px maps. Particle and wind data, pivot lookup
tables and utility textures retain their original sampling grids.

Ten stone, wall and gravel textures had lower per-asset size limits.
The shared bank stones can now stream 4096 px colour, normal and roughness
maps. Three larger rocks also have 4096 px packed maps. The wall and
stony ground can use 8192 px colour and normal maps.

The editor imports higher resolution Poly Haven tree scans and blends
Real-ESRGAN detail into 32 colour maps. The model runs on 1K or 2K inputs.
For existing 4K scans the model supplies a secondary layer over a Lanczos
upscale of the original. Alpha comes from the source. Normal maps and
packed channels use a separate non-neural path, with normalisation enabled
on the normal maps. The streaming pool is 4096 MB. Distant objects use
smaller mips and memory pressure can reduce the resident resolution.

The ready-to-play assets need no external upscaler. To regenerate from
the original packages in a separate working copy, run `Tools/surfaces.py`
in the Unreal Python commandlet with `-ExportSurfaces`, then use PowerShell 7
to run `Tools/PrepareSurfaces.ps1 -UpscalerDirectory <path>` with the Windows
Real-ESRGAN NCNN Vulkan distribution. This downloads the original tree maps
and writes temporary files under `Saved/Definition`. Run the same commandlet
with `-ApplySurfaces` to replace the source mips. The editor module backs up
the original packages under `Saved/OriginalSurfaces`. Maps at the target
size skip resampling. The apply step also clears old size limits on stone
maps even if the source already has the requested dimensions.
Reimporting directly from the low-resolution art sources resets these maps.

## Asset sources

- [Brown Mud Leaves 01](https://polyhaven.com/a/brown_mud_leaves_01) and
  [Rock Ground 02](https://polyhaven.com/a/rock_ground_02) by Rob Tuytel,
  [Leafy Grass](https://polyhaven.com/a/leafy_grass) by Charlotte Baglioni.
  All three scans are [CC0 from Poly Haven](https://polyhaven.com/license).

- [Cast.blend](ArtSource/Knight/Cast.blend) opens in **Fellwater | Hand workshop**.
  Its Pose Mode asset shelf has 24 reusable poses. The first 20 have
  previews. The last four wrap the longsword with the hilt at 0, 15 and 30
  degrees across the palm and with a loosened grip. To pin a
  finger, show overlays, enter Object Mode and select the corresponding
  **IK | Index**, **IK | Thumb** or other target. Move it and raise its
  **Contact** custom property from 0 to 1. The controls belong to the study
  rig. Transfer final rotations to the production actions before export.
  Keep the custom joint names, local axes and longsword pose names used by
  `Tools/cast_hand.py`.
  [Hand Posing 0.1.1](https://extensions.blender.org/add-ons/hand-posing/)
  needs standard Rigify controls. [AutoGrip 1.21](https://github.com/Jetpack-Crow/autogrip/tree/7fc9a68a160cc350d6278b1e395fe518356363f4)
  has no matching preset and its setup uses bone layers removed in Blender 4.0.
  Neither add-on is required for the workshop or export.

  The **Anatomy** collection contains the original hand section from
  [MakeHuman hm08](https://github.com/makehumancommunity/mpfb2/blob/30c159e4632ce72a6c0c6ec9650987cf432608cc/src/mpfb/data/3dobjs/base.obj)
  by Data Collection AB, Joel Palmius and Jonas Hauquier, released under
  [CC0 1.0](https://github.com/makehumancommunity/mpfb2/blob/30c159e4632ce72a6c0c6ec9650987cf432608cc/LICENSE.ASSETS.md).
  The articulated leather lining adapts that topology to the existing plate
  and cuff. Four metacarpals, fifteen finger joints and the `PalmCup` and
  `ThumbFold` corrective shapes preserve volume without scaling fingers.
  `GripPalm` and `GripSlant` press the palm against a hilt that lies
  straight or diagonally across it.
  Each of the 15 finger plates follows its own joint. Eleven small brass
  rivets sit on the backs of the plates, including three along the thumb.
  The running grip uses refitted plate ends, including a wider return on
  the index finger facing the thumb. The leather contact pads, bone weights
  and corrective shape deltas are unchanged.
  The thumb has three overlapping curved plates. The rounded cap ends
  inside the edge of the leather. The leather and metal taper together
  from the thumb base. The thumb settles lower as the cube floats free.
  If you change
  the fingertip geometry, update the IK target in the workshop and the
  matching pad and edge coordinates in `FellGripContact.cpp`.
  **Fellwater | Left-handed casting** contains the fire socket and throw.
  Frame 240 (`Torch return`) holds the
  open-hand pose used after lighting the wick, outside the throw range.
  The **Fellwater | Cube pickup** scene shares the same mesh and armature.
  It links the bevelled mirror from `ArtSource/Moonfall/Chapel/Mirror.blend`.
  Edit **Grip pivot** to change the lift and turn. **Cube hand** holds the
  wrist offset and the individual finger curves. At 100 fps the glove
  closes at frame 84, leaves the ground at 106 and releases the mirror
  at 382. The pose at frame 460 uses thumb opposition and palm rotation.
  Proportion references include the
  [hand measurements in Hsiao et al.](https://pmc.ncbi.nlm.nih.gov/articles/PMC4681492/)
  and the [Fitzwilliam Museum gauntlets](https://data.fitzmuseum.cam.ac.uk/id/object/18202).
  `FellGripContact.cpp` adjusts the authored poses to two measured grip
  radii, cube edges and the door plane. New props need a pose and a surface
  description. `FellHandMotion.h` controls breathing and relaxed finger drift.
  Run `Tools/cast_hand.py` from Blender in Object Mode to export
  `ArtSource/Knight/SK_Gauntlet.fbx`, `FellCastHand.inl`,
  `FellTorchPalm.inl`, `FellCubeHand.inl` and `FellGripHand.inl`. For mesh
  changes, run `Tools/import_hand.py` with the same legacy FBX commandlet flags as
  `Tools/knight.py` after installing the knight materials. Rebuild FellwaterEditor.
- The two 4K flipbooks use real flame footage from
  [Feuer.webm](https://commons.wikimedia.org/wiki/File:Feuer.webm)
  by Brützlschnätz, cropped and tiled under
  [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
  See [fire sources and import instructions](ArtSource/Fire/README.md)
  for the texture licence, Megascans ash and six Sound effects.

- Moonfall Chapel was modelled with the Blender API from the supplied
  composition. The interior, wooded perimeter and views outside that frame
  are original extensions. The level reuses the valley vegetation, sound
  recordings and ground scans. [Rock 01](https://polyhaven.com/a/rock_01) by
  Rob Tuytel supplies the chapel's stone colour, DirectX normal and roughness
  maps. The Blackwater rain sky uses the tonemapped panorama from
  [Kloofendal 48d Partly Cloudy (Pure Sky)](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky)
  for moving cloud density. Both are [Poly Haven CC0 assets](https://polyhaven.com/license).
  The lunar colour map is from the [NASA Goddard Scientific Visualization
  Studio CGI Moon Kit](https://svs.gsfc.nasa.gov/4720), Ernie Wright,
  LRO/LROC. See [NASA media guidelines](https://www.nasa.gov/nasa-brand-center/images-and-media/).

The short-edge counter and attack timing are original poses. Motion
references include [Kingdom Come's longsword combinations](https://www.youtube.com/watch?v=3Ym1lgFdx8U&t=13s)
and [Torn Banner's combat discussion](https://chivalry2.com/2022/03/24/advanced-combat-twitch-stream-recap/).
The five revised cuts use the knight's existing rig. Reference material
for the first-person view includes the following sources.

- [Triternion's Alpha 17 notes](https://steamcommunity.com/groups/mordhau/announcements/detail/1702811255256201835)
  and [Mordhau's melee dev blog](https://www.youtube.com/watch?v=p-B4AwgArwA).
  The load should show the arms and lead smoothly into the swing.
- [Chivalry 2's combat guide](https://www.youtube.com/watch?v=p9KY53GJTLs)
  and [alternate overhead hitbox correction](https://chivalry2.com/2023/06/06/chivalry-2-hotfix-2-8-2/).
  Review both directions of a chain against the moving edge.
- [Warhorse's Kingdom Come: Deliverance II gameplay showcase](https://www.youtube.com/watch?v=lPN_yQkvW8M)
  and [combat notes](https://www.deepsilver.com/games/kingdom-come-deliverance-ii/news/patch-12).
  Check that a change of guard leaves the opponent in view.
- [Raphael Colantonio's Dark Messiah presentation](https://media.gdcvault.com/gdc07/slides/S3736i1.pdf#page=14),
  slides 14–15 and 26–27. Telegraph intent before the active sweep and
  let the first valid contact drive the response.

No character, animation or weapon data from these games is included.

- [Alegreya and Alegreya SC](https://github.com/huertatipografica/Alegreya/tree/d5e2cdc60dfba9c9645a59a1c3b07243cc868013/fonts/ttf)
  by Juan Pablo del Peral for Huerta Tipográfica supply the menu and HUD
  fonts. The four original TTFs, type notes and SIL Open Font License 1.1
  are in `Content/MenuFonts/Alegreya`. The former Cormorant Garamond face
  and its licence remain in `Content/MenuFonts`.
- The wordmark, egret emblem, selection and menu icons are editable SVGs
  in `Content/Interface` and `Content/Interface/Marks`. Slate reads them
  directly. The three views in `Content/Interface/Views` are captures from
  this project. Additional HUD sources are in `ArtSource/Interface/Canvas`.
  After editing HUD artwork, run `node Tools/interface_art.cjs` from the
  project root with `@resvg/resvg-js` 2.6.2 available to Node to refresh
  `Content/Interface/Canvas`. Neither Node nor resvg is required to play.

- The masked wight was modelled in Blender with custom mesh profiles and
  animation curves based on the supplied front illustration in
  `ArtSource/Wight/Reference.png`. The reverse side and hidden surfaces
  are interpretations. Rights to redistribute the illustration or its
  design have not been established. ImageGen supplied the Sinew and Patina
  base textures. Real-ESRGAN x4plus upscaled both, then they were resized
  to 4096 × 4096 for mip streaming. The materials reuse the knight's
  scratches, steel and leather detail maps. ImageGen also supplied
  `ArtSource/Wight/Dermis.png`. The tissue shaders estimate fine relief
  from this colour map. Separate meshes define the torn edges, clots,
  exposed vessels and tendon insertions.
- Sound supplied the original breathing, alert snarl and execution scream
  under `ArtSource/Wight/Audio`. The editor imports mono copies. The wight
  uses positional audio for its voice, movement, attacks and impacts.

- [Gothic plate armour](https://vibeassets.io/a/lvj49vzlzd), CC0,
  Meshy 7.1 source from vibeassets. Adapted in Blender for first person.
  The longsword, gripping gauntlet and fitted vambraces were modelled
  specifically for Fellwater with custom profiles via the Blender API.
  The 2048 px body colour atlas (`Harness_1.jpeg`) was upscaled with
  [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan)
  (realesrgan-x4plus, tile size 256) and reduced to `Harness_Color4K.png`
  at 4096 px for the base import. The surface pass upgrades this package
  to 8192 px and the body normal and packed surface maps to 4096 px.
- The grip and turned quillon tips draw on the Wallace Collection's
  [Milanese A471](https://wallacelive.wallacecollection.org/eMP/eMuseumPlus?module=collection&objectId=60964&service=ExternalInterface).
  The fluting and brass mark draw on the German
  [A469](https://wallacelive.wallacecollection.org/eMP/eMuseumPlus?module=collection&objectId=60962&service=ExternalInterface).
  The slight return of the guard follows the
  [hand-and-a-half sword at The Met](https://www.metmuseum.org/art/collection/search/27966).
  The model keeps Fellwater’s scabbard, hand spacing and sun emblem.
  No museum images or meshes are included.
- [Scratches 005](https://ambientcg.com/a/Scratches005) by ambientCG, CC0.
  The mask varies colour and roughness on the armour, gauntlets, blade and hilt.
- [Metal 009](https://ambientcg.com/a/Metal009) by ambientCG and
  [Brown Leather](https://polyhaven.com/a/brown_leather) by Rob Tuytel,
  Poly Haven. Both CC0. Material graphs use DirectX normals for these
  surfaces and invert the green channel on the original glTF body normal.
- The ten user-supplied sword MP3s are in `ArtSource/Knight/Audio/Combat/Source`.
  Their twelve edits are mono 48 kHz, 16-bit WAVs in the parent folder.
  Run `python Tools/sword_audio.py` with FFmpeg on PATH to rebuild them.
  Run `Tools/knight.py` in the Unreal Python commandlet with
  `-SwordAudioOnly` to reimport those Sound Waves into `/Game/Dale/Knight`.
  The importer uses inline PCM for these short clips (about 601 KiB total).
  The edits separate impacts from the baked-in swings, shape the metal
  transients and split withdrawal from penetration. Confirm redistribution
  rights for the supplied recordings before publishing them.
- Sound supplied the original sword recordings in `ArtSource/Knight/Audio`.
  `Cut.wav` still plays on heavy swings, execution strokes and enemy swings.
- [Medieval Village Megascans Sample](https://www.fab.com/listings/2e11a225-a6ea-4781-a3e1-fe975b461894)
  by Quixel Megascans, from the local UE content library. Includes Mossy Stone
  Wall C, Icelandic rocks, Hovs Beach Rock, mossy stones, plants, ground
  textures and PN Interactive Spruce Forest assets. Blackwater also uses the
  sample's fallen fir, broken pine, forest roots, mossy banks and logs, moss
  clusters, dead branches, ivy and additional spruce variants. The trail and
  cloud materials use the existing Poly Haven scans and panorama credited here.
- Frostscape and MW Landscape Auto Material from the local UE asset collection
  supply grass patches and bushes with their original material dependencies.
- [Tree Small 02](https://polyhaven.com/a/tree_small_02) by Poly Haven,
  [CC0](https://polyhaven.com/license). Source FBX and textures are preserved
  under `ArtSource/TreeSmall02`. The import settings are in `Tools/broadleaf.py`.
- Unreal Engine content supplies atmospheric clouds and the water normal map.
- Sound generated the 24 environment, movement and menu recordings under
  `ArtSource/Audio`. The 69 game assets are in `/Game/Dale/Audio`.
  To re-edit the loops and individual cues, adjust the cuts in
  `Tools/foley.py`, run it with Python 3 and reimport the WAVs from
  `Saved/Work/Audio` with `dale.sound_waves(focus_after=False)` in the
  editor's Python console with `Tools` on the import path. The six loop
  flags are set on import. Use `--steps-only` for the 19 armour, soil and
  leaf cues or `--menu-only` for the five paper and clasp cues. The editor
  imports every WAV currently in that work folder. Mix levels and distance curves are in
  `Source/Fellwater/FellSoundscape.cpp`.

Use the assets under the terms of the original acquisitions. Public
repository access does not grant redistribution rights to third-party
assets, supplied artwork or recordings. Check the individual source notes
before reusing or distributing them. The Windows playtest contains cooked
game content.
