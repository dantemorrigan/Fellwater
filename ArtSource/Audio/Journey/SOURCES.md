# Journey sound recordings

The sources in the table below are Freesound's high-quality Ogg Vorbis
previews. The author marked each linked recording [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The links identify the individual takes and the creators. All times and
edits are reproducible from the local files with [mix.py](mix.py).

| Local take | Creator and recording | Edit in Fellwater |
| --- | --- | --- |
| Engine.ogg | Dmitry_mansurev64 · [Sedan engine loop](https://freesound.org/people/Dmitry_mansurev64/sounds/748027/) | Motor layer |
| Road.ogg | AndrewAlexander · [car_atspeed_loop.wav](https://freesound.org/people/AndrewAlexander/sounds/369045/) | Filtered road noise inside the cabin |
| Ignition.ogg | Caitlin_100 · [Turning off engine & removing the car key](https://freesound.org/people/Caitlin_100/sounds/384412/) | Key turn and removal |
| Stop.ogg | Dmitry_mansurev64 · [Car turn off sound](https://freesound.org/people/Dmitry_mansurev64/sounds/747927/) | Motor wind-down under the key turn |
| Open.ogg | AndrewAlexander · [car_door_open.wav](https://freesound.org/people/AndrewAlexander/sounds/369050/) | Interior door release |
| Shut.ogg | AndrewAlexander · [car_door_close.wav](https://freesound.org/people/AndrewAlexander/sounds/369051/) | Shortened and lowered slightly in pitch |
| Crow.ogg | nigelcoop · [crow.wav](https://freesound.org/people/nigelcoop/sounds/75162/) | Three staggered passes of the call, panned across the trail |
| Flock.ogg | TRP · [121003 Pigeon flock fly away, wing flaps, Toronto.wav](https://freesound.org/people/TRP/sounds/616623/) | Layered wing beats under the crow calls |
| Click.ogg | Rudmer_Rotteveel · [Small_Flashlight_Click_on_01.wav](https://freesound.org/people/Rudmer_Rotteveel/sounds/457458/) | Flashlight switch |
| Heart.ogg | under_the_hood · [Real heartbeat sound fastest](https://freesound.org/people/under_the_hood/sounds/455440/) | 10.4-second swell with a gradual increase in pulse rate |
| Breath.ogg | Sheyvan (Jakob Jenderek) · [Human Breathing Exhausted Panicked](https://freesound.org/people/Sheyvan/sounds/831389/) | Five isolated catches of breath separated by pauses |

## Rebuilding the edits

For the cottage bolt, run [bolt.py](bolt.py) with Python and NumPy. It
mixes the existing `HitWood`, `BladeStow` and `HitPlate` takes from
`ArtSource/Knight/Audio/Combat` into one mono 48 kHz knock. The iron
strikes the keeper twice after the wood takes the initial weight.

Run `mix.py` with Python and NumPy. Pass the full path to libsndfile as
its first argument. On Windows the UE installation provides
`Engine/Binaries/ThirdParty/libsndfile/Win64/libsndfile-1.dll`.
The script writes 48 kHz, 16-bit PCM files to `Content/JourneyAudio`.
The engine and road share a 15-second loop with a 710 ms crossfade.
The flock is stereo. The remaining cues are mono.

The game reads the edited WAVs from its staged files and plays their
recorded samples through the Unreal audio mixer. Source Ogg files,
Python and libsndfile are only needed to revise the edits.

See [Highway foley](Road/SOURCES.md) for the two additional CC0
recordings of gravel and the vehicle suspension.

## Original Sound cues

The 3.2-second stereo cue `Content/JourneyAudio/Forewarning.wav` was
generated for the roadside encounter with OpenAI Sound. It combines a
bowed bass swell and a detuned glass overtone. The game attenuates the
engine during the glance without changing the drive clock.

The 5.7-second stereo cue `Content/JourneyAudio/Dread.wav` is an original
Sound swell for the first glimpse of the Hollow. DrawnIn and Weight are
short edits of the two original cues. The first mixes an accelerating
rise with a reversed tail. The second combines the two low registers
under the lifting bar at Blackspire.

Sound also supplied the isolated Growl, Tread, Twig and Brush effects in this
folder. Run [foley.py](foley.py) with NumPy to trim and fold these
recordings to mono at 48 kHz and recreate the two short stereo edits. The Hollow's contacts trigger individual
positional sounds at the footfalls. The voice and music of the previous
encounters are unchanged.
