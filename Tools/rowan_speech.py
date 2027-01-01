"""Bake a 24 Hz jaw opening guide from the isolated mono shepherd lines."""
from array import array
from pathlib import Path
from math import sqrt
import wave


def opening(path):
    levels = []
    with wave.open(str(path), 'rb') as source:
        if (source.getnchannels(), source.getsampwidth(), source.getframerate()) != (1, 2, 48000):
            raise ValueError(f'Expected mono PCM16 at 48 kHz in {path}')
        while block := source.readframes(2000):
            samples = array('h', block)
            levels.append(sqrt(sum(s*s for s in samples)/len(samples)))
    # Follow vowel energy without pulling the jaw open on breaths or clicks.
    peak = max(1, sorted(levels)[int(.92*len(levels))])
    result = []
    previous = 0
    for rms in levels:
        target = min(1., max(0., rms/peak-.06)) ** .65
        previous += (.75 if target > previous else .5)*(target-previous)
        result.append(str(round(255*previous)))
    return ','.join(result+['0'])


def bake():
    root = Path(__file__).resolve().parents[1]
    lines = sorted((root/'ArtSource/Rowan/Voice').glob('Rowan*.wav'))
    if len(lines) != 9:
        raise RuntimeError('Incomplete set of shepherd lines')
    rows = [file.stem+','+opening(file) for file in lines]
    (root/'Content/Forest/RowanSpeech.csv').write_text('\n'.join(rows)+'\n', encoding='ascii')


if __name__ == '__main__':
    bake()
