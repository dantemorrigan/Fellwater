# Rowan, the shepherd

Rowan is a separate character for Shepherd's Lane. Open `Rowan.blend`
in Blender 5.3. Leave the six adjacent JPEG maps beside the file.

## Source material

Both Grab3D assets and their texture maps are released under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The original meshes are AI-assisted, with cleanup in Blender. The
villager's original rig and two locomotion clips came with the download.

- [Medieval Villager](https://grab3d.com/models/characters/medieval-villager/),
  [rigged GLB](https://grab3d.com/dl/medieval-villager-rigged/medieval-villager-rigged.glb).
  SHA-256 `c7e547bdf9da3e770f8b89b25ef78ff241601678f08ba487ce374f02aac57c2d`.
  The tunic, pouch, boots and hands use the 2048² atlas.
- [Fisherman](https://grab3d.com/models/characters/fisherman/),
  [detailed GLB](https://grab3d.com/dl/fisherman/fisherman.glb).
  SHA-256 `01c193c4302c979fce8d5d21e4742d0262cc928c8a716face251eb010ac5d1c4`.
  The head, beard and cap use the original 4096² atlas.

The fitted character has smaller hands, a folded neckcloth, adjusted boot
heights and a refitted head with intact ears. Each eye has a separate bone
and a curved corneal surface. The Blender eye material previews the iris
placement. The Unreal material adds radial fibres, a limbal ring and small
vessels. The cloth and leather materials use the project's Coachwork maps.
Only the tunic is reduced for export. Keep the face topology unchanged.

## Motion and voice

- Run `Tools/export_rowan.py` with the saved Blender file active. Keep the
  24 fps actions Idle, walk, run, Flinch, Fall, Speak, Wary and Relieved
  together. This writes the bind mesh `SK_Rowan.fbx` and the local pose
  deltas in `Content/Forest/Rowan.bin`. Keep the original rig scale of 0.01.
- The nine English NPC responses in `Voice/` are original synthetic
  performances made with OpenAI Sound for this test. They use one voice
  in mono PCM16 at 48 kHz. The player replies are text only.
  After editing a WAV, run `python Tools/rowan_speech.py` and then
  `python Tools/rowan_visemes.py path/to/rhubarb.exe` with
  [Rhubarb Lip Sync 1.14.0](https://github.com/DanielSWolf/rhubarb-lip-sync/releases/tag/v1.14.0)
  (MIT). It runs offline for authoring. The per-take contact and vowel
  corrections apply only to matching audio. Review them for any new take.
- Keep `RowanSpeech.csv` and `RowanVisemes.csv` together in `Content/Forest`.
  At 24 Hz they store loudness and mouth cues for each line. The audio
  clock drives lip shapes and the jaw between frames 0 and 22 of Speak.
  The Face mesh carries 17 relative shape keys for articulation, eyelids,
  cheeks and brows. The L pose shapes the lips. There is no tongue rig.
  Eye tracking, blinking and emotional reactions run in `RowanFace.cpp`.
- Use the editor with `-ExecutePythonScript=<project>/Tools/import_rowan.py`
  and `-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False`.
  It creates missing assets and the lane only when absent. Use `-RefitRowan`
  for a mesh replacement, `-RebuildRowanMaterials` for the seven material
  graphs. Reimport changed textures and WAVs in the Content Browser.
  The playable map is `/Game/Lab/NPCRoom`. Rowan spawns at Play time.
