"""The pictures of Haneul: leaves, signs, screens, labels and floor paint.

python tools/haneul/pictures.py [folder with the ambientCG zips unpacked]

Each sheet is 1024 x 1024: art/haneul/mat/pic_NAME.png (colour and cut-out),
pic_NAME_n.jpg if it has relief, and pictures.json with how it shines and
where each thing is in it. The leaves are CC0 from ambientCG (docs/haneul/
LICENCIAS.md); all the rest is drawn here, letters included.
"""
import json
import random
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
sys.path.insert(0, str(Path(__file__).resolve().parent))
from hangul import word

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'art'/'haneul'/'mat'
SIDE, K = 1024, 4
REGIONS, SHEETS = {}, []
NAVY, WHITE, YELLOW, INK = '#12304f', '#f1f1ec', '#f2c21a', '#17191b'


def latin(size, bold=True):
    f = ImageFont.truetype(str(ROOT/'assets'/'ui'/('Jura-DemiBold.ttf' if bold else 'OpenSans.ttf')), size)
    return f


class Pen:
    """Draws K times larger than it is told to, so that what comes out of it has smooth edges."""
    def __init__(self, im):
        self.to = ImageDraw.Draw(im)

    def __getattr__(self, what):
        call = getattr(self.to, what)

        def draw(where, *rest, **more):
            flat = [c for p in where for c in (p if isinstance(p, (tuple, list)) else (p,))]
            if what in ('rectangle', 'ellipse', 'arc', 'pieslice', 'rounded_rectangle'):      # their last pixel is in
                flat = [flat[0]*K, flat[1]*K, max(flat[0]*K, (flat[2]+1)*K-1), max(flat[1]*K, (flat[3]+1)*K-1)]
            else:
                flat = [(c+.5)*K for c in flat]
            if what == 'line' or 'width' in more:
                more['width'] = round(more.get('width', 1)*K)
            if what == 'rounded_rectangle':
                more = {**more, 'radius': more.get('radius', rest[0] if rest else 0)*K}
                rest = rest[1:]
            return call(flat, *rest, **more)
        return draw


class Sheet:
    def __init__(self, name, rough, metal=0., back=(0, 0, 0, 0)):
        self.name, self.im, self.relief = name, Image.new('RGBA', (SIDE*K, SIDE*K), back), None
        self.draw = Pen(self.im)
        SHEETS.append(dict(name=name, rough=rough, metal=metal))

    def region(self, name, x, y, w, h):
        REGIONS[name] = [len(SHEETS)-1, x/SIDE, y/SIDE, (x+w)/SIDE, (y+h)/SIDE]

    def hangul(self, text, x, y, size, colour, w=.105, centre=False):
        m = word(text, size*K, w)
        self.im.paste(Image.new('RGBA', m.size, colour), (int(x*K-(m.width/2 if centre else 0)), int(y*K)), m)
        return m.width/K

    def latin(self, text, x, y, size, colour, spread=0, bold=True, centre=False):
        f, x, y, spread = latin(size*K, bold), x*K, y*K, spread*K
        wide = sum(f.getlength(c)+spread for c in text)-spread
        if centre:
            x -= wide/2
        for c in text:
            self.draw.to.text((x, y), c, font=f, fill=colour)
            x += f.getlength(c)+spread
        return wide/K

    def save(self):
        if self.im.width > SIDE*2:                      # kept at twice the size it was thought at
            self.im = self.im.convert('RGBa').resize((SIDE*2, SIDE*2), Image.BOX).convert('RGBA')
        a = np.asarray(self.im).astype(np.float32)
        # Under the cut-out goes the colour next to it, or the edges would show a halo.
        solid = a[..., 3:] > 100
        if not solid.all():
            c, m = Image.fromarray((a[..., :3]*solid).astype(np.uint8)), Image.fromarray((solid[..., 0]*255).astype(np.uint8))
            fill = a[..., :3]*solid
            known = solid.astype(np.float32)
            for r in (2, 6, 16, 48, 160):
                cc = np.asarray(c.filter(ImageFilter.GaussianBlur(r))).astype(np.float32)
                mm = np.asarray(m.filter(ImageFilter.GaussianBlur(r))).astype(np.float32)[..., None]/255
                new = (known < .5) & (mm > .02)
                fill = np.where(new, cc/np.maximum(mm, .02), fill)
                known = np.where(new, 1, known)
            a[..., :3] = np.clip(fill, 0, 255)
        Image.fromarray(a.astype(np.uint8)).save(OUT/f'pic_{self.name}.png', optimize=True)
        if self.relief:
            self.relief.save(OUT/f'pic_{self.name}_n.jpg', quality=90)


