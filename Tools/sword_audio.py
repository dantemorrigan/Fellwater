"""Edit the supplied sword recordings. Run with Python and FFmpeg on PATH."""

from array import array
from pathlib import Path
import subprocess
import wave


ROOT = Path(__file__).resolve().parents[1] / 'ArtSource/Knight/Audio/Combat'
RATE = 48000


def read(name, filters):
    # Keep MP3 overshoots in float until the final gain pass.
    path = ROOT / 'Source' / (name + '.mp3')
    cmd = ['ffmpeg', '-v', 'error', '-i', str(path), '-ac', '1', '-ar', str(RATE),
           '-af', filters, '-f', 'f32le', '-']
    return array('f', subprocess.check_output(cmd))


def region(clip, start_ms, end_ms, attack=3, release=60):
    part = clip[48 * start_ms:48 * end_ms]
    last = len(part) - 1
    return [x * min(1, i / (48 * attack), (last-i) / (48 * release))
            for i, x in enumerate(part)]


def layer(base, detail, offset_ms, level):
    offset = 48 * offset_ms
    out = base + [0.] * max(0, offset + len(detail) - len(base))
    for i, x in enumerate(detail, offset):
        out[i] += level * x
    return out


def write(name, data, peak_db):
    gain = 32767 * 10 ** (peak_db / 20) / max(map(abs, data))
    pcm = array('h', (round(x * gain) for x in data))
    with wave.open(str(ROOT / (name + '.wav')), 'wb') as output:
        output.setparams((1, 2, RATE, 0, 'NONE', 'NONE'))
        output.writeframes(pcm.tobytes())
    print(f'{name:12} {len(data)/RATE:.3f}s  {peak_db:.1f} dBFS')


def edit():
    draw = read('BladeDraw', 'highpass=f=100,equalizer=f=4700:t=q:w=1:g=-2')
    stow = read('BladeStow', 'highpass=f=95,highshelf=f=4700:g=-2.5')
    write('BladeDraw', region(draw, 18, 1100, 4, 230), -4)
    write('BladeStow', region(stow, 78, 675, 12, 45), -3)
    write('SwingA', region(read('SwingA', 'highpass=f=65'), 149, 480, 9), -5)
    write('SwingB', region(read('SwingB', 'highpass=f=65'), 54, 305, 7), -4.5)

    # Start at contact, after the baked-in whooshes. The sword plays its
    # own pass through the air even when it misses.
    wood = read('HitWood', 'highpass=f=50,lowpass=f=9500')
    plate = read('HitPlate', 'highpass=f=56,equalizer=f=3800:t=q:w=1.2:g=-2')
    stone = read('HitStone', 'highpass=f=85,highshelf=f=3800:g=-3')
    write('HitWood', region(wood, 175, 725, 4, 120), -3.5)
    write('HitPlate', region(plate, 156, 904, 4, 140), -3.5)
    # Lift the decay above the stream without making the first transient louder.
    chime = region(stone, 18, 909, 4, 175)
    for i in range(len(chime)):
        chime[i] *= 1 + 1.6 * min(1., max(0., (i / 48 - 56) / 85))
    write('HitStone', chime, -4)
    # Only the splinter rattle and a short scrape when the blade comes free.
    write('PullWood', layer(region(wood, 281, 580, 6), region(stow, 212, 435, 14), 0, .55), -6)

    flesh = read('HitFleshA', 'highpass=f=65,highshelf=f=4200:g=-3')
    second = read('HitFleshB', 'highpass=f=65,highshelf=f=4600:g=-1.5')
    write('HitFleshA', region(flesh, 240, 630, 4, 90), -3)
    write('HitFleshB', region(second, 414, 731, 4, 75), -3)
    write('PullFlesh', region(second, 784, 1285, 12, 105), -5)

    # Bring the ring close to the initial crack so it reads as one parry.
    metal = read('BladeClash', 'highpass=f=105,equalizer=f=3180:t=q:w=2:g=-4')
    crack = region(metal, 820, 1004, 9, 62)
    ring = region(metal, 1092, 1490, 7, 82)
    write('BladeClash', layer(crack, ring, 53, .97), -4.5)


if __name__ == '__main__':
    edit()
