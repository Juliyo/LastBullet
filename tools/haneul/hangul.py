"""Letters for the signs of Haneul, drawn here with straight strokes and rings.

No font is behind them: each syllable is put together from its two or three
parts, as the script itself works, in the box that its shape leaves to each.
"""
try:
    from PIL import Image, ImageDraw
except ImportError:         # inside Blender only their strokes are wanted
    Image = ImageDraw = None

LEAD = 'ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ'
VOWEL = 'ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ'
TAIL = ' ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ'
# Lines in a unit box, y down; 'o' is a ring: centre and radii.
CONSONANT = {
    'ㄱ': [[(0, 0), (1, 0), (1, 1)]], 'ㄴ': [[(0, 0), (0, 1), (1, 1)]], 'ㄷ': [[(1, 0), (0, 0), (0, 1), (1, 1)]],
    'ㄹ': [[(0, 0), (1, 0), (1, .5), (0, .5), (0, 1), (1, 1)]], 'ㅁ': [[(0, 0), (1, 0), (1, 1), (0, 1), (0, 0)]],
    'ㅂ': [[(0, 0), (0, 1), (1, 1), (1, 0)], [(0, .5), (1, .5)]], 'ㅅ': [[(.5, 0), (.5, .3), (0, 1)], [(.5, .3), (1, 1)]],
    'ㅇ': [('o', .5, .5, .5, .5)], 'ㅈ': [[(0, 0), (1, 0)], [(.5, 0), (.5, .35), (0, 1)], [(.5, .35), (1, 1)]],
    'ㅊ': [[(.3, -.06), (.7, -.06)], [(0, .24), (1, .24)], [(.5, .24), (.5, .5), (0, 1)], [(.5, .5), (1, 1)]],
    'ㅋ': [[(0, 0), (1, 0), (1, 1)], [(0, .5), (1, .5)]], 'ㅌ': [[(1, 0), (0, 0), (0, 1), (1, 1)], [(0, .5), (1, .5)]],
    'ㅍ': [[(0, 0), (1, 0)], [(0, 1), (1, 1)], [(.27, 0), (.27, 1)], [(.73, 0), (.73, 1)]],
    'ㅎ': [[(.3, -.06), (.7, -.06)], [(0, .22), (1, .22)], ('o', .5, .72, .36, .28)]}
TWICE = {'ㄲ': 'ㄱ', 'ㄸ': 'ㄷ', 'ㅃ': 'ㅂ', 'ㅆ': 'ㅅ', 'ㅉ': 'ㅈ'}
UPRIGHT = {'ㅏ': [[(.3, 0), (.3, 1)], [(.3, .48), (1, .48)]], 'ㅐ': [[(0, 0), (0, 1)], [(.85, 0), (.85, 1)], [(0, .48), (.85, .48)]],
           'ㅑ': [[(.3, 0), (.3, 1)], [(.3, .34), (1, .34)], [(.3, .64), (1, .64)]], 'ㅓ': [[(.8, 0), (.8, 1)], [(-.1, .48), (.8, .48)]],
           'ㅔ': [[(.25, 0), (.25, 1)], [(.95, 0), (.95, 1)], [(-.3, .48), (.25, .48)]], 'ㅕ': [[(.8, 0), (.8, 1)], [(-.1, .34), (.8, .34)], [(-.1, .64), (.8, .64)]],
           'ㅖ': [[(.25, 0), (.25, 1)], [(.95, 0), (.95, 1)], [(-.3, .34), (.25, .34)], [(-.3, .64), (.25, .64)]], 'ㅣ': [[(.6, 0), (.6, 1)]]}
FLAT = {'ㅗ': [[(0, .85), (1, .85)], [(.5, .1), (.5, .85)]], 'ㅛ': [[(0, .85), (1, .85)], [(.32, .1), (.32, .85)], [(.68, .1), (.68, .85)]],
        'ㅜ': [[(0, .2), (1, .2)], [(.5, .2), (.5, 1)]], 'ㅠ': [[(0, .2), (1, .2)], [(.32, .2), (.32, 1)], [(.68, .2), (.68, 1)]], 'ㅡ': [[(0, .5), (1, .5)]]}
BOTH = {'ㅘ': 'ㅗㅏ', 'ㅙ': 'ㅗㅐ', 'ㅚ': 'ㅗㅣ', 'ㅝ': 'ㅜㅓ', 'ㅞ': 'ㅜㅔ', 'ㅟ': 'ㅜㅣ', 'ㅢ': 'ㅡㅣ'}


