"""A slow, lossy network between the clients and a server on this computer.

    python tools/red_lenta.py LISTEN SERVER [round trip in ms=100] [loss in %=2] [jitter in ms=8]

Clients connect to 127.0.0.1:LISTEN; everything goes on to 127.0.0.1:SERVER
half a trip later, and back the same way, except what gets lost (each way).
Every five seconds it says what went through: which side went quiet, if one did.
"""
import heapq
import random
import selectors
import socket
import sys
import time

listen, server = int(sys.argv[1]), int(sys.argv[2])
trip, loss, jitter = (float(sys.argv[i]) if len(sys.argv) > i else d for i, d in ((3, 100.), (4, 2.), (5, 8.)))
random.seed(5)
if sys.platform == 'win32':
    import ctypes
    ctypes.windll.winmm.timeBeginPeriod(1)

front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
front.bind(('127.0.0.1', listen))
front.setblocking(False)
wait = selectors.DefaultSelector()
wait.register(front, selectors.EVENT_READ, None)
backs, late, count = {}, [], 0
up = down = lost = 0
report = time.perf_counter()+5
print(f'127.0.0.1:{listen} -> {server}: {trip:.0f} ms, {loss:.0f} %', flush=True)
while True:
    now = time.perf_counter()
    if now > report:
        print(f'{len(backs)} clients, {up} to the server, {down} back, {lost} lost, {len(late)} on their way', flush=True)
        report, up, down, lost = now+5, 0, 0, 0
    while late and late[0][0] <= now:
        _, _, out, data, to = heapq.heappop(late)
        try:
            out.sendto(data, to)
        except OSError:
            pass
    pause = min(.05, max(0., late[0][0] - time.perf_counter())) if late else .05
    for key, _ in wait.select(pause):
        while True:
            try:
                data, who = key.fileobj.recvfrom(65535)
            except BlockingIOError:
                break
            except ConnectionResetError:
                continue
            if key.data is None:
                if who not in backs:
                    backs[who] = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    backs[who].bind(('127.0.0.1', 0))
                    backs[who].setblocking(False)
                    wait.register(backs[who], selectors.EVENT_READ, who)
                out, to = backs[who], ('127.0.0.1', server)
            else:
                out, to = front, key.data
            up, down = up+(key.data is None), down+(key.data is not None)
            if random.random() * 100 < loss:
                lost += 1
                continue
            count += 1
            delay = max(0., trip / 2 + random.uniform(-jitter, jitter) / 2) / 1000
            heapq.heappush(late, (time.perf_counter() + delay, count, out, data, to))
