"""Bake 24 Hz mouth shapes alongside RowanSpeech.csv.

Run python Tools/rowan_visemes.py path/to/rhubarb.exe after rowan_speech.py.
Offline authoring tool: Rhubarb Lip Sync 1.14.0 (MIT), English PocketSphinx.
https://github.com/DanielSWolf/rhubarb-lip-sync/releases/tag/v1.14.0
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile
import wave
from zlib import crc32


ROOT = Path(__file__).resolve().parents[1]
FPS = 24

# Zero-based starts and replacement frames. These contact and vowel edits
# belong to the original takes only. Check the WAV before applying them.
EDITS = {
    # keep / out / I've got / pen
    'RowanAfraid': (0x41ba0b09, [
        (4, 'BBAAFFF'), (26, 'EBBXX'), (53, 'CCEEEB'), (80, 'CGEEB'), (110, 'AAA'),
    ]),
    # "I've half" was heard as "on top". Remove the false P. Hold ewe and home.
    'RowanAgain': (0x2d72c2a4, [
        (32, 'BCCGGBCDDDGGC'), (50, 'BBBBFF'), (61, 'AAA'), (84, 'BBFFFF'), (98, 'EFFFAAAAA'),
    ]),
    # spoon / tapping / pot / bell / with / best
    'RowanBell': (0x1b9611da, [
        (7, 'BBAAFF'), (21, 'CAAB'), (27, 'CBAADDEB'), (38, 'XXXXXXXX'),
        (89, 'AAA'), (100, 'FFB'), (107, 'EAA'),
    ]),
    # my brother / loaf / with a bit / butter
    'RowanBread': (0xe0703998, [
        (1, 'AAACCCAA'), (70, 'EEEFFG'), (110, 'XXXXXXX'),
        (121, 'FFCAAB'), (137, 'AAAAC'),
    ]),
    # black / slipped the pen / brass bell
    'RowanGreeting': (0xea76dd59, [
        (2, 'CC'), (29, 'AAHHCCB'), (58, 'BBAABBAAC'), (102, 'BAAAAC'),
    ]),
    # youngest / lamb by / spring / follow
    'RowanNell': (0xd520f281, [
        (21, 'BBBBBB'), (60, 'AAAC'), (82, 'BAABB'), (114, 'EEFFF'),
    ]),
    # "bakehouse" was heard as "by turns", "dawn" as "dorm".
    'RowanOven': (0x01379ef5, [
        (4, 'CCBBC'), (9, 'AACCBBBCCDEEEEBB'), (28, 'XXXXXXXFF'),
        (99, 'CCCCC'), (116, 'BAAAC'), (131, 'BAAC'), (146, 'EBBB'),
    ]),
    # Breath before "that old dog". Separate ought, to and know.
    'RowanRelieved': (0x21dbb883, [
        (27, 'XXXXXBBCC'), (37, 'EEFFB'), (61, 'BAAA'), (90, 'EEEEBFFBEFFFB'),
    ]),
    # two / paw prints / doorstep
    'RowanWinter': (0xb523a46b, [
        (8, 'BBFFFFF'), (92, 'EBAAAEEEBAAB'), (127, 'CAAX'),
    ]),
}


def visemes(cli, wav, line, work):
    with wave.open(str(wav), 'rb') as source:
        duration = source.getnframes() / source.getframerate()
        frames = (source.getnframes() * FPS + source.getframerate() - 1) // source.getframerate()
    dialog = work / 'dialog.txt'
    dialog.write_text(line, encoding='utf-8')
    output = work / (wav.stem + '.json')
    subprocess.run([cli, '--quiet', '--threads', '2', '--recognizer', 'pocketSphinx',
                    '--dialogFile', dialog, '--exportFormat', 'json', '--output', output, wav],
                   check=True)
    result = json.loads(output.read_text(encoding='utf-8'))
    if abs(result['metadata']['duration'] - duration) > .011:
        raise ValueError(f'Cue duration disagrees with {wav}')

    # Sample each cue at its nearest 24 Hz boundary. The final key matches
    # the relaxed zero appended to every jaw curve in rowan_speech.py.
    track = ['X'] * (frames + 1)
    for cue in result['mouthCues']:
        start = round(cue['start'] * FPS)
        end = round(cue['end'] * FPS)
        track[start:end] = [cue['value']] * (end - start)
    checksum, edits = EDITS[wav.stem]
    if crc32(wav.read_bytes()) == checksum:
        for start, shapes in edits:
            track[start:start + len(shapes)] = shapes
    else:
        print(f'{wav.stem} is a new take. Skipping the old corrections. Review lip contact.')
    if len(track) != frames + 1 or set(track) - set('ABCDEFGHX') or track[-1] != 'X':
        raise ValueError(f'Invalid shape track for {wav}')
    return track


def bake(cli):
    src = (ROOT / 'Source/Fellwater/NPCDialogue.cpp').read_text(encoding='utf-8')
    lines = {'Rowan' + key: text for key, text in
             re.findall(r'\{\s*LOCTEXT\("(\w+)",\s*"([^"]+)"\),\s*\{', src)}
    if lines.keys() != EDITS.keys():
        raise ValueError('Review Rowan voice lines against the current dialogue pages.')
    folder = ROOT / 'Content/Forest'
    jaw = {row.split(',')[0]: row.count(',')
           for row in (folder / 'RowanSpeech.csv').read_text(encoding='ascii').splitlines()}
    rows = []
    work = ROOT / 'Saved/RowanVisemeWork'
    work.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=work) as temp:
        for name, text in sorted(lines.items()):
            wav = ROOT / 'ArtSource/Rowan/Voice' / (name + '.wav')
            track = visemes(cli, wav, text, Path(temp))
            if len(track) != jaw[name]:
                raise ValueError(f'Rebuild the jaw guide for {name} first.')
            rows.append(','.join([name, *track]))
    (folder / 'RowanVisemes.csv').write_text('\n'.join(rows) + '\n', encoding='ascii')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rhubarb', help='Path to the Rhubarb Lip Sync executable')
    bake(parser.parse_args().rhubarb)
