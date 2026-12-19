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
import sys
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

# Every line has up to three takes with other words (name.wav, name-2.wav, name-3.wav):
# the game picks one that was not the last. Picking up or dropping the loot is left
# unsaid in the game; those lines stay for completeness.
LINES = [
    ('start', ["Welcome to the District! Let the heist begin!",
               "Ladies and gentlemen, the heist is on!",
               "Cameras rolling! Go get that money!"]),
    ('vault', ["A new vault is up for grabs!",
               "Fresh vault on the map! Who wants it?",
               "Another vault just showed up! Move, move!"]),
    ('opened', ["The vault is open! Grab that cash!",
                "And it's open! The money's out!",
                "Vault cracked! Somebody grab it!"]),
    ('taken', ["Somebody's got the loot! Chase them down!"]),
    ('dropped', ["Ooh, the loot is on the floor!"]),
    ('deposit', ["The transfer has started!",
                 "Cash out in progress! Defend that station!",
                 "The money is going in! Can anyone stop it?"]),
    ('stolen', ["What a steal! That transfer just changed hands!",
                "Snatched! Somebody stole the cash out!",
                "Oh, that's cold! The transfer is theirs now!"]),
    ('paid', ["Cha-ching! Straight into the bank!",
              "And that's a payday!",
              "Money in the bank! What a cash out!"]),
    ('wiped0', ["The Raccoon Mafia has been wiped out!",
                "Ouch! The Raccoon Mafia is down to nobody!",
                "Lights out for the Raccoon Mafia!"]),
    ('wiped1', ["The Spicy Meatballs have been wiped out!",
                "Ouch! The Spicy Meatballs are all down!",
                "Lights out for the Spicy Meatballs!"]),
    ('wiped2', ["The Turbo Grannies have been wiped out!",
                "Ouch! The Turbo Grannies are all down!",
                "Lights out for the Turbo Grannies!"]),
    ('show1', ["Gravity is off! Watch your step!",
               "Low gravity! Everybody, float!",
               "Who turned off gravity? Up you go!"]),
    ('show2', ["Heads up! Meteors incoming!",
               "Look at the sky! Here come the meteors!",
               "Meteor shower! Find a roof!"]),
    ('show3', ["Turbo mode! Everybody, move!",
               "Speed it up! Turbo mode is on!",
               "Turbo time! Run, run, run!"]),
    ('show4', ["Paper buildings! Everything breaks!",
               "The walls are paper now! Smash it all!",
               "Nothing is safe! Paper buildings!"]),
    ('show5', ["Jackpot! This vault pays double!",
               "Double money on this one! Jackpot!",
               "Jackpot round! Twice the cash!"]),
    ('overtime', ["Overtime! The last transfer decides it all!",
                  "We are in overtime! It all comes down to this!",
                  "Overtime! Nobody stops until that cash out ends!"]),
    ('minute', ["One minute left! Make it count!",
                "Sixty seconds on the clock!",
                "Last minute, everyone! Go big!"]),
    ('win0', ["Unbelievable! The Raccoon Mafia takes the win!",
              "The Raccoon Mafia are your champions!",
              "What a show! Victory for the Raccoon Mafia!"]),
    ('win1', ["Unbelievable! The Spicy Meatballs take the win!",
              "The Spicy Meatballs are your champions!",
              "What a show! Victory for the Spicy Meatballs!"]),
    ('win2', ["Unbelievable! The Turbo Grannies take the win!",
              "The Turbo Grannies are your champions!",
              "What a show! Victory for the Turbo Grannies!"]),
    ('double', ["Double elimination!", "Two down!", "That's a double!"]),
    ('triple', ["Triple elimination!", "Three in a row!", "A triple! Incredible!"]),
    ('rampage', ["Unstoppable!", "Nobody can stop them!", "What a rampage!"]),
    ('revived', ["And they're back in the fight!",
                 "Back on their feet!",
                 "Revived! Not done yet!"]),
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
    # Takes already recorded are kept: --all records them again.
    again = '--all' in sys.argv
    for base, takes in LINES:
        for number, words in enumerate(takes):
            name = base if number == 0 else f'{base}-{number + 1}'
            if not again and (OUT / f'{name}.wav').exists():
                continue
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
