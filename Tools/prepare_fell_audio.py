"""Prepare the supplied Fellwater performances without modifying the MP3s."""
import argparse
import re
import subprocess
import wave
from pathlib import Path

import numpy as np

RATE = 48000
TAKES = (
    "Dream", "DreamsStay", "ForestCube", "DejaVu", "Here", "Where", "Armor",
    "Sword", "HouseHint", "Magic", "Wow", "Castle", "HurtA", "HurtB",
)
TITLE = "MenuOfTheDamned"
TRACKS = ("CountryRadio", "StartingField", "HouseUnderMoon", "NightVillage", TITLE)

SPEECH = (
    "highpass=f=72,equalizer=f=158:t=q:w=1.0:g=0.8,equalizer=f=320:t=q:w=1.15:g=-1.35,"
    "adynamicequalizer=mode=cutabove:dfrequency=7000:dqfactor=1.6:threshold=0.035:"
    "tfrequency=7100:tqfactor=1.3:range=3:attack=2:release=80:ratio=2,"
    "treble=g=-1.1:f=8500,acompressor=threshold=0.10:ratio=2.1:attack=14:release=125:knee=3"
)
RADIO = (
    "pan=mono|c0=0.5*c0+0.5*c1,highpass=f=135,lowpass=f=5700,"
    "equalizer=f=1050:t=q:w=1.2:g=1.7,acompressor=threshold=0.11:ratio=2.2:attack=6:release=95,"
    "asoftclip=type=tanh:threshold=0.55:oversample=2,vibrato=f=0.65:d=0.035,lowpass=f=6800"
)


def reflections(name, dry):
    # Early returns are darker than the direct voice. Preserve its leading edge
    # and leave the pauses and breaths in each original take intact.
    if name in ("Dream", "DreamsStay", "ForestCube", "DejaVu", "Here"):
        taps = [(3.4, .064), (7.6, -.044), (12.5, .038), (21.8, .021)]
        decay, wet = .115, .047
    elif name in ("Sword", "HouseHint", "Magic"):
        taps = [(21, .063), (38, .044), (57, -.039), (86, .025)]
        decay, wet = .54, .115
    elif name in ("Wow", "Castle"):
        taps = [(33, .047), (63, -.035), (97, .026)]
        decay, wet = .39, .075
    else:
        taps = [(19, .026), (51, -.019)]
        decay, wet = .21, .032

    # Diffuse the measured take with a short damped impulse. No added bed.
    size = int(RATE * decay)
    impulse = np.zeros(size)
    for ms, gain in taps:
        impulse[round(ms * RATE / 1000)] = gain
    start = round(taps[1][0] * RATE / 1000)
    tail = np.random.default_rng(59).standard_normal(size - start)
    tail *= np.exp(-6.91 * np.arange(size - start) / size)
    impulse[start:] += tail * wet / np.linalg.norm(tail)
    impulse = np.convolve(impulse, [.08, .24, .36, .24, .08])
    length = 1 << (len(dry) + len(impulse) - 2).bit_length()
    signal = np.fft.irfft(np.fft.rfft(dry, length) * np.fft.rfft(impulse, length))
    signal[:len(dry)] += dry
    return signal[:len(dry) + size].astype("<f4").tobytes()


def process(ffmpeg, source, name, target):
    speech = name in TAKES
    channels = 1 if speech or name == "CountryRadio" else 2
    base = [ffmpeg, "-nostdin", "-hide_banner", "-nostats"]
    pcm = ["-ar", str(RATE), "-ac", str(channels), "-f", "f32le"]
    filters = SPEECH if speech else RADIO if channels == 1 else "anull"
    data = subprocess.check_output(base + ["-v", "error", "-i", str(source), "-af", filters, *pcm, "-"])
    if speech:
        data = reflections(name, np.frombuffer(data, dtype="<f4"))

    # Constant gain keeps the dynamics inside each recording. Limit only stray peaks.
    raw = base + pcm + ["-i", "pipe:0"]
    report = subprocess.run(raw + ["-af", "ebur128=framelog=verbose", "-f", "null", "-"],
                            input=data, stderr=subprocess.PIPE, check=True).stderr.decode("utf8", "replace")
    loudness = float(re.findall(r"I:\s+(-?\d+\.\d+) LUFS", report)[-1])
    goal = -21.5 if name.startswith("Hurt") else -18.5 if speech else -19.0
    gain = goal - loudness
    if abs(gain) > 15:
        raise ValueError(f"Check level of {source.name}: {loudness} LUFS")
    chain = (f"volume={gain:.2f}dB,alimiter=limit=0.82:attack=5:release=100:level=false:latency=true,"
             "aresample=48000:osf=s16:dither_method=triangular")
    target.parent.mkdir(exist_ok=True, parents=True)
    encoded = subprocess.check_output(raw + ["-v", "error", "-af", chain, "-f", "s16le", "-"], input=data)
    with wave.open(str(target), "wb") as output:
        output.setparams((channels, 2, RATE, 0, "NONE", "NONE"))
        output.writeframes(encoded)
    print(f"{name:16} {len(data)/(4*RATE*channels):7.3f}s  {loudness:5.1f} LUFS  {gain:+.1f} dB", flush=True)


def main():
    parser = argparse.ArgumentParser()
    root = Path(__file__).resolve().parents[1]
    parser.add_argument("--source", type=Path, default=root / "ArtSource" / "Audio" / "Performance")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--title-only", action="store_true")
    args = parser.parse_args()
    output = root / "Saved" / "VoiceImport"
    groups = {"Score": (TITLE,)} if args.title_only else {"Dialogue": TAKES, "Score": TRACKS}
    for group, ids in groups.items():
        for name in ids:
            source = args.source / (name + ".mp3")
            process(args.ffmpeg, source, name, output / group / (name + ".wav"))


if __name__ == "__main__":
    main()
