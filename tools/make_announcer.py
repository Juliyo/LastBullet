"""Records the host of the contest with Chatterbox, cloning the announcer of Kenney's Voiceover Pack.

The host speaks English with the energy of a game show. The timbre and the tone come from
a reference: a few lines of the male announcer of Kenney's Voiceover Pack (CC0,
opengameart.org/content/voiceover-pack-40-lines), unpacked in
%LOCALAPPDATA%/LastBullet/tools/kenney-voice/x. Chatterbox (MIT, Resemble AI) runs in
its own environment:

    python -m venv %LOCALAPPDATA%/LastBullet/tools/chatterbox
    .../chatterbox/Scripts/python -m pip install torch torchaudio --index-url https://download.pytorch.org/whl/cu128
    .../chatterbox/Scripts/python -m pip install chatterbox-tts soundfile
    .../chatterbox/Scripts/python tools/make_announcer.py

The lines land in art/sounds/announcer; the game adds the stadium speakers when it loads them.
"""
import os
from pathlib import Path

import librosa
import numpy as np
import soundfile
import torch
from chatterbox.tts import ChatterboxTTS

ROOT = Path(__file__).resolve().parent.parent
TOOLS = Path(os.environ['LOCALAPPDATA']) / 'LastBullet' / 'tools'
KENNEY = TOOLS / 'kenney-voice' / 'x' / 'Male'
OUT = ROOT / 'art' / 'sounds' / 'announcer'

# The reference: the announcer at his most excited.
REFERENCE = ['congratulations', 'new_highscore', 'mission_completed', 'final_round', 'objective_achieved',
             'hurry_up', 'you_win', 'game_over', 'time_over', 'level_up', 'power_up']
EXAGGERATION, CFG, TEMPERATURE = 1.1, .3, .8

LINES = [
    ('start', "Welcome to the District! Let the heist begin!"),
    ('vault', "A new vault is up for grabs!"),
    ('opened', "The vault is open! Grab that cash!"),
    ('taken', "Somebody's got the loot! Chase them down!"),
    ('dropped', "Ooh, the loot is on the floor!"),
    ('deposit', "The transfer has started!"),
    ('stolen', "What a steal! That transfer just changed hands!"),
    ('paid', "Cha-ching! Straight into the bank!"),
    ('wiped0', "The Raccoon Mafia has been wiped out!"),
    ('wiped1', "The Spicy Meatballs have been wiped out!"),
    ('wiped2', "The Turbo Grannies have been wiped out!"),
    ('show1', "Gravity is off! Watch your step!"),
    ('show2', "Heads up! Meteors incoming!"),
    ('show3', "Turbo mode! Everybody, move!"),
    ('show4', "Paper buildings! Everything breaks!"),
    ('show5', "Jackpot! This vault pays double!"),
    ('overtime', "Overtime! The last transfer decides it all!"),
    ('minute', "One minute left! Make it count!"),
    ('win0', "Unbelievable! The Raccoon Mafia takes the win!"),
    ('win1', "Unbelievable! The Spicy Meatballs take the win!"),
    ('win2', "Unbelievable! The Turbo Grannies take the win!"),
    ('double', "Double elimination!"),
    ('triple', "Triple elimination!"),
    ('rampage', "Unstoppable!"),
    ('revived', "And they're back in the fight!"),
]


def reference(rate=24000):
    parts = []
    for name in REFERENCE:
        samples, _ = librosa.load(str(KENNEY / f'{name}.ogg'), sr=rate, mono=True)
        samples, _ = librosa.effects.trim(samples, top_db=35)
        parts += [samples, np.zeros(int(.25 * rate))]
    path = TOOLS / 'kenney-voice' / 'reference-male.wav'
    soundfile.write(path, np.concatenate(parts), rate)
    return path


def trim(samples, rate):
    """Silence off both ends, a breath kept around the words."""
    loud = np.flatnonzero(np.abs(samples) > .02)
    if loud.size == 0:
        return samples
    return samples[max(0, loud[0] - int(.03 * rate)):min(samples.size, loud[-1] + int(.15 * rate))]


def main():
    prompt = reference()
    model = ChatterboxTTS.from_pretrained(device='cuda' if torch.cuda.is_available() else 'cpu')
    OUT.mkdir(parents=True, exist_ok=True)
    for name, words in LINES:
        # Now and then the model rambles or swallows a word: a take far from the expected
        # length of the line is thrown away and tried again.
        expected = .25 + .075 * len(words)
        for seed in range(8):
            torch.manual_seed(5 + seed)
            take = model.generate(words, audio_prompt_path=str(prompt), exaggeration=EXAGGERATION, cfg_weight=CFG,
                                  temperature=TEMPERATURE).squeeze(0).cpu().numpy()
            take = trim(take, model.sr)
            length = take.size / model.sr
            if .55 * expected < length < 1.6 * expected:
                break
        take = take / max(1e-4, float(np.max(np.abs(take)))) * .9
        soundfile.write(OUT / f'{name}.wav', take.astype(np.float32), model.sr, subtype='PCM_16')
        print(f'{name:10} {length:.2f} s (seed {5 + seed})')


if __name__ == '__main__':
    main()
