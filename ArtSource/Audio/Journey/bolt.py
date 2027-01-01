"""One bolted-door knock, using the existing knight's wood and iron foley."""
from pathlib import Path
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[3]
mix = np.zeros(48000)


def layer(take, at, pitch, level, start=0.):
    path = ROOT / 'ArtSource/Knight/Audio/Combat' / (take + '.wav')
    with wave.open(str(path)) as source:
        assert source.getparams()[:3] == (1, 2, 48000)
        source.setpos(round(start * 48000))
        raw = np.frombuffer(source.readframes(source.getnframes()), '<i2')
    offset = round(at * 48000)
    pos = np.arange(len(mix) - offset) * pitch
    voice = np.interp(pos, np.arange(len(raw)), raw, right=0.)
    voice[:96] *= np.linspace(0, 1, 96)
    mix[offset:] += level * voice


# The oak takes the weight, then the bolt hits the keeper and rebounds.
layer('HitWood', 0., .72, .90)
layer('BladeStow', .027, .78, .47, .075)
layer('HitPlate', .082, .63, .68)
layer('HitPlate', .177, .86, .32)
with wave.open(str(ROOT / 'Content/JourneyAudio/Bolt.wav'), 'wb') as out:
    out.setparams((1, 2, 48000, 0, 'NONE', ''))
    out.writeframes((mix * (26200 / abs(mix).max())).astype('<i2').tobytes())