def blots(mask):
    """The box around each separate blot, looked for four pixels at a time."""
    small = mask.reshape(SIDE//4, 4, SIDE//4, 4).any((1, 3))
    seen, out = np.zeros_like(small), []
    for y, x in zip(*np.nonzero(small)):
        if seen[y, x]:
            continue
        todo, seen[y, x], xs, ys = [(y, x)], True, [], []
        while todo:
            b, a = todo.pop()
            xs.append(a)
            ys.append(b)
            for j in range(max(0, b-1), min(SIDE//4, b+2)):
                for i in range(max(0, a-1), min(SIDE//4, a+2)):
                    if small[j, i] and not seen[j, i]:
                        seen[j, i] = True
                        todo.append((j, i))
        out.append((min(xs)*4, min(ys)*4, (max(xs)-min(xs)+1)*4, (max(ys)-min(ys)+1)*4))
    return out


def leaves(source):
    """Colour, cut-out and relief as they come; where each leaf is, found out."""
    for name, folder, rough, tint in (('maple', 'LeafSet010', .55, (.62, .74, .50)), ('oval', 'LeafSet009', .5, (.52, .66, .46)),
                                      ('blades', 'Foliage001', .55, (.80, .86, .72)), ('flowers', 'FlowerSet001', .6, (.95, .95, .95))):
        read = lambda k: Image.open(source/folder/f'{folder}_1K-JPG_{k}.jpg').resize((SIDE, SIDE), Image.LANCZOS)
        s = Sheet(name, rough)
        c = np.asarray(read('Color').convert('RGB')).astype(np.float32)*np.array(tint)
        s.im = Image.fromarray(np.dstack([np.clip(c, 0, 255), np.asarray(read('Opacity').convert('L'))]).astype(np.uint8))
        s.relief = read('NormalGL').convert('RGB')
        k = 0
        for x, y, w, h in blots(np.asarray(s.im)[..., 3] > 90):
            if h*w > 3500:
                s.region(f'{name}{k}', x-2, y-2, w+4, h+4)
                k += 1
        print(name, k)
        s.save()


def names():
    """What goes small under the raised letters of the fronts (street.name_sign)."""
    s = Sheet('names', .45, back=(0, 0, 0, 255))
    for i, (key, back, ink, small) in enumerate((('gallery', '#0f8296', WHITE, 'HANEUL GALLERY'), ('court', '#8d3f2c', '#f3ead8', 'DALBIT COURT'),
                                                 ('data', '#1d2a36', YELLOW, 'HAEDAL DATA'), ('clinic', '#f0f3f1', '#13568f', 'SAEBOM CLINIC'),
                                                 ('works', '#c84a22', WHITE, 'BYEOLMARU WORKSHOP'), ('cafe', '#2d2622', '#f0c690', 'BYEOLMARU CAFE'))):
        y = i*110
        s.draw.rectangle((0, y, SIDE, y+110), fill=back)
        wide = s.latin(small, 10, y+18, 62, ink, 12)
        s.region('name_'+key, 0, y+8, min(SIDE, round(wide+20)), 94)
    s.save()


def arrow(d, cx, cy, r, turn, fill):
    import math
    a = math.radians(turn)
    at = lambda x, y: (cx+(x*math.cos(a)-y*math.sin(a))*r, cy+(x*math.sin(a)+y*math.cos(a))*r)
    d.polygon([at(1, 0), at(.15, -.8), at(.15, -.25), at(-.9, -.25), at(-.9, .25), at(.15, .25), at(.15, .8)], fill=fill)


def panels():
    """What hangs from the ceilings and stands by the doors."""
    s = Sheet('panels', .4, back=(0, 0, 0, 255))
    items = [('info', NAVY, WHITE, '안내', 'INFORMATION', 0), ('desk', NAVY, WHITE, '접수', 'RECEPTION', 0), ('exit', '#0b7a45', WHITE, '출구', 'EXIT', 0), ('exit_l', '#0b7a45', WHITE, '출구', 'EXIT', 180),
             ('stairs', YELLOW, NAVY, '계단', 'STAIRS', -45), ('store', YELLOW, NAVY, '창고', 'STORAGE', 0), ('rest', NAVY, WHITE, '화장실', 'RESTROOM', 0), ('wait', NAVY, WHITE, '대기실', 'WAITING ROOM', 180),
             ('server', '#1d2a36', YELLOW, '서버실', 'SERVER ROOM', 0), ('books', '#e7dfcf', '#7a2f22', '책방', 'BOOKS', None), ('bread', '#d99a4a', '#3b2415', '빵집', 'BAKERY', None), ('glasses', '#eef0ee', '#187a8c', '안경', 'OPTICIAN', None),
             ('paper', '#e3b51e', '#23303a', '문구', 'STATIONERY', None), ('flowers', '#2f5d46', '#f2e8da', '꽃집', 'FLOWERS', None)]
    for i, (key, back, ink, big, small, way) in enumerate(items):
        x, y = i % 2*512, i//2*146
        s.draw.rectangle((x, y, x+511, y+145), fill=back)
        left = x+26
        if way is not None:
            s.draw.ellipse((x+22, y+23, x+122, y+123), outline=ink, width=6)
            arrow(s.draw, x+72, y+73, 34, way, ink)
            left = x+150
        s.hangul(big, left, y+22, 74, ink)
        s.latin(small, left+2, y+102, 24, ink, 3)
        s.region('panel_'+key, x, y, 512, 146)
    s.save()


def screens():
    """They shine: a queue board, a directory, consoles and three posters."""
    s = Sheet('screens', .25, back=(3, 5, 8, 255))
    d = s.draw
    rng = random.Random(5)
    # The queue of the clinic, 640 x 256.
    d.rectangle((0, 0, 640, 256), fill='#06131f')
    d.rectangle((0, 0, 640, 52), fill='#1463a5')
    s.hangul('접수', 18, 9, 34, WHITE)
    s.hangul('대기', 330, 9, 34, WHITE)
    for i, (n, w) in enumerate((('147', '3'), ('148', '1'), ('149', '2'))):
        y = 66+i*62
        s.latin(n, 26, y, 46, '#ff5a3c' if i == 0 else '#ffc24a', 4)
        arrow(d, 220, y+28, 20, 0, '#5fd38a')
        s.latin(w, 268, y, 46, '#ffffff', 0)
        for k in range(5):
            s.latin(str(150+i*5+k), 336+k*60, y+10, 28, '#8fc7ef', 1)
    s.region('screen_queue', 0, 0, 640, 256)
    # Consoles, 384 x 256 each.
    for q, (x, y) in enumerate(((640, 0), (0, 256), (384, 256))):
        d.rectangle((x, y, x+383, y+255), fill='#071018')
        d.rectangle((x, y, x+383, y+20), fill='#12324a')
        tone = ('#39d0a0', '#f0b429', '#4bb4ff')[q]
        for k in range(3):
            pts, v = [], .5
            for i in range(60):
                v = min(.95, max(.05, v+rng.uniform(-.13, .13)))
                pts.append((x+14+i*3.6, y+36+k*70+(1-v)*52))
            d.line(pts, fill=tone if k == 0 else '#3b7ea8', width=2)
            d.rectangle((x+12, y+32+k*70, x+230, y+92+k*70), outline='#173246')
        for k in range(9):
            w = rng.uniform(30, 128)
            d.rectangle((x+244, y+34+k*24, x+372, y+48+k*24), fill='#0d2231')
            d.rectangle((x+244, y+34+k*24, x+244+w, y+48+k*24), fill=tone if w < 110 else '#e5533a')
        s.region(f'screen_console{q}', x, y, 384, 256)
    # The directory of the galleries, 256 x 512.
    x, y = 768, 256
    d.rectangle((x, y, x+255, y+511), fill='#0c2a33')
    s.hangul('안내', x+18, y+18, 44, WHITE)
    for k, (f, a, b) in enumerate((('4', '전망', 'ROOF'), ('3', '문구', 'STATIONERY'), ('2', '책방', 'BOOKS'), ('1', '빵집', 'BAKERY'), ('B1', '주차', 'PARKING'))):
        yy = y+92+k*78
        d.rectangle((x+14, yy, x+241, yy+66), fill='#133e4a' if k != 3 else '#1c9fb2')
        s.latin(f, x+24, yy+10, 36, YELLOW)
        s.hangul(a, x+92, yy+8, 32, WHITE)
        s.latin(b, x+93, yy+43, 15, '#bfe3ea', 1)
    s.region('screen_directory', x, y, 256, 512)
    # Posters, 256 x 512: plain shapes, nobody's trademark.
    for q, (back, a, b, big) in enumerate((('#e9e2d2', '#d8562b', '#1c4f63', '새봄'), ('#123a4a', '#f2c21a', '#e8745a', '달빛'), ('#e8b93a', '#1f3a34', '#f5efe0', '하늘'))):
        x, y = q*256, 512
        d.rectangle((x, y, x+255, y+511), fill=back)
        if q == 0:
            for k in range(6):
                d.pieslice((x+28, y+60+k*30, x+228, y+260+k*30), 180, 360, fill=a if k % 2 == 0 else back)
        elif q == 1:
            d.ellipse((x+60, y+60, x+200, y+200), fill=a)
            for k in range(5):
                d.polygon([(x, y+240+k*26), (x+80+k*18, y+190+k*22), (x+256, y+262+k*22), (x+256, y+400), (x, y+400)], fill=('#1d566a', '#276b7c', b, '#b94f44', '#7e2f35')[k])
        else:
            for k in range(7):
                d.rectangle((x+24+k*31, y+330-k*36, x+48+k*31, y+360), fill=a if k % 2 else b)
        s.hangul(big, x+24, y+392, 72, a if q == 0 else WHITE if q == 1 else a)
        s.latin(('OPEN DAY', 'NIGHT WALK', 'SKY FLOOR')[q], x+26, y+472, 20, b if q != 1 else WHITE, 4)
        s.region(f'poster{q}', x, y, 256, 512)
    # An LED strip, 1024 long is not needed: 256 x 64 tiles below the directory.
    d.rectangle((768, 768, 1023, 1023), fill='#04070a')
    for k, (t, c) in enumerate((('안전제일', '#ffb52e'), ('서버실', '#4be08c'), ('주의', '#ff5a3c'), ('공사중', '#ffb52e'))):
        m = word(t, 14, .13)
        big = m.resize((m.width*4, 56), Image.NEAREST)
        dots = Image.new('L', big.size)
        dd, px = ImageDraw.Draw(dots), m.load()
        for i in range(m.width):
            for j in range(14):
                if px[i, j] > 90:
                    dd.ellipse((i*4, j*4, i*4+2, j*4+2), fill=255)
        dots = dots.resize((big.width*K, big.height*K), Image.BICUBIC)
        s.im.paste(Image.new('RGBA', dots.size, c), ((768+max(0, (256-big.width)//2))*K, (768+k*64+4)*K), dots)
        s.region(f'led{k}', 768, 768+k*64, 256, 64)
    s.save()


def labels():
    """Small print: warnings, nameplates, cartons, books, a clock."""
    s = Sheet('labels', .5, back=(0, 0, 0, 255))
    d = s.draw
    rng = random.Random(9)

    def warn(x, y, w, h, back, ink, big, small, mark=True):
        d.rectangle((x, y, x+w-1, y+h-1), fill=back)
        d.rectangle((x+6, y+6, x+w-7, y+h-7), outline=ink, width=4)
        left = x+22
        if mark:
            m = h*.62
            d.polygon([(left+m/2, y+h*.17), (left, y+h*.8), (left+m, y+h*.8)], fill=ink)
            d.polygon([(left+m*.55, y+h*.32), (left+m*.36, y+h*.58), (left+m*.49, y+h*.58), (left+m*.42, y+h*.75), (left+m*.66, y+h*.49), (left+m*.52, y+h*.49)], fill=back)
            left += m+16
        s.hangul(big, left, y+h*.17, int(h*.42), ink)
        s.latin(small, left+1, y+h*.66, int(h*.17), ink, 2)
    for k, (key, *a) in enumerate((('volt', YELLOW, INK, '고전압', 'HIGH VOLTAGE'), ('danger', '#c92a1e', WHITE, '위험', 'DANGER'), ('keep', WHITE, '#c92a1e', '출입금지', 'NO ENTRY'),
                                   ('safety', '#0b7a45', WHITE, '안전제일', 'SAFETY FIRST'), ('works_', YELLOW, INK, '공사중', 'UNDER CONSTRUCTION'), ('care', YELLOW, INK, '주의', 'CAUTION'),
                                   ('fire', '#c92a1e', WHITE, '소화기', 'FIRE EXTINGUISHER'), ('server_', '#1d2a36', YELLOW, '서버실', 'AUTHORISED ONLY'))):
        warn(k % 2*512, k//2*128, 512, 128, *a, mark=key in ('volt', 'danger', 'care', 'works_'))
        s.region('label_'+key, k % 2*512, k//2*128, 512, 128)
    # Spines of books, 512 x 128, three rows.
    for r in range(3):
        x, y = 0, 512+r*128
        d.rectangle((x, y, 511, y+127), fill='#15110e')
        while x < 508:
            w, h = rng.randint(9, 26), rng.randint(84, 122)
            c = rng.choice(('#7b2d26', '#1f4e5f', '#d8cdb4', '#2f4b3a', '#b8862d', '#3b3a5c', '#a8a39a', '#c7693f', '#e4ddcc', '#51626b'))
            d.rectangle((x, y+127-h, x+w-2, y+127), fill=c)
            d.rectangle((x+2, y+127-h+10, x+w-4, y+127-h+12), fill='#e9dfc4')
            d.rectangle((x+w//2-2, y+127-h+22, x+w//2+1, y+127-h+22+rng.randint(20, 46)), fill='#efe6cf')
            x += w
        s.region(f'books{r}', 0, 512+r*128, 512, 128)
    # A carton's side, a clock, a plug of a rack, a paper on a wall.
    x, y = 512, 512
    d.rectangle((x, y, x+255, y+255), fill='#a97e52')
    for k in range(40):
        yy = y+rng.randint(0, 255)
        d.line((x, yy, x+255, yy), fill=rng.choice(('#a67b50', '#ad8256', '#a4794d')))
    d.rectangle((x, y+112, x+255, y+142), fill='#c9a878')
    s.hangul('주의', x+20, y+22, 52, '#3a2716')
    for k in range(2):
        arrow(d, x+190+k*36, y+206, 24, -90, '#3a2716')
    s.latin('FRAGILE', x+20, y+190, 30, '#3a2716', 2)
    s.region('carton', x, y, 256, 256)
    x, y = 768, 512
    d.rectangle((x, y, x+255, y+255), fill='#e9e9e4')
    import math
    for k in range(60):
        a = k*math.pi/30
        r = 92 if k % 5 == 0 else 104
        d.line((x+128+math.sin(a)*r, y+128-math.cos(a)*r, x+128+math.sin(a)*114, y+128-math.cos(a)*114), fill=INK, width=6 if k % 5 == 0 else 2)
    d.line((x+128, y+128, x+128-52, y+128-34), fill=INK, width=9)
    d.line((x+128, y+128, x+128+16, y+128-92), fill=INK, width=6)
    d.line((x+128, y+148, x+128, y+36), fill='#c92a1e', width=2)
    s.region('clock', x, y, 256, 256)
    x, y = 512, 768                                # what hangs on a notice board
    d.rectangle((x, y, x+511, y+255), fill='#8a6a45')
    for k in range(11):
        px, py, w, h = x+14+k % 6*82, y+14+k//6*118, rng.randint(58, 76), rng.randint(78, 104)
        c = rng.choice(('#f3f1ea', '#f3e6b0', '#d8e8ee', '#f0d4cb', '#f3f1ea'))
        d.rectangle((px, py, px+w, py+h), fill=c)
        d.rectangle((px+6, py+8, px+w-8, py+18), fill=rng.choice(('#1463a5', '#c92a1e', '#2f5d46', INK)))
        for j in range(5):
            d.rectangle((px+6, py+28+j*12, px+6+rng.randint(20, w-14), py+31+j*12), fill='#8b8f90')
    s.region('notices', x, y, 512, 256)
    s.save()


def paints():
    """Paint on the floor and soot on the walls, worn at the edges."""
    s = Sheet('paints', .55)
    d = s.draw
    # A stripe, an arrow, number of each zone, a crossing, a parking of trolleys.
    d.rectangle((256, 0, 767, 255), fill=YELLOW)
    for k in range(-3, 12):
        d.polygon([(256+k*64, 255), (256+k*64+32, 255), (256+k*64+32+255, 0), (256+k*64+255, 0)], fill='#202224')
    for x in (0, 768):                             # what went over its ends
        d.rectangle((x, 0, x+255, 255), fill=(0, 0, 0, 0))
    s.region('paint_hazard', 256, 0, 512, 256)
    arrow(d, 128, 128, 116, 0, '#efeee6')
    s.region('paint_arrow', 0, 0, 256, 256)
    d.ellipse((780, 12, 1012, 244), outline='#efeee6', width=20)
    s.hangul('안전', 814, 84, 74, '#efeee6')
    s.region('paint_ring', 768, 0, 256, 256)
    for k, t in enumerate(('안내', '출구', '계단', '공방')):
        s.hangul(t, 128+k*256, 290, 108, '#efeee6', centre=True)
        s.latin(('INFO', 'EXIT', 'STAIRS', 'WORKS')[k], 128+k*256, 416, 48, '#efeee6', 4, centre=True)
        s.region(f'paint_word{k}', k*256, 256, 256, 256)
    for k, t in enumerate('1234'):
        s.latin(t, 128+k*256, 480, 230, '#efeee6', centre=True)
        s.region(f'paint_number{k}', k*256, 512, 256, 256)
    for k in range(6):
        d.rectangle((20+k*84, 790, 62+k*84, 1010), fill='#efeee6')
    s.region('paint_cross', 0, 768, 512, 256)
    rng = np.random.default_rng(3)
    a = np.asarray(s.im).astype(np.float32).copy()
    side = s.im.width
    noise = np.zeros((side, side), np.float32)
    for size, w in ((16, .2), (64, .3), (256, .3), (1024, .2)):
        noise += w*np.asarray(Image.fromarray((rng.random((size, size))*255).astype(np.uint8)).resize((side, side), Image.BICUBIC))/255
    a[..., 3] *= noise > .43
    a[..., :3] *= (.8+.3*noise)[..., None]
    s.im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    s.save()


def cells():
    """A solar module: twelve rows of half cells by six, with their busbars."""
    s = Sheet('cells', .10, back=(196, 200, 203, 255))
    d, rng = s.draw, random.Random(4)
    d.rectangle((6, 6, SIDE-7, SIDE-7), fill='#8f979e')
    for half in range(2):
        top, high = 20+half*498, 486
        for i in range(6):
            for j in range(12):
                x0, y0 = 22+i*163.5, top+j*high/12
                x1, y1 = x0+160, y0+high/12-2.4
                v = rng.uniform(-3, 3)
                d.rectangle((x0, y0, x1, y1), fill=(int(20+v), int(29+v), int(54+v*1.6)))
                for k in range(10):
                    x = x0+8+k*16
                    d.line((x, y0, x, y1), fill='#7c8894')
                for k in range(1, 6):
                    d.line((x0, y0+k*6.4, x1, y0+k*6.4), fill=(int(34+v), int(45+v), int(74+v)))
    for k in range(3):
        d.rectangle((160+k*330, 508, 200+k*330, 516), fill='#8e959b')
    s.region('solar', 0, 0, SIDE, SIDE)
    s.save()


def foliage():
    """House plants, leaf by leaf: outline, veins and the relief between them. Drawn at twice the size."""
    import math
    s = Sheet('foliage', .34)
    big = SIDE*2
    mask, vein, tone = (Image.new('L', (big, big), v) for v in (0, 0, 128))
    dm, dv, dt = ImageDraw.Draw(mask), ImageDraw.Draw(vein), ImageDraw.Draw(tone)
    rng = random.Random(8)

    def leaf(name, x, y, w, h, half, veins, lift, cuts=0, stem=.05, holes=False):
        """Its stem below; half(t) from 0 at the stem to 1 at the tip."""
        cx, base, high = x+w/2, y+h*(1-stem), h*(1-stem)-8
        at = lambda t, u: (cx+u*w/2, base-t*high)
        left = [at(k/80, -half(k/80)) for k in range(81)]
        right = [at(k/80, half(k/80)) for k in range(81)]
        dm.polygon(left+right[::-1], fill=255)
        dm.rectangle((cx-7, base-10, cx+7, y+h-2), fill=255)
        dv.line([at(-stem, 0), at(.5, 0), at(.97, 0)], fill=255, width=11)
        for k in range(veins):
            t = .05+.88*k/veins
            for m in (-1, 1):
                pts = []
                for j in range(9):
                    v = j/8
                    a = min(t+lift*v**1.35*(1-.35*t), .995)
                    pts.append(at(a, m*half(a)*v*.97))
                dv.line(pts, fill=190, width=5)
                for j in range(1, 8):                               # and the small ones between
                    p0, q = pts[j], pts[min(j+1, 8)]
                    dv.line([p0, (p0[0]+(q[0]-p0[0])*.3-m*2, p0[1]-high/veins*.42)], fill=80, width=2)
                if cuts and .10 < t < .86 and k % 1 == 0:         # the slits of a monstera, between vein and vein
                    e = min(t+.5*.88/veins+lift*(1-.35*t), .999)
                    a0 = t+.5*.88/veins
                    r = rng.uniform(.34, .52)
                    tip, out = at(a0+(e-a0)*r**1.35, m*half(a0)*r), []
                    for j in range(7):
                        v = r+(1.12-r)*j/6
                        a = min(a0+lift*v**1.35*(1-.35*a0), 1.02)
                        wide = .5*.88/veins*.62*math.sin(min(1, (v-r)/(1.1-r)*1.3+.12)*1.57)*high
                        c = at(a, m*max(half(min(a, 1)), .02)*v)
                        out.append((c, wide))
                    dm.polygon([tip]+[(c[0], c[1]-q) for c, q in out]+[(c[0], c[1]+q) for c, q in out[::-1]], fill=0)
                    if holes and .2 < t < .75:
                        c = at(a0+(e-a0)*.17, m*half(a0)*.2)
                        dm.ellipse((c[0]-11, c[1]-19, c[0]+11, c[1]+19), fill=0)
        s.region(name, x/2, y/2, w/2, h/2)
    heart = lambda t: (math.sin(math.pi*min(1, (t+.03)/1.03)**.62)**.8)*(1-.10*t) if t < 1 else 0
    for k in range(2):
        leaf(f'monstera{k}', k*700, 0, 700, 800, heart, 8+k, .20, 1, .07, k == 0)
    fiddle = lambda t: max(0, (.55+.45*math.sin(t*4.6-1.45))*(1-max(0, t-.86)**2*46))*min(1, t*9)**.5 if t < 1 else 0
    leaf('lyrata0', 1400, 0, 400, 640, fiddle, 8, .13)
    oval = lambda t: math.sin(math.pi*t**.86)**.72 if 0 < t < 1 else 0
    leaf('rubber0', 1800, 0, 248, 640, oval, 17, .05)
    # Swords, striped across.
    for k in range(2):
        x = 1400+k*150
        blade = lambda t: .82*min(1, .55+t*1.2)*(1-max(0, (t-.62)/.38)**2.2) if t < 1 else 0
        leaf(f'sword{k}', x, 660, 140, 1380, blade, 0, .1, stem=.0)
        for j in range(60):
            yy = 670+j*23+rng.randint(-6, 6)
            pts = [(x+i*14, yy+rng.randint(-9, 9)) for i in range(11)]
            dt.line(pts, fill=rng.choice((70, 90, 170, 185)), width=rng.randint(5, 12))
    # A frond, with its leaflets; and a spray of small round ones.
    for k in range(2):
        x, y, w, h = k*690, 820, 680, 1220
        cx = x+w/2
        dm.line([(cx, y+h-4), (cx, y+30)], fill=255, width=10)
        dv.line([(cx, y+h-4), (cx, y+30)], fill=255, width=8)
        n = 30
        for j in range(n):
            t = .14+.85*j/n
            l = w*.49*math.sin(math.pi*min(1, t*.86+.13))**.6*rng.uniform(.9, 1.04)
            for m in (-1, 1):
                a = math.radians(24+34*t+rng.uniform(-5, 5))
                p0 = (cx, y+h-t*h*.97)
                tip = (cx+m*l*math.cos(a), p0[1]-l*math.sin(a)*.95)
                mid = ((p0[0]+tip[0])/2, (p0[1]+tip[1])/2-l*.05)
                nx, ny, wide = -(tip[1]-p0[1])/l, (tip[0]-p0[0])/l, 13-4*t
                dm.polygon([p0, (mid[0]+nx*wide, mid[1]+ny*wide), tip, (mid[0]-nx*wide, mid[1]-ny*wide)], fill=255)
                dv.line([p0, mid, tip], fill=120, width=3)
                g = rng.randint(100, 156)
                dt.polygon([p0, (mid[0]+nx*wide, mid[1]+ny*wide), tip, (mid[0]-nx*wide, mid[1]-ny*wide)], fill=g)
        s.region(f'frond{k}', x/2, y/2, w/2, h/2)
    for k in range(3):                                               # chips of bark, seen from above
        x, y = 1720, 680+k*300
        pts = [(x+140+math.cos(a*.7)*(120+rng.randint(-26, 10)), y+100+math.sin(a*.7)*(62+rng.randint(-16, 10))) for a in range(9)]
        dm.polygon(pts, fill=255)
        dt.polygon(pts, fill=20)
        for j in range(9):
            dv.line([(x+20, y+50+j*12), (x+260, y+46+j*12+rng.randint(-8, 8))], fill=130, width=4)
        s.region(f'chip{k}', x/2, y/2, 140, 100)
    wide = np.random.default_rng(6)
    cloud = sum(np.asarray(Image.fromarray((wide.random((n, n))*255).astype('u1')).resize((SIDE, SIDE), Image.BICUBIC), 'f4')/255*w for n, w in ((12, .5), (60, .3), (300, .2)))
    small = lambda im, r=0: np.asarray((im.filter(ImageFilter.GaussianBlur(r)) if r else im).resize((SIDE, SIDE), Image.LANCZOS), 'f4')/255
    m, v, broad, t = small(mask), small(vein), small(vein, 16), small(tone, 2)
    green = np.array([44, 82, 34], 'f4')
    c = green*(.72+.5*cloud+.55*(t-.5)*2*.6)[..., None]*(1-.22*broad[..., None])
    c += v[..., None]*np.array([62, 66, 38])*.8
    bark = np.zeros((SIDE, SIDE), bool)
    bark[340:, 860:] = True
    c = np.where(bark[..., None], np.array([92, 62, 40])*(.5+.7*cloud+.5*v)[..., None], c)
    s.im = Image.fromarray(np.dstack([c.clip(0, 255), m*255]).astype('u1'))
    h = -broad*5.+v*1.1+cloud*.8
    nx, ny = (np.roll(h, -1, 1)-np.roll(h, 1, 1)), (np.roll(h, -1, 0)-np.roll(h, 1, 0))
    l = np.sqrt(nx*nx+ny*ny+1)
    s.relief = Image.fromarray((np.dstack([-nx/l*.5+.5, ny/l*.5+.5, 1/l*.5+.5])*255).clip(0, 255).astype('u1'))
    s.save()


def code(d, x, y, n, k, rng, ink='#15171a', back='#f4f4f0'):
    """Squares like those of a code to scan; it says nothing."""
    d.rectangle((x-k, y-k, x+n*k+k-1, y+n*k+k-1), fill=back)
    for i in range(n):
        for j in range(n):
            if rng.random() < .48:
                d.rectangle((x+i*k, y+j*k, x+i*k+k-1, y+j*k+k-1), fill=ink)
    for a, b in ((0, 0), (n-7, 0), (0, n-7)):
        d.rectangle((x+a*k, y+b*k, x+(a+7)*k-1, y+(b+7)*k-1), fill=ink)
        d.rectangle((x+(a+1)*k, y+(b+1)*k, x+(a+6)*k-1, y+(b+6)*k-1), fill=back)
        d.rectangle((x+(a+2)*k, y+(b+2)*k, x+(a+5)*k-1, y+(b+5)*k-1), fill=ink)


def bars(d, x, y, w, h, rng, ink='#15171a'):
    x1 = x+w
    while x < x1:
        k = rng.randint(1, 4)
        d.rectangle((x, y, min(x+k-1, x1), y+h), fill=ink)
        x += k+rng.randint(1, 4)


def lines(d, x, y, w, n, step, rng, ink='#7b8084', thick=2):
    for i in range(n):
        d.rectangle((x, y+i*step, x+rng.uniform(.45, 1)*w, y+i*step+thick), fill=ink)


def plates():
    """Small print on things: rating plates, gauges, tags, wrappers, covers."""
    import math
    s = Sheet('plates', .42, back=(150, 152, 150, 255))
    d, rng = s.draw, random.Random(21)
    # Rating plates, 256 x 160.
    for i, (key, title, kind, rows, back) in enumerate((
            ('ac', '실외기', 'OUTDOOR UNIT', ('MODEL  HN-090K', '220V~ 60Hz  1.9kW', 'R-32  0.98kg', 'IPX4   38.5kg'), '#d9dbd8'),
            ('motor', '전동기', 'INDUCTION MOTOR', ('MODEL  DM-132S', '380V 60Hz  5.5kW', '1755 r/min  IP55', 'S1  CONT.  62kg'), '#c2c6c8'),
            ('power', '배전반', 'DISTRIBUTION BOARD', ('MODEL  SB-3P4W', '380/220V  400A', 'Icu 25kA  60Hz', 'IP44'), '#1b1e21'),
            ('water', '저수조', 'WATER TANK', ('MODEL  ST-3000', '3000 L  95kg', 'PE  HD  FOOD GRADE', '10 mWG'), '#dfe3e4'))):
        x, y = i*256, 0
        ink = '#e8e8e4' if back == '#1b1e21' else '#17191b'
        d.rectangle((x, y, x+255, y+159), fill=back)
        d.rectangle((x+5, y+5, x+250, y+154), outline=ink, width=2)
        d.rectangle((x+5, y+5, x+250, y+44), fill=ink)
        s.hangul(title, x+12, y+10, 28, back)
        s.latin(kind, x+104, y+17, 14, back, 0)
        for k, t in enumerate(rows):
            s.latin(t, x+13, y+50+k*23, 15, ink)
            d.line((x+8, y+70+k*23, x+247, y+70+k*23), fill=ink)
        bars(d, x+14, y+142, 90, 8, rng, ink)
        code(d, x+206, y+104, 15, 2, rng, '#17191b', '#f1f1ec')
        s.region('plate_'+key, x, y, 256, 160)
    # Round faces, 128 x 128.
    for i in range(4):
        x, y = i*128, 160
        cx, cy = x+64, y+64
        d.rectangle((x, y, x+127, y+127), fill='#f2f2ee')
        for k in range(31):
            a = math.radians(-135+k*9)
            r = 46 if k % 5 == 0 else 51
            d.line((cx+math.sin(a)*r, cy-math.cos(a)*r, cx+math.sin(a)*57, cy-math.cos(a)*57), fill='#1a1c1e', width=2 if k % 5 == 0 else 1)
        d.arc((x+9, y+9, x+118, y+118), 5, 45, fill='#c92a1e', width=5)
        d.arc((x+9, y+9, x+118, y+118), 200, 320, fill='#2c8a4c', width=4)
        s.latin(('MPa', 'bar', 'A', '%')[i], cx, cy+22, 17, '#1a1c1e', centre=True)
        a = math.radians((-40, 15, 62, -90)[i])
        d.line((cx-math.sin(a)*12, cy+math.cos(a)*12, cx+math.sin(a)*46, cy-math.cos(a)*46), fill='#16181a', width=3)
        d.ellipse((cx-5, cy-5, cx+5, cy+5), fill='#16181a')
        s.region(f'gauge{i}', x, y, 128, 128)
    # An electricity meter, a keypad, a hazard sign, a code: 128 x 128.
    x, y = 512, 160
    d.rectangle((x, y, x+127, y+127), fill='#e4e5e1')
    d.rectangle((x+14, y+18, x+113, y+52), fill='#2b3530')
    s.latin('034718.6', x+20, y+24, 20, '#a9c4ae', 1)
    s.latin('kWh', x+16, y+58, 15, '#1a1c1e')
    bars(d, x+14, y+96, 70, 16, rng)
    d.ellipse((x+92, y+64, x+104, y+76), fill='#d8372a')
    lines(d, x+52, y+62, 34, 4, 7, rng, '#4a4e51')
    s.region('meter', x, y, 128, 128)
    x += 128
    d.rectangle((x, y, x+127, y+127), fill='#24282b')
    for k in range(12):
        a, b = x+12+k % 3*36, y+8+k//3*29
        d.rounded_rectangle((a, b, a+30, b+24), 4, fill='#d8dad6' if k < 9 or k == 10 else ('#c9483a' if k == 9 else '#4a9a62'))
        s.latin('123456789*0#'[k], a+15, b+1, 18, '#1a1c1e', centre=True)
    s.region('keypad', x, y, 128, 128)
    x += 128
    d.rectangle((x, y, x+127, y+127), fill=YELLOW)
    d.polygon([(x+64, y+14), (x+12, y+108), (x+116, y+108)], fill=INK)
    d.polygon([(x+64, y+32), (x+27, y+99), (x+101, y+99)], fill=YELLOW)
    d.polygon([(x+69, y+44), (x+48, y+74), (x+61, y+74), (x+54, y+95), (x+80, y+66), (x+66, y+66)], fill=INK)
    s.region('warn_volt', x, y, 128, 128)
    x += 128
    d.rectangle((x, y, x+127, y+127), fill='#f4f4f0')
    code(d, x+14, y+14, 25, 4, rng)
    s.region('scan_me', x, y, 128, 128)
    # Strips, 512 x 32: hazard, a rule, two flows.
    x, y = 0, 288
    d.rectangle((x, y, x+511, y+31), fill=YELLOW)
    for k in range(-1, 14):
        d.polygon([(x+k*40, y+31), (x+k*40+20, y+31), (x+k*40+51, y), (x+k*40+31, y)], fill=INK)
    s.region('strip_hazard', x, y, 512, 32)
    d.rectangle((0, 320, 511, 351), fill='#e3b51e')
    for k in range(64):
        d.line((k*8, 320, k*8, 320+(18 if k % 5 == 0 else 9)), fill=INK, width=1)
        if k % 5 == 0:
            s.latin(str(k//5), k*8+3, 332, 14, INK)
    s.region('strip_rule', 0, 320, 512, 32)
    for i, (c, t, big) in enumerate((('#2166a8', 'CHILLED WATER', '냉수'), ('#c2371f', 'FIRE MAIN', '소화'))):
        x, y = 512, 288+i*32
        d.rectangle((x, y, x+511, y+31), fill=c)
        for k in range(2):
            s.hangul(big, x+20+k*256, y+4, 24, WHITE)
            s.latin(t, x+76+k*256, y+8, 15, WHITE)
            arrow(d, x+226+k*256, y+16, 12, 0, WHITE)
        s.region(('strip_water', 'strip_fire')[i], x, y, 512, 32)
    # Tags, papers and stickers.
    x, y = 0, 352
    d.rectangle((x, y, x+127, y+191), fill='#2f8f57')
    d.ellipse((x+54, y+8, x+74, y+28), fill='#17191b')
    s.hangul('점검', x+64, y+36, 38, WHITE, centre=True)
    d.rectangle((x+8, y+84, x+119, y+183), fill='#f4f4ee')
    for k in range(5):
        d.line((x+8, y+84+k*20, x+119, y+84+k*20), fill='#8c9290')
        lines(d, x+14, y+92+k*20, 30, 1, 1, rng, '#3b4043')
        d.line((x+62, y+98+k*20, x+72+rng.randint(0, 9), y+90+k*20, x+92, y+99+k*20, x+108, y+92+k*20), fill='#24408a', width=2)
    s.region('tag_check', x, y, 128, 192)
    x = 128
    d.rectangle((x, y, x+127, y+191), fill='#f5f4ef')
    d.rectangle((x+10, y+10, x+70, y+18), fill='#26292c')
    lines(d, x+10, y+30, 104, 9, 9, rng)
    d.rectangle((x+10, y+118, x+117, y+178), outline='#7b8084')
    for k in range(3):
        d.line((x+10, y+133+k*15, x+117, y+133+k*15), fill='#a9adaf')
    d.line((x+50, y+118, x+50, y+178), fill='#a9adaf')
    s.region('sheet_form', x, y, 128, 192)
    x = 256
    d.rectangle((x, y, x+191, y+127), fill='#f7f6f1')
    d.rectangle((x, y, x+191, y+24), fill='#17191b')
    s.latin('FREIGHT  2/3', x+8, y+4, 15, WHITE)
    s.hangul('서울', x+10, y+32, 34, INK)
    lines(d, x+96, y+36, 84, 4, 8, rng, '#50565a')
    bars(d, x+10, y+82, 120, 34, rng)
    code(d, x+146, y+80, 17, 2, rng)
    s.region('label_freight', x, y, 192, 128)
    x, y = 256, 480
    d.rectangle((x, y, x+191, y+63), fill='#c92a1e')
    s.hangul('위험', x+8, y+10, 40, WHITE)
    lines(d, x+100, y+14, 80, 4, 10, rng, WHITE)
    s.region('sticker_red', x, y, 192, 64)
    # Wrappers round bottles, 288 x 96.
    for i, (c, a, big) in enumerate((('#1f6f8f', '#f2f4f0', '하늘'), ('#d8562b', '#fbe9c8', '달빛'), ('#2f7a4a', '#eef4e2', '새봄'), ('#f0ece0', '#7a2f22', '별마루'))):
        x, y = 448+i % 2*288, 352+i//2*96
        own = Image.new('RGBA', (288*K, 96*K), c)
        Pen(own).ellipse((150, -40, 270, 80), fill=a)
        s.im.paste(own, (x*K, y*K))
        s.hangul(big, x+14, y+16, 44, a)
        lines(d, x+16, y+70, 100, 2, 9, rng, a)
        bars(d, x+236, y+58, 40, 28, rng)
        s.region(f'wrap{i}', x, y, 288, 96)
    # Covers, 128 x 176: magazines and boxes.
    palette = (('#e9e2d2', '#c2482c', '#23303a'), ('#1d4e5f', '#f2c21a', '#f1ede2'), ('#d9dfe0', '#2f4b3a', '#c2482c'), ('#f0c8b0', '#5a2f4a', '#f7f0e4'),
               ('#26292c', '#d8b23a', '#e9e2d2'), ('#9ec3b8', '#1f3a4a', '#f7f0e4'), ('#efe9da', '#3b5fa0', '#c2482c'), ('#c2482c', '#f3e6c8', '#23303a'))
    for i, (c, a, b) in enumerate(palette):
        x, y = i*128, 544
        d.rectangle((x, y, x+127, y+175), fill=c)
        if i % 4 == 0:
            for k in range(4):
                d.rectangle((x+14+k*26, y+60+k*14, x+34+k*26, y+150), fill=a if k % 2 else b)
        elif i % 4 == 1:
            d.ellipse((x+24, y+58, x+104, y+138), fill=a)
            d.rectangle((x+20, y+112, x+108, y+152), fill=c)
            d.rectangle((x+20, y+118, x+108, y+122), fill=b)
        elif i % 4 == 2:
            for k in range(5):
                d.polygon([(x, y+176), (x+20+k*22, y+70+k*16), (x+60+k*22, y+176)], fill=(a, b)[k % 2])
        else:
            for k in range(6):
                for m in range(5):
                    d.ellipse((x+14+k*18, y+62+m*20, x+26+k*18, y+74+m*20), fill=a if (k+m) % 3 else b)
        s.hangul(('새봄', '별', '하늘', '마루', '공방', '달', '안내', '빛')[i], x+12, y+12, 34, a)
        s.region(f'cover{i}', x, y, 128, 176)
    # A plan to get out, 320 x 224; a menu, 256 x 304; keys, 384 x 128.
    x, y = 0, 720
    d.rectangle((x, y, x+319, y+223), fill='#f4f4f0')
    d.rectangle((x, y, x+319, y+34), fill='#0b7a45')
    s.hangul('대피', x+10, y+4, 26, WHITE)
    s.latin('EVACUATION PLAN', x+84, y+9, 17, WHITE)
    for q in ((14, 50, 306, 206), (14, 50, 110, 120), (110, 50, 200, 120), (200, 50, 306, 140), (14, 150, 90, 206), (170, 160, 306, 206)):
        d.rectangle((x+q[0], y+q[1], x+q[2], y+q[3]), outline='#23282b', width=3)
    d.line((x+60, y+100, x+60, y+135, x+185, y+135, x+185, y+150, x+300, y+150), fill='#1f9a5a', width=5)
    arrow(d, x+296, y+150, 12, 0, '#1f9a5a')
    d.ellipse((x+52, y+88, x+68, y+104), fill='#c92a1e')
    s.region('plan_exit', x, y, 320, 224)
    x = 320
    d.rectangle((x, y, x+255, y+303), fill='#211c19')
    s.hangul('별마루 카페', x+20, y+16, 36, '#f0c690')
    for k, t in enumerate(('AMERICANO', 'CAFE LATTE', 'FLAT WHITE', 'COLD BREW', 'YUJA TEA', 'BARLEY TEA', 'CROISSANT')):
        s.latin(t, x+22, y+76+k*30, 18, '#ece6da')
        s.latin(f'{4+k % 3}.{(5, 0, 8)[k % 3]}', x+198, y+76+k*30, 18, '#f0c690')
    s.region('menu', x, y, 256, 304)
    x = 576
    d.rectangle((x, y, x+383, y+127), fill='#1d2022')
    for r in range(5):
        a = x+6
        while a < x+376:
            w = min({(4, 4): 130}.get((r, int((a-x)//24)), 22 if rng.random() < .9 else 34), x+377-a)
            if w < 14:
                break
            d.rounded_rectangle((a, y+6+r*24, a+w-3, y+26+r*24), 3, fill='#34383b')
            d.rectangle((a+5, y+11+r*24, a+9, y+16+r*24), fill='#a9aeb0')
            a += w
    s.region('keys', x, y, 384, 128)
    x, y = 576, 848
    d.rectangle((x, y, x+191, y+175), fill='#e4dccb')                   # a box of medicines, and one of parts
    d.rectangle((x, y+110, x+191, y+140), fill='#1560a0')
    d.rectangle((x+22, y+24, x+42, y+84), fill='#2fa36b')
    d.rectangle((x+2+0, y+44, x+62, y+64), fill='#2fa36b')
    s.hangul('의원', x+80, y+30, 44, '#1560a0')
    s.region('box_care', x, y, 192, 176)
    x = 768
    d.rectangle((x, y, x+255, y+175), fill='#33383b')
    s.latin('BM-20', x+14, y+12, 44, '#e3b51e')
    d.rectangle((x+14, y+70, x+241, y+76), fill='#e3b51e')
    s.hangul('공방', x+14, y+92, 50, WHITE)
    lines(d, x+130, y+96, 100, 5, 11, rng, '#a9aeb0')
    s.region('box_tool', x, y, 256, 176)
    x, y = 0, 944
    d.rectangle((x, y, x+319, y+79), fill='#f2f2ee')                    # breakers in their row
    for k in range(10):
        a = x+4+k*31
        d.rectangle((a, y+4, a+28, y+75), fill='#e6e6e0', outline='#8b9092')
        d.rectangle((a+9, y+26, a+19, y+46), fill='#17191b')
        d.rectangle((a+10, y+27, a+18, y+34), fill='#c9ccca')
        s.latin(('C16', 'C20', 'C32')[k % 3], a+3, y+58, 11, '#17191b')
    s.region('breakers', x, y, 320, 80)
    s.save()


def displays():
    """More that shines: machines, tills and monitors."""
    import math
    s = Sheet('displays', .16, back=(4, 6, 9, 255))
    d, rng = s.draw, random.Random(33)
    # The panel of a machine, 384 x 256.
    d.rectangle((0, 0, 383, 255), fill='#0d1a24')
    d.rectangle((0, 0, 383, 34), fill='#1d6fa8')
    s.hangul('냉각기', 12, 4, 26, WHITE)
    s.latin('CH-1  RUN', 270, 8, 18, WHITE)
    for k, (t, v) in enumerate((('SUPPLY', '7.1 C'), ('RETURN', '12.3 C'), ('LOAD', '68 %'), ('FLOW', '41 L/s'))):
        x, y = 14+k % 2*184, 48+k//2*66
        d.rounded_rectangle((x, y, x+172, y+56), 5, fill='#17303f')
        s.latin(t, x+10, y+5, 14, '#8fc0d8')
        s.latin(v, x+10, y+22, 28, '#f2f6f6')
    for k in range(5):
        d.rounded_rectangle((14+k*72, 192, 78+k*72, 240), 5, fill=('#2c8a4c', '#b83a2a', '#33566a', '#33566a', '#33566a')[k])
    s.region('panel_machine', 0, 0, 384, 256)
    # A heart and its numbers, 384 x 256.
    x = 384
    for r, c in enumerate(('#4be08c', '#39c4e8', '#f0c23a')):
        y, pts = 20+r*78, []
        for i in range(260):
            u = (i % 65)/65
            v = math.exp(-((u-.3)/.018)**2)*1.-math.exp(-((u-.35)/.02)**2)*.35+math.exp(-((u-.6)/.05)**2)*.22 if r == 0 else .5+.4*math.sin(u*6.28)*math.exp(-u) if r == 1 else .4+.3*math.sin(u*6.28)
            pts.append((x+8+i, y+56-v*46))
        d.line(pts, fill=c, width=2)
        s.latin(('72', '98', '16')[r], x+286, y+4, 52, c)
    s.region('panel_heart', 384, 0, 384, 256)
    # A till, 256 x 256.
    x = 768
    d.rectangle((x, 0, x+255, 255), fill='#e9ebea')
    for k in range(12):
        a, b = x+8+k % 3*54, 10+k//3*60
        d.rounded_rectangle((a, b, a+48, b+52), 5, fill=('#c98a4a', '#5d7f6a', '#b8503a', '#4a6a8a')[k % 4])
        d.rectangle((a+6, b+38, a+40, b+42), fill='#f4f4f0')
    d.rectangle((x+174, 8, x+247, 180), fill='#ffffff')
    lines(d, x+180, 16, 60, 9, 14, rng, '#50565a')
    d.rounded_rectangle((x+174, 192, x+247, 246), 6, fill='#2c8a4c')
    s.region('panel_till', x, 0, 256, 256)
    # Desktops, 512 x 288.
    for q in range(2):
        x, y = q*512, 256
        d.rectangle((x, y, x+511, y+287), fill=('#20303c', '#e8eaeb')[q])
        if q == 0:
            for i in range(14):
                lines(d, x+30+rng.choice((0, 14, 28, 42)), y+40+i*16, rng.randint(80, 240), 1, 1, rng, rng.choice(('#7fc4d8', '#e0a860', '#a8cc8a', '#c8ccd0')), 6)
            d.rectangle((x+340, y+30, x+500, y+270), fill='#16232d')
            lines(d, x+352, y+44, 130, 12, 18, rng, '#5d7486', 5)
        else:
            d.rectangle((x, y, x+511, y+26), fill='#1f7a8c')
            for i in range(4):
                d.rectangle((x+20+i*122, y+44, x+128+i*122, y+100), fill='#ffffff')
                s.latin(str(rng.randint(100, 980)), x+30+i*122, y+50, 30, '#1f3a4a')
            for i in range(16):
                h = rng.randint(20, 130)
                d.rectangle((x+24+i*28, y+264-h, x+42+i*28, y+264), fill='#1f7a8c' if i % 5 else '#e0803a')
        s.region(f'desktop{q}', x, y, 512, 288)
    # Films of X rays, 256 x 320, and adverts that shine, 256 x 480.
    x, y = 0, 544
    d.rectangle((x, y, x+255, y+319), fill='#0a0e12')
    for k in range(9):
        w = 84-abs(k-4)*5
        for m in (-1, 1):
            d.arc((x+128+m*52-w//2, y+50+k*24, x+128+m*52+w//2, y+90+k*24), 180 if m < 0 else 180, 360, fill='#8fa4b0', width=5)
    for k in range(13):
        d.rounded_rectangle((x+118, y+30+k*20, x+138, y+46+k*20), 3, fill='#b8c8d0')
    d.line((x+40, y+44, x+118, y+30), fill='#a8bac4', width=7)
    d.line((x+216, y+44, x+138, y+30), fill='#a8bac4', width=7)
    s.region('film', x, y, 256, 320)
    for q, (c, a, b, big, small) in enumerate((('#0f4a5c', '#f6d9a8', '#e8745a', '하늘', 'ABOVE THE CITY'), ('#f3ead8', '#1f4a3c', '#d8562b', '마당', 'COURTYARD MARKET'), ('#33224a', '#f2c21a', '#7ac4d8', '달빛', 'NIGHT GALLERY'))):
        x, y = 256+q*256, 544
        d.rectangle((x, y, x+255, y+479), fill=c)
        if q == 0:
            d.ellipse((x+60, y+60, x+196, y+196), fill=a)
            for k in range(9):
                h = 60+(k*53) % 130
                d.rectangle((x+k*29, y+330-h, x+26+k*29, y+330), fill=b if k % 3 == 1 else '#0b3644')
        elif q == 1:
            for k in range(5):
                d.polygon([(x+20+k*8, y+190+k*28), (x+128, y+110+k*28), (x+236-k*8, y+190+k*28)], fill=a if k % 2 == 0 else b)
        else:
            for k in range(8):
                d.arc((x+20+k*12, y+50+k*12, x+236-k*12, y+266-k*12), 0, 200+k*18, fill=a if k % 2 else b, width=8)
        s.hangul(big, x+24, y+346, 74, a)
        s.latin(small, x+26, y+438, 18, a, 1)
        s.region(f'advert{q}', x, y, 256, 480)
    s.save()


if __name__ == '__main__':
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT/'build'/'dl'/'leaf'
    leaves(source)
    for make in (names, panels, screens, labels, paints, cells, plates, displays, foliage):
        make()
    (OUT/'pictures.json').write_text(json.dumps(dict(sheets=SHEETS, regions=REGIONS), indent=1)+'\n')
    print(len(SHEETS), 'sheets,', len(REGIONS), 'regions')