def _strokes(d, shape, box, size, w):
    x0, y0, x1, y1 = box
    at = lambda p: ((x0+(x1-x0)*p[0])*size, (y0+(y1-y0)*p[1])*size)
    h = w*size/2
    # Lines one over another grow thinner where they have little room.
    rows = {p[1] for s in shape if s[0] != 'o' for a, b in zip(s, s[1:]) if a[1] == b[1] for p in (a, b)}
    t = min(h, (y1-y0+w)/(2*len(rows)-1)*size/2*1.02) if len(rows) > 1 else h
    y0, y1 = y0-(h-t)/size, y1+(h-t)/size
    for s in shape:
        if s[0] == 'o':
            (cx, cy), rx, ry = at(s[1:3]), (x1-x0)*s[3]*size, (y1-y0)*s[4]*size
            t = min(h, (ry+h)*.42)
            d.ellipse((cx-rx-h, cy-ry-h, cx+rx+h, cy+ry+h), fill=255)
            d.ellipse((cx-rx+h, cy-ry-h+2*t, cx+rx-h, cy+ry+h-2*t), fill=0)
            continue
        pts = [at(p) for p in s]
        for (a, b), (c, e) in zip(pts, pts[1:]):
            if abs(a-c) < .5 or abs(b-e) < .5:
                d.rectangle((min(a, c)-h, min(b, e)-t, max(a, c)+h, max(b, e)+t), fill=255)
            else:
                l = ((c-a)**2+(e-b)**2)**.5
                u, v = (c-a)/l*h, (e-b)/l*h
                d.polygon([(a-v, b+u), (a+v, b-u), (c+v, e-u), (c-v, e+u)], fill=255)
                d.ellipse((a-h, b-h, a+h, b+h), fill=255)


def _consonant(d, c, box, size, w):
    if c in TWICE:
        x0, y0, x1, y1 = box
        m, g = (x0+x1)/2, w*.75
        for part in ((x0, y0, m-g, y1), (m+g, y0, x1, y1)):
            _strokes(d, CONSONANT[TWICE[c]], part, size, w*.86)
    else:
        _strokes(d, CONSONANT[c], box, size, w)


def trace(d, ch, big, w=.105):
    """Its strokes, on anything that draws rectangles, polygons and ellipses."""
    n = ord(ch)-0xAC00
    lead, vowel, tail = LEAD[n//588], VOWEL[n % 588//28], TAIL[n % 28]
    t, low = w/2, .585 if tail != ' ' else .95
    if vowel in UPRIGHT:
        _consonant(d, lead, (.07+t, .10+t, .55-t, (low if tail != ' ' else .86)-t-.04), big, w)
        _strokes(d, UPRIGHT[vowel], (.62+t, .05+t, .97-t, low-t), big, w)
    elif vowel in FLAT:
        mid = .33 if tail != ' ' else .50
        _consonant(d, lead, (.17+t, .07+t, .83-t, mid-t+.02), big, w)
        _strokes(d, FLAT[vowel], (.04+t, mid+.05, .96-t, (.60 if tail != ' ' else .93)-t), big, w)
    else:
        a, b = BOTH[vowel]
        mid = .33 if tail != ' ' else .48
        _consonant(d, lead, (.09+t, .08+t, .56-t, mid-t+.02), big, w)
        _strokes(d, FLAT[a], (.03+t, mid+.05, .62-t, (.58 if tail != ' ' else .84)-t), big, w)
        _strokes(d, UPRIGHT[b], (.66+t, .05+t, .97-t, low-t), big, w)
    if tail != ' ':
        _consonant(d, tail, (.17+t, .635+t, .90-t, .98-t), big, w)


def syllable(ch, size, w=.105):
    """White on black, three times as fine as asked."""
    im = Image.new('L', (size*3, size*3))
    trace(ImageDraw.Draw(im), ch, size*3, w)
    return im.resize((size, size), Image.LANCZOS)


def word(text, size, w=.105, gap=.04):
    """A line of it, as a mask."""
    step = int(size*(1+gap))
    wide = sum(step if c != ' ' else size//3 for c in text)
    out, x = Image.new('L', (max(1, wide), size)), 0
    for c in text:
        if c != ' ':
            out.paste(syllable(c, size, w), (x, 0))
            x += step
        else:
            x += size//3
    return out.crop((0, 0, max(1, x-int(size*gap)), size))


if __name__ == '__main__':
    lines = ['하늘 갤러리 달빛 마당', '해달 데이터 새봄 의원', '별마루 공방 카페 타워', '접수 안내 출구 계단 창고', '화장실 소화기 위험 고전압', '출입금지 안전제일 대기실', '책방 빵집 안경 문구 꽃집', '공사중 서버실 주의 층']
    im = Image.new('L', (1100, 100*len(lines)))
    for i, l in enumerate(lines):
        im.paste(word(l, 86), (10, 100*i+7))
    im.save('build/mq/hangul.png')
