"""Edit the licensed Journey field recordings into Unreal PCM playback cues.

Run with Python and NumPy, passing UE's ThirdParty/libsndfile/Win64/libsndfile-1.dll.
See SOURCES.md for the source takes. All times here are in seconds.
"""
import ctypes as ct
from pathlib import Path
import sys
import wave

import numpy as np


HERE = Path(__file__).resolve().parent
OUTPUT = HERE.parents[2] / "Content/JourneyAudio"
RATE = 48000


def recording(name, limit=20):
    lib = ct.CDLL(sys.argv[1])
    lib.sf_open.restype = ct.c_void_p
    info = (ct.c_int * 8)()
    source = HERE / (name + ".ogg")
    handle = ct.c_void_p(lib.sf_open(str(source).encode(), 0x10, info))
    if not handle:
        raise OSError(source)
    try:
        frames, rate, channels = info[0], info[2], info[3]
        samples = np.empty((min(frames, int(limit * rate)), channels), np.float32)
        count = lib.sf_readf_float(handle, ct.c_void_p(samples.ctypes.data), ct.c_int64(len(samples)))
    finally:
        lib.sf_close(handle)
    # Keep the close sounds centred in first person. Pan the birds below.
    mono = samples[:count].mean(axis=1)
    return np.interp(np.arange(0, count, rate / RATE), np.arange(count), mono)


def cut(samples, start, duration, speed=1., fade_in=.008, fade_out=.06):
    region = samples[round(start * RATE):round((start + duration) * RATE)]
    audio = np.interp(np.arange(0, len(region), speed), np.arange(len(region)), region)
    time = np.arange(len(audio)) / RATE
    return audio * np.minimum(time / fade_in, 1) * np.minimum(time[::-1] / fade_out, 1)


def roll_off(samples, hz):
    # Ease out wind and contact mic rumble without changing transient timing.
    freq = np.fft.rfftfreq(len(samples), 1 / RATE)
    gain = freq**2 / (freq**2 + hz**2)
    return np.fft.irfft(np.fft.rfft(samples) * gain, len(samples))


def level(samples, rms):
    return samples * (rms / np.sqrt(np.mean(samples**2)))


def layer(mix, samples, start, pan=0.):
    offset = round(start * RATE)
    part = mix[offset:offset + len(samples)]
    take = samples[:len(part)]
    if part.ndim == 2:
        take = take[:, None] * np.sqrt([1. - pan, 1. + pan])
    part += take


def save(name, samples, peak):
    samples = samples * (peak / np.max(np.abs(samples)))
    with wave.open(str(OUTPUT / (name + ".wav")), "wb") as out:
        out.setparams((1 if samples.ndim == 1 else 2, 2, RATE, 0, "NONE", "NONE"))
        out.writeframes(np.rint(samples * 32767).astype("<i2").tobytes())
    print(f"{name:8s} {len(samples)/RATE:.3f}s   {10*np.log10(np.mean(samples**2)):.1f} dB RMS")


def drive():
    # Crossfade both interior recordings across the same seam. Keep the
    # tyre noise above the engine so the cabin has one clear low end.
    engine = level(roll_off(recording("Engine"), 21), .10)
    road = level(roll_off(recording("Road"), 121), .046)
    length, overlap = 15 * RATE, round(.71 * RATE)
    blend = np.linspace(0, 1, overlap)
    cabin = engine[:length+overlap] + road[:length+overlap]
    loop = cabin[:length].copy()
    loop[:overlap] = cabin[length:] * np.sqrt(1-blend) + cabin[:overlap] * np.sqrt(blend)
    save("Engine", loop, .59)

    key = np.zeros(round(1.23 * RATE))
    layer(key, cut(recording("Ignition"), .625, 1.20, fade_in=.002), 0)
    layer(key, cut(recording("Stop"), 0, .76, fade_in=.004), .045)
    save("Key", key, .75)
    save("Open", cut(recording("Open"), 0, 1.23, fade_in=.002, fade_out=.22), .72)
    save("Shut", cut(recording("Shut"), 0, .94, .95, fade_in=.002, fade_out=.21), .81)
    save("Switch", cut(recording("Click"), 0, .22, .93, fade_in=.002, fade_out=.022), .47)


def woodland():
    birds = np.zeros((round(4.75 * RATE), 2))
    calls = recording("Crow")
    wings = roll_off(recording("Flock"), 114)
    layer(birds, level(cut(wings, 1.20, 4.19, .91, .025, .74), .058), 0, -.23)
    layer(birds, level(cut(wings, 1.53, 2.81, 1.08, .04, .67), .037), .13, .48)
    layer(birds, cut(calls, 0, 4.06), .09, -.46)
    layer(birds, cut(calls, 1.10, 2.54, .84) * .88, .38, .64)
    layer(birds, cut(calls, .12, 2.37, 1.13) * .57, .9, .11)
    save("Crows", birds, .84)

    panic()


def panic():
    # Quieter, uneven catches between breaths. Leave space for the animal
    # and let the pulse gradually quicken as the last steps come closer.
    pulse = roll_off(recording("Heart", 14), 34)
    breathing = roll_off(recording("Breath"), 113)
    t = np.arange(round(10.4 * RATE)) / RATE
    phase = (1.06 + .73*t + .010*t*t) * RATE
    gain = np.interp(t, [0., 1.8, 5.1, 8.6, 10.4], [0., .45, .78, 1., 0.])
    fear = level(np.interp(phase, np.arange(len(pulse)), pulse), .083) * gain
    for when, start, duration, strength in [(.39, .42, .48, .019), (2.4, 1.74, .76, .022),
                                            (4.46, 3.34, .89, .032), (6.31, 5.22, .74, .035),
                                            (8.19, 6.64, 1.08, .029)]:
        take = cut(breathing, start, duration, .86, .085, .18)
        layer(fear, level(take, strength), when)
    save("Panic", fear, .61)


if __name__ == "__main__":
    OUTPUT.mkdir(parents=True, exist_ok=True)
    drive()
    woodland()
