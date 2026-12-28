# Fire textures and sound

Both colour atlases are adaptations of [Feuer.webm](https://commons.wikimedia.org/wiki/File:Feuer.webm)
by [Brützlschnätz](https://commons.wikimedia.org/wiki/User:Br%C3%BCtzlschn%C3%A4tz).
The two PNGs and their imported texture equivalents are licensed under
[Creative Commons Attribution-ShareAlike 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
Keep this attribution and licence with copies of the adapted textures.
The plates omit audio. Each uses 64 consecutive frames cropped above the
logs, packed left to right into an 8 × 8 grid. Each cell is 512 × 512
pixels. The complete atlas is 4096 × 4096 pixels.

To rebuild from the linked video, run these commands in this directory
with the original file next to the PNGs. FFmpeg decodes the video at its
native frame rate. The in-game material blends across the loop boundary.

```sh
ffmpeg -ss 4.12 -i Feuer.webm -an -vf "crop=512:512:694:32,tile=8x8,format=rgb24" -frames:v 1 T_Bonfire.png
ffmpeg -ss 0.2 -i Feuer.webm -an -vf "crop=512:512:708:12,tile=8x8,format=rgb24" -frames:v 1 T_Flare.png
```

The projected ash uses the albedo and opacity maps from the local
Medieval Village Megascans Sample. Those maps retain their original
licence. The six mono cues come from the two Sound recordings in
`Audio/Source`. Run `python Tools/fire_audio.py` from the project root to
repeat the edits. Only `Flame.wav` loops.

Run `Tools/fire.py` with Unreal's PythonScript commandlet and
`-AllowCommandletRendering` to rebuild the material graphs in
`/Game/Dale/Fire`. Existing audio and texture imports are kept. Use the
editor's Reimport command for changes to those source files.
