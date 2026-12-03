#!/usr/bin/env python3
"""ShopSim, шаг 5.56: «второй игрок» для проверки игры по сети без второго компьютера.

Скрипт говорит на том же языке, что и игра (UDP, пакет 160 байт, см. src/net.h): слушает пакеты игры, узнаёт из них,
где стоит игрок, и ставит рядом своего человека, машину или автобус.

    python3 tools/lan_peer.py                    # человек ходит по кругу перед игроком
    python3 tools/lan_peer.py --mode car         # машина ездит по кругу вокруг игрока
    python3 tools/lan_peer.py --mode parked      # машина с водителем стоит рядом: в неё можно сесть (E)
    python3 tools/lan_peer.py --mode taxi        # то же, но как только игрок сел - машина едет по кругу
    python3 tools/lan_peer.py --mode bus         # автобус с открытыми дверями стоит рядом: в него можно войти
    python3 tools/lan_peer.py --mode jet         # летит тем же рейсом, что и игрок: сидит в соседнем кресле

Игру запускать с включённой сетью (Настройки -> «Игра по сети») на этой же машине или в той же сети.
Если игра на этой же машине: ShopSim --lan --peer 127.0.0.1:47857
"""
import argparse, math, socket, struct, time

FMT = '<IHHII24s5f4BiII3f4B4f24s4ffi4B'
SIZE = struct.calcsize(FMT)
MAGIC = 0x314D5353

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--mode', default='walk', choices=['walk', 'stand', 'car', 'parked', 'taxi', 'bus', 'jet'])
    ap.add_argument('--name', default='Сосед')
    ap.add_argument('--port', type=int, default=47857, help='свой порт')
    ap.add_argument('--game', default='127.0.0.1:47856', help='адрес игры; пусто - только широковещательно')
    ap.add_argument('--seconds', type=float, default=120)
    ap.add_argument('--dist', type=float, default=4.0)
    ap.add_argument('--model', default='v_hatch80@white')
    ap.add_argument('--id', type=lambda v: int(v, 0), default=0x7FFFFFF0)
    ap.add_argument('--clock', type=float, default=-1, help='время суток в минутах (если id меньше, чем у игры, она подстроит часы)')
    ap.add_argument('--weather', type=int, default=0)
    a = ap.parse_args()
    assert SIZE == 160, SIZE
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    s.bind(('0.0.0.0', a.port))
    s.settimeout(0.02)
    targets = [('255.255.255.255', 47856)]
    if a.game:
        h, _, p = a.game.partition(':')
        targets.append((h, int(p or 47856)))
    seq, got, t0, game = 0, 0, time.time(), None
    spot, ride_t, last = None, 0.0, time.time()
    name = a.name.encode('utf-8')[:23]
    while time.time() - t0 < a.seconds:
        try:
            data, src = s.recvfrom(600)
            if len(data) == SIZE:
                f = struct.unpack(FMT, data)
                if f[0] == MAGIC and f[3] != a.id:
                    got += 1
                    game = dict(x=f[6], y=f[7], z=f[8], yaw=f[9], zone=f[11], veh=f[12], place=f[15], host=f[17], name=f[5].split(b'\0')[0].decode('utf-8', 'replace'),
                                clock=f[35], weather=f[37], id=f[3])
                    if got == 1 or got % 60 == 0:
                        print('PEER heard %s: pos %.1f %.1f %.1f zone=%d veh=%d place=%d host=%08x packets=%d' % (game['name'], game['x'], game['y'], game['z'], game['zone'], game['veh'], game['place'], game['host'], got), flush=True)
        except (socket.timeout, BlockingIOError):
            pass
        t = time.time() - t0
        gx, gy, gz, gyaw = (game['x'], game['y'], game['z'], game['yaw']) if game else (0.0, 0.0, 0.0, 0.0)
        fx, fz = math.sin(gyaw), math.cos(gyaw)              # куда смотрит игрок
        cx, cz = gx + fx * a.dist, gz + fz * a.dist           # точка перед игроком
        x, y, z, yaw, speed, veh, sit, flags = cx, gy, cz, gyaw + math.pi, 0.0, 0, 0, 0
        car = (0, 0.0, 0.0, 0.0, 0.0); bus = (0, 0.0, 0.0, 0.0, 0.0); lx = ly = lz = 0.0; host = 0
        if a.mode == 'walk':
            ang = t * 0.9
            x, z = cx + math.cos(ang) * 1.3, cz + math.sin(ang) * 1.3
            yaw, speed = math.atan2(-math.sin(ang), math.cos(ang)), 1.2
        elif a.mode == 'car':
            ang = t * 0.5; R = max(a.dist, 6.0)
            x, z = gx + math.cos(ang) * R, gz + math.sin(ang) * R
            cyaw = math.atan2(-math.sin(ang), math.cos(ang))
            car = (1, x, z, cyaw, 0.5 * R); veh = 1
        elif a.mode == 'parked':
            car = (1, cx, cz, gyaw + math.pi / 2, 0.0); veh = 1
        elif a.mode == 'taxi':
            now = time.time(); dtt = now - last; last = now
            if spot is None and game: spot = (cx, cz, gyaw + math.pi / 2)
            if spot:
                aboard = game and game['veh'] == 3 and game['host'] == a.id
                if aboard: ride_t += dtt
                R, v = 28.0, 7.0 if aboard else 0.0
                ph = ride_t * 7.0 / R                         # едет по кругу радиуса R, начиная со стоянки
                h0 = spot[2]
                ox, oz = spot[0] + math.cos(h0) * R, spot[1] - math.sin(h0) * R      # центр круга справа от машины
                x = ox - math.cos(h0 + ph) * R; z = oz + math.sin(h0 + ph) * R
                car = (1, x, z, h0 + ph, v); veh = 1
        elif a.mode == 'bus':
            bus = (1, cx, cz, gyaw + math.pi / 2, 0.0); veh = 2; flags |= 1; host = a.id; ly = 0.42
        seq += 1
        zone = game['zone'] if game and a.mode in ('walk', 'stand', 'jet') else 0
        place = game['place'] if game and a.mode in ('walk', 'stand', 'jet') else -1
        if a.mode == 'jet': veh = 4 if game and game['veh'] == 4 else 0
        pkt = struct.pack(FMT, MAGIC, 1, SIZE, a.id, seq, name, x, y, z, yaw, speed, zone, veh, sit, flags, place, 12345, host, lx, ly, lz,
                          car[0], bus[0], 0, 0, car[1], car[2], car[3], car[4], a.model.encode()[:23], bus[1], bus[2], bus[3], bus[4],
                          a.clock if a.clock >= 0 else (game['clock'] if game else 780.0), 1, a.weather, 0, 0, 0)
        for tg in targets:
            try: s.sendto(pkt, tg)
            except OSError: pass
        time.sleep(1 / 15)
    print('PEER done: sent=%d heard=%d' % (seq, got), flush=True)

if __name__ == '__main__':
    main()
