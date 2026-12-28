"""Edit the stereo Sound recordings, then import the four cues in Unreal."""
from array import array
from math import cos, pi, sin
from pathlib import Path
import wave

ROOT = Path(__file__).resolve().parents[1] / 'ArtSource/Storm/Audio'
DEST = '/Game/Dale/Storm'
RATE = 48000


def edit():
    def read(name):
        with wave.open(str(ROOT / 'Source' / (name + '.wav')), 'rb') as source:
            assert source.getparams()[:3] == (2, 2, RATE)
            return array('h', source.readframes(source.getnframes()))

    def cut(data, start, stop):
        return data[round(start * RATE) * 2:round(stop * RATE) * 2]

    def write(name, samples, gain):
        data = array('h', (round(s * gain) for s in samples))
        with wave.open(str(ROOT / (name + '.wav')), 'wb') as out:
            out.setparams((2, 2, RATE, 0, 'NONE', 'not compressed'))
            out.writeframes(data.tobytes())

    hover = read('Hover')
    # Keep the two brighter chimes outside the idle loop. Blend the quieter
    # head into the outgoing tail with the stereo phase intact.
    start = cut(hover, 1.55, 1.94)
    body = cut(hover, 1.94, 5.54)
    for i, sample in enumerate(start):
        t = (i // 2) / (len(start) // 2 - 1) * pi / 2
        k = i - len(start)
        body[k] = round(body[k] * cos(t) + sample * sin(t))
    write('CubeField', body, 2.9)
    glint = cut(hover, 5.50, 7.39)
    for i in range(round(.055 * RATE) * 2):
        glint[i] = round(glint[i] * (i // 2) / (.055 * RATE))
    write('CubeGlint', glint, 2.35)

    event = read('Event')
    # The 65 ms transient lands 40 ms after the actual finger contact.
    write('CubeFlash', cut(event, .025, 1.66), 1.72)
    write('CubePull', cut(event, 1.685, 4.03), 1.13)


def import_waves():
    import unreal as u
    for name in ('CubeField', 'CubeGlint', 'CubeFlash', 'CubePull'):
        task = u.AssetImportTask()
        task.filename = str(ROOT / (name + '.wav'))
        task.destination_path = DEST
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = False
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        sound = next(obj for obj in task.get_objects() if isinstance(obj, u.SoundWave))
        sound.set_editor_property('looping', name == 'CubeField')
        sound.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
        sound.set_editor_property('loading_behavior', u.SoundWaveLoadingBehavior.FORCE_INLINE)
        if not u.EditorAssetLibrary.save_loaded_asset(sound, False):
            raise RuntimeError('Failed to save ' + name)
        u.log(f'CUBE AUDIO {name} loop={sound.get_editor_property("looping")}')


if __name__ == '__main__':
    edit()
    try:
        import unreal
    except ImportError:
        pass
    else:
        import_waves()
