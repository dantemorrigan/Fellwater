"""Import the staged 48 kHz mixes using UE's PythonScript commandlet."""
from pathlib import Path
import wave

import unreal as u

ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
SOURCE = ROOT / 'Saved' / 'VoiceImport'
DEST = '/Game/Dale/Audio'
TAG = 'FellAudioSource'
TITLE = 'MenuOfTheDamned'
CLIPS = {
    'Dialogue': (
        'Dream', 'DreamsStay', 'ForestCube', 'DejaVu', 'Here', 'Where', 'Armor',
        'Sword', 'HouseHint', 'Magic', 'Wow', 'Castle', 'HurtA', 'HurtB',
    ),
    'Score': ('StartingField', 'NightVillage', 'CountryRadio', 'HouseUnderMoon', TITLE),
}
assets = u.EditorAssetLibrary


def prepare(group, name):
    source = SOURCE / group / (name + '.wav')
    channels = 1 if group == 'Dialogue' or name == 'CountryRadio' else 2
    with wave.open(str(source), 'rb') as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (channels, 2, 48000):
            raise ValueError(f'{source.name} needs {channels}-channel PCM16 at 48000 Hz')
        frames = wav.getnframes()
        if not frames:
            raise ValueError(f'Empty recording: {source.name}')
        wav.setpos(frames - 1)
        if len(wav.readframes(1)) != channels * 2:
            raise ValueError(f'Truncated recording: {source.name}')

    package = f'{DEST}/{group}/{name}'
    existing = assets.does_asset_exist(package)
    if existing or (ROOT / 'Content/Dale/Audio' / group / (name + '.uasset')).exists():
        previous = assets.load_asset(package)
        if not isinstance(previous, u.SoundWave) or assets.get_metadata_tag(previous, TAG) != f'{group}/{source.name}':
            raise RuntimeError(f'Refusing to replace unrelated asset {package}')

    task = u.AssetImportTask()
    task.filename = str(source)
    task.destination_path = f'{DEST}/{group}'
    task.destination_name = name
    task.automated = True
    task.replace_existing = existing
    task.save = False
    return task, channels, frames / 48000


def import_batch():
    # Validate every file and destination before allowing the first import.
    title_only = '-FellTitleOnly' in u.SystemLibrary.get_command_line().split()
    groups = {'Score': (TITLE,)} if title_only else CLIPS
    batch = [prepare(group, name) for group, names in groups.items() for name in names]
    tools = u.AssetToolsHelpers.get_asset_tools()
    for task, channels, seconds in batch:
        tools.import_asset_tasks([task])
        name = task.destination_name
        path = f'{task.destination_path}/{name}.{name}'
        sounds = [obj for obj in task.get_objects() if isinstance(obj, u.SoundWave)]
        if len(sounds) != 1 or sounds[0].get_path_name() != path:
            raise RuntimeError(f'Expected one Sound Wave at {path}')
        sound = sounds[0]
        length = sound.get_editor_property('duration')
        if sound.get_editor_property('num_channels') != channels or abs(length - seconds) > .001:
            raise RuntimeError(f'Channel count or duration changed on import: {path}')

        # Keep the decoded mix lossless. Stream long themes and preload short speech.
        score = task.destination_path == f'{DEST}/Score'
        sound.set_sound_asset_compression_type(u.SoundAssetCompressionType.PCM)
        sound.set_editor_property('looping', score)
        sound.set_editor_property('virtualization_mode', u.VirtualizationMode.PLAY_WHEN_SILENT)
        loading = u.SoundWaveLoadingBehavior
        sound.set_editor_property('loading_behavior', loading.PRIME_ON_LOAD if score else loading.FORCE_INLINE)
        assets.set_metadata_tag(sound, TAG, Path(task.filename).relative_to(SOURCE).as_posix())
        if not assets.save_loaded_asset(sound, False):
            raise RuntimeError(f'Could not save {path}')
        u.log(f'FellAudio: saved {path} {length:.3f}s channels={channels} loop={score}')
    u.log(f'FellAudio: imported {len(batch)} Sound Waves')


if __name__ == '__main__':
    import_batch()
