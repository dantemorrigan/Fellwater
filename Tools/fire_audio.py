"""Cut the two original Sound recordings into mono 48 kHz fire effects."""

from array import array
from math import cos, exp, log10, pi, sin, sqrt, tanh
from pathlib import Path
import wave


ROOT = Path(__file__).resolve().parents[1] / 'ArtSource/Fire/Audio'
RATE = 48000


def read(name):
    with wave.open(str(ROOT / 'Source' / (name + '.wav')), 'rb') as file:
        assert file.getparams()[:3] == (2, 2, RATE)
        pcm = array('h', file.readframes(file.getnframes()))
    return [(l + r) / 65536 for l, r in zip(pcm[::2], pcm[1::2])]


def cut(source, start_ms, end_ms, attack=3, release=40):
    data = source[start_ms * 48:end_ms * 48]
    last = len(data) - 1
    return [x * min(1, i / (48 * attack), (last - i) / (48 * release))
            for i, x in enumerate(data)]


def flame_loop(torch):
    # Give the continuous flame more weight below the sharp crackles.
    alpha = 1 - exp(-2 * pi * 280 / RATE)
    bass = 0.
    bed = []
    for x in torch[48 * 1420:48 * 7030]:
        bass += alpha * (x - bass)
        bed.append(tanh(12 * (x + 3.2 * bass)))

    # Fold the first 610 ms under the end. The next sample after this blend
    # is the first sample of the loop, including its original waveform slope.
    length = 5 * RATE
    overlap = len(bed) - length
    for i in range(overlap):
        angle = .5 * pi * i / (overlap - 1)
        bed[length + i] = bed[length + i] * cos(angle) + bed[i] * sin(angle)
    return bed[overlap:]


def write(name, data, peak_db):
    gain = 32767 * 10 ** (peak_db / 20) / max(map(abs, data))
    pcm = array('h', (round(x * gain) for x in data))
    with wave.open(str(ROOT / (name + '.wav')), 'wb') as file:
        file.setparams((1, 2, RATE, 0, 'NONE', 'NONE'))
        file.writeframes(pcm.tobytes())
    rms = sqrt(sum(x * x for x in pcm) / len(pcm)) / 32768
    print(f'{name:12} {len(pcm)/RATE:.3f}s  peak {peak_db:.1f}  RMS {20*log10(rms):.1f} dBFS')


def edit():
    actions = read('Gestures')
    loop = flame_loop(read('Torch'))
    write('Spark', cut(actions, 490, 840), -4)
    write('Flame', loop, -5)
    write('Kindle', cut(actions, 1930, 3130, 8, 145), -6)
    # Keep an ember tail on the projectile after the hand loop falls silent.
    wind = cut(actions, 4760, 5760, 16, 90)
    tail = cut(loop, 810, 1810, 130, 510)
    write('Throw', [a + .27 * b for a, b in zip(wind, tail)], -5)
    write('Impact', cut(actions, 6820, 10100, 2, 280), -3.5)
    write('Extinguish', cut(actions, 10500, 11050), -6)


if __name__ == '__main__':
    edit()
