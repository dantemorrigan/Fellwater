# Highway foley

Both field recordings are available under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The source files here are the high-quality Ogg Vorbis previews from Freesound.

| Local source | Recording and author | Use |
| --- | --- | --- |
| [Gravel.ogg](https://cdn.freesound.org/previews/529/529225_1138214-hq.ogg) | [Car Tires Start and Stop on Gravel Shoulder.wav](https://freesound.org/people/UnplugTheFridge/sounds/529225/) by UnplugTheFridge | Tyres leaving asphalt and rolling to a stop |
| [Springs.ogg](https://cdn.freesound.org/previews/86/86234_1188748-hq.ogg) | [Car_Suspension_Creak.aif](https://freesound.org/people/nmscher/sounds/86234/) by nmscher | Suspension flexing under a change of load |

## Editing notes

Use the mono downmix and resampling in [mix.py](../mix.py). The table
gives the cut and linear fades in seconds. The filters reduce vibration
below the wheel well and soften the sound inside the cabin.

| Cue | Start | Duration | Fade in | Fade out | Low Hz | High Hz | RMS target | Ceiling |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Gravel | 7.95 | 4.60 | 0.46 | 0.72 | 127 | 5700 | 0.085 | 0.65 |
| Springs | 0.82 | 0.56 | 0.026 | 0.091 | 96 | 4400 | 0.119 | 0.73 |

Apply gain `f² / (f² + low²) / (1 + (f / high)⁴)` to each FFT bin at
frequency `f` in Hz. After the inverse transform, normalize to the RMS
target, then soft-limit with `ceiling * tanh(sample / ceiling)`. Apply
20 ms linear fades at both ends to prevent clicks. Export to
`Content/JourneyAudio` as mono 48 kHz 16-bit PCM WAV.
