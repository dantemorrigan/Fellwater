"""Prepare the original Sound effects for spatial playback in Green Forest."""
from pathlib import Path
import wave

import numpy as np

root = Path(__file__).resolve().parent
for cue, lead, peak in [('Brush', .29, .55), ('Twig', .288, .64), ('Tread', .020, .57), ('Growl', .048, .58)]:
    with wave.open(str(root/(cue+'.wav')), 'rb') as source:
        assert (source.getframerate(),source.getnchannels(),source.getsampwidth()) == (48000,2,2)
        data = np.frombuffer(source.readframes(source.getnframes()), '<i2')
        mono = data.reshape(-1,2).mean(1)[round(lead*48000):]
    mono[:240] *= np.linspace(0,1,240)
    mono[-1800:] *= np.linspace(1,0,1800)
    mono *= peak*32767/np.max(abs(mono))
    with wave.open(str(root.parents[2]/'Content/JourneyAudio'/(cue+'.wav')), 'wb') as out:
        out.setparams((1,2,48000,0,'NONE',''))
        out.writeframes(mono.astype('<i2').tobytes())

# Edits of two original stereo Sound cues. Keep the gate accent short
# enough to stop at the cut, and pull the other cue into the cube.
runtime = root.parents[2]/'Content/JourneyAudio'
def swell(name, start, duration, speed):
    with wave.open(str(runtime/(name+'.wav')), 'rb') as src:
        assert (src.getframerate(),src.getnchannels(),src.getsampwidth()) == (48000,2,2)
        data = np.frombuffer(src.readframes(src.getnframes()),'<i2').reshape(-1,2)
    indices = 48000*start + np.arange(round(48000*duration))*speed
    return np.stack([np.interp(indices,np.arange(len(data)),side) for side in data.T],axis=1)

def cut(name, audio, peak, tail):
    t = np.arange(len(audio))/48000
    envelope = np.minimum(1,t/.15)*np.minimum(1,t[::-1]/tail)
    audio *= envelope[:,None]
    audio *= peak*32767/np.max(abs(audio))
    with wave.open(str(runtime/(name+'.wav')), 'wb') as out:
        out.setparams((2,2,48000,0,'NONE',''))
        out.writeframes(audio.astype('<i2').tobytes())

cut('DrawnIn', swell('Dread',1.45,1.35,1.27)+.37*swell('Forewarning',1.78,1.35,-.83), .42, .14)
cut('Weight', swell('Forewarning',.37,1.1,.67)+.75*swell('Dread',2.15,1.1,.82), .50, .04)
