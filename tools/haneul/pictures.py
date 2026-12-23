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
SIDE = 1024
REGIONS, SHEETS = {}, []
NAVY, WHITE, YELLOW, INK = '#12304f', '#f1f1ec', '#f2c21a', '#17191b'


def latin(size, bold=True):
    f = ImageFont.truetype(str(ROOT/'assets'/'ui'/('Jura-DemiBold.ttf' if bold else 'OpenSans.ttf')), size)
    return f


class Sheet:
    def __init__(self, name, rough, metal=0., back=(0, 0, 0, 0)):
        self.name, self.im, self.relief = name, Image.new('RGBA', (SIDE, SIDE), back), None
        self.draw = ImageDraw.Draw(self.im)
        SHEETS.append(dict(name=name, rough=rough, metal=metal))

    def region(self, name, x, y, w, h):
        REGIONS[name] = [len(SHEETS)-1, x/SIDE, y/SIDE, (x+w)/SIDE, (y+h)/SIDE]

    def hangul(self, text, x, y, size, colour, w=.105, centre=False):
        m = word(text, size, w)
        self.im.paste(Image.new('RGBA', m.size, colour), (int(x-(m.width/2 if centre else 0)), int(y)), m)
        return m.width

    def latin(self, text, x, y, size, colour, spread=0, bold=True, centre=False):
        f = latin(size, bold)
        wide = sum(f.getlength(c)+spread for c in text)-spread
        if centre:
            x -= wide/2
        for c in text:
            self.draw.text((x, y), c, font=f, fill=colour)
            x += f.getlength(c)+spread
        return wide

    def save(self):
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
    """The large ones, on the fronts."""
    s = Sheet('names', .45, back=(0, 0, 0, 255))
    y = 0
    for key, back, ink, big, small in (('gallery', '#0f8296', WHITE, '하늘 갤러리', 'HANEUL GALLERY'), ('court', '#8d3f2c', '#f3ead8', '달빛 마당', 'DALBIT COURT'),
                                       ('data', '#1d2a36', YELLOW, '해달 데이터', 'HAEDAL DATA'), ('clinic', '#f0f3f1', '#13568f', '새봄 의원', 'SAEBOM CLINIC'),
                                       ('works', '#c84a22', WHITE, '별마루 공방', 'BYEOLMARU WORKSHOP'), ('cafe', '#2d2622', '#f0c690', '별마루 카페', 'BYEOLMARU CAFE')):
        s.draw.rectangle((0, y, SIDE, y+170), fill=back)
        w = s.hangul(big, 40, y+22, 100, ink)
        s.latin(small, 44, y+128, 27, ink, 6)
        s.draw.rectangle((40+w+36, y+22, 40+w+42, y+150), fill=ink)
        cx, cy = 940, y+85
        if key in ('gallery', 'data', 'works', 'cafe', 'court'):          # a mark for each: sky, moon, sun, star
            if key == 'gallery':
                for i in range(3):
                    s.draw.rectangle((cx-50, cy-36+i*28, cx+50-i*26, cy-24+i*28), fill=ink)
            elif key == 'court':
                s.draw.ellipse((cx-44, cy-44, cx+44, cy+44), fill=ink)
                s.draw.ellipse((cx-22, cy-52, cx+58, cy+28), fill=back)
            elif key == 'data':
                for i in range(4):
                    for j in range(4):
                        s.draw.rectangle((cx-42+i*23, cy-42+j*23, cx-28+i*23, cy-28+j*23), fill=ink if (i*3+j*5) % 4 else '#4a5866')
            else:
                import math
                p = [(cx+math.sin(i*math.pi/4)*(48 if i % 2 == 0 else 15), cy-math.cos(i*math.pi/4)*(48 if i % 2 == 0 else 15)) for i in range(8)]
                s.draw.polygon(p, fill=ink)
        else:
            s.draw.rectangle((cx-13, cy-44, cx+13, cy+44), fill='#2fa36b')
            s.draw.rectangle((cx-44, cy-13, cx+44, cy+13), fill='#2fa36b')
        s.region('name_'+key, 0, y, SIDE, 170)
        y += 170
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
        s.im.paste(Image.new('RGBA', big.size, c), (768+max(0, (256-big.width)//2), 768+k*64+4), dots)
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
    # Arrow, number of each zone, a stripe, a crossing, a parking of trolleys.
    arrow(d, 128, 128, 116, 0, '#efeee6')
    s.region('paint_arrow', 0, 0, 256, 256)
    d.rectangle((256, 0, 767, 255), fill=YELLOW)
    for k in range(-3, 12):
        d.polygon([(256+k*64, 255), (256+k*64+32, 255), (256+k*64+32+255, 0), (256+k*64+255, 0)], fill='#202224')
    d.rectangle((768, 0, 1023, 255), fill=(0, 0, 0, 0))
    s.region('paint_hazard', 256, 0, 512, 256)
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
    noise = np.zeros((SIDE, SIDE), np.float32)
    for size, w in ((16, .2), (64, .3), (256, .3), (1024, .2)):
        noise += w*np.asarray(Image.fromarray((rng.random((size, size))*255).astype(np.uint8)).resize((SIDE, SIDE), Image.BICUBIC))/255
    a[..., 3] *= noise > .43
    a[..., :3] *= (.8+.3*noise)[..., None]
    s.im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    s.draw = ImageDraw.Draw(s.im)
    # Water marks and footprints of rust, soft ones by dots.
    c = np.zeros((256, 512), np.float32)
    yy, xx = np.mgrid[0:256, 0:512]
    c = np.exp(-((xx-256)/170.)**2*1.6-((yy-128)/85.)**2*1.6)+(noise[:256, :512]-.5)*1.3
    a = np.asarray(s.im).copy()
    a[768:, 512:, :3] = np.array([52, 47, 42])
    a[768:, 512:, 3] = np.clip((c-.30)*420, 0, 255)*(rng.random((256, 512)) < np.clip(c*1.1, 0, .95))
    s.im = Image.fromarray(a)
    s.region('stain', 512, 768, 512, 256)
    s.save()


if __name__ == '__main__':
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT/'build'/'dl'/'leaf'
    leaves(source)
    for make in (names, panels, screens, labels, paints):
        make()
    (OUT/'pictures.json').write_text(json.dumps(dict(sheets=SHEETS, regions=REGIONS), indent=1)+'\n')
    print(len(SHEETS), 'sheets,', len(REGIONS), 'regions')
