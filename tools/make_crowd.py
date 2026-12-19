"""Builds the stands from real recordings of BigSoundBank (CC0, bigsoundbank.com).

Expects the WAVs of these sounds in %LOCALAPPDATA%/LastBullet/tools/crowd, as the site names them:
  0020 Applause 300 people, 0021 Applause 600 people, 0236 / 0237 Shouts and applauses of teens,
  3515 Crowd of 50-60 people #1.
Writes art/sounds/crowd/{murmur,cheer0,cheer1,applause}.wav, mono at 44.1 kHz.
Run it with any Python that has numpy, soundfile and librosa (the Chatterbox environment does).
"""
import os
from pathlib import Path

import librosa
import numpy as np
import soundfile
from scipy.signal import fftconvolve

ROOT = Path(__file__).resolve().parent.parent
SOURCE = Path(os.environ['LOCALAPPDATA']) / 'LastBullet' / 'tools' / 'crowd'
OUT = ROOT / 'art' / 'sounds' / 'crowd'
RATE = 44100


def load(number):
    path = next(SOURCE.glob(f'*(ID {number})*.wav'))
    samples, _ = librosa.load(str(path), sr=RATE, mono=True)
    return samples


def stadium(dry, wet=.35, tail=1.6, seed=1):
    """A big open bowl: a diffuse tail, early echoes off the far stands, little bass."""
    rng = np.random.default_rng(seed)
    n = int(tail * RATE)
    t = np.arange(n) / RATE
    ir = rng.standard_normal(n) * np.exp(-t * 6.9 / tail)
    ir[:int(.02 * RATE)] = 0
    for delay, gain in ((.11, .5), (.23, .35), (.41, .2)):
        ir[int(delay * RATE)] += gain * 20
    ir /= np.sqrt(np.sum(ir ** 2))
    tail_ = fftconvolve(dry, ir)[:dry.size + n]
    out = np.zeros(dry.size + n)
    out[:dry.size] += dry
    out[:tail_.size] += tail_ * wet * 3
    out = librosa.effects.preemphasis(out, coef=-.3)  # a softer top, as heard from the field
    return out


def finish(samples, peak=.9):
    samples = samples - np.mean(samples)
    fade = int(.02 * RATE)
    samples[:fade] *= np.linspace(0, 1, fade)
    samples[-fade:] *= np.linspace(1, 0, fade)
    return (samples / max(1e-4, np.max(np.abs(samples))) * peak).astype(np.float32)


def write(name, samples):
    soundfile.write(OUT / f'{name}.wav', samples, RATE, subtype='PCM_16')
    print(f'{name:9} {samples.size / RATE:5.1f} s')


def murmur():
    """Twenty seconds of a crowd talking, thickened into many and looped without a seam."""
    talk = load('3515')
    length, overlap = 20 * RATE, 2 * RATE
    layers = [talk[o:o + length + overlap] for o in (5 * RATE, 35 * RATE, 65 * RATE)]
    bed = sum(np.roll(l, i * 7919) for i, l in enumerate(layers)) / 3
    bed = librosa.effects.preemphasis(bed, coef=-.6)  # far away: the words blur
    bed = stadium(bed, wet=.6, tail=2.2)[:length + overlap]
    k = np.linspace(0, 1, overlap)
    bed[:overlap] = bed[:overlap] * k + bed[length:length + overlap] * (1 - k)
    bed = bed[:length]
    return (bed / max(1e-4, np.max(np.abs(bed))) * .8).astype(np.float32)


def cheer(shouts, start):
    """Six hundred hands and a few hundred throats at once."""
    clap = load('0021')[start * RATE:(start + 6) * RATE]
    yell = load(shouts)
    mix = np.zeros(int(6 * RATE))
    mix[:clap.size] += clap * .8
    for at, gain, rate in ((.0, 1., 1.), (.15, .7, .94), (.32, .55, 1.07)):
        layer = librosa.effects.time_stretch(yell, rate=rate)
        a = int(at * RATE)
        mix[a:a + layer.size] += layer[:mix.size - a] * gain
    swell = np.minimum(1, np.arange(mix.size) / (.12 * RATE)) * np.exp(-np.arange(mix.size) / (4.5 * RATE))
    return finish(stadium(mix * swell, wet=.4, tail=1.8)[:int(7.5 * RATE)])


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    write('murmur', murmur())
    write('cheer0', cheer('0236', 2))
    write('cheer1', cheer('0237', 12))
    applause = load('0020')[1 * RATE:9 * RATE]
    applause *= np.exp(-np.arange(applause.size) / (5 * RATE))
    write('applause', finish(stadium(applause, wet=.4)))


if __name__ == '__main__':
    main()
