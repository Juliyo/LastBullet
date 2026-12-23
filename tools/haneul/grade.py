"""The colour grade of Haneul: a cube of 32 x 32 x 32 colours, laid out as a strip.

python tools/haneul/grade.py    writes art/haneul/Grade.png

Clean midday: whites that stay white, shadows that lean to the blue of the sky,
skin and timber a little warmer, and greens and blues that never turn acid.
"""
from pathlib import Path
import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parents[2] / 'art' / 'haneul' / 'Grade.png'
N = 32


def smooth(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def main():
    v = np.arange(N)/(N-1)
    b, g, r = np.meshgrid(v, v, v, indexing='ij')
    c = np.stack([r, g, b], -1)
    luma = (c*[.2126, .7152, .0722]).sum(-1, keepdims=True)
    # Contrast around the middle, with a toe and a shoulder.
    bent = c+(smooth(0, 1, c)-c)*.34
    c = bent
    luma = (c*[.2126, .7152, .0722]).sum(-1, keepdims=True)
    c = c*(1+(1-smooth(0, .45, luma))*(np.array([-.035, -.004, .045])))
    c = c*(1+smooth(.45, .95, luma)*np.array([.018, .004, -.022]))
    # Strong colours hold back; weak ones come up a little.
    peak, low = c.max(-1, keepdims=True), c.min(-1, keepdims=True)
    sat = (peak-low)/np.maximum(peak, 1e-3)
    luma = (c*[.2126, .7152, .0722]).sum(-1, keepdims=True)
    c = luma+(c-luma)*(1.12-.16*smooth(.45, 1, sat))
    c = np.clip(c, 0, 1)
    strip = np.zeros((N, N*N, 3))
    for i in range(N):
        strip[:, i*N:(i+1)*N] = c[i]
    Image.fromarray((strip*255+.5).astype('uint8')).save(OUT)


if __name__ == '__main__':
    main()
