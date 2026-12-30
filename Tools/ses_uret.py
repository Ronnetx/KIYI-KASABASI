"""Ortam seslerini sifirdan uretir: Saved/Ses/*.wav -> /Game/Audio/S_*. Kayit ya da indirilmis dosya yoktur.

Yalniz standart kutuphane. Donguler bastan sona eklenir: sonu basina karistirilir. Gercek kayit gelince ayni adla uzerine alinir.
"python ses_uret.py" yalniz wav yazar, editorde calisinca ayrica projeye alir.
"""
import array
import math
import os
import random
import sys
import wave

SR = 22050
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "Ses")
R = random.Random(7)
TAU = 2 * math.pi


def noise(sec):
    return [R.uniform(-1, 1) for _ in range(int(sec * SR))]


def lp(x, hz):
    a, y, o = 1 - math.exp(-TAU * hz / SR), 0.0, []
    for v in x:
        y += a * (v - y)
        o.append(y)
    return o


def hp(x, hz):
    return [a - b for a, b in zip(x, lp(x, hz))]


def band(x, lo, hi):
    return hp(lp(lp(x, hi), hi), lo)


def slow(n, hz, lo=0.0, hi=1.0):
    """Yavas degisen rastgele zarf, dongude basa donunce surer."""
    k = max(2, int(n / SR * hz))
    p = [R.random() for _ in range(k)]
    o = []
    for i in range(n):
        f = i / n * k
        a, t = int(f), f % 1
        t = t * t * (3 - 2 * t)
        o.append(lo + (hi - lo) * (p[a % k] * (1 - t) + p[(a + 1) % k] * t))
    return o


def loop(x, sec=1.0):
    m = int(sec * SR)
    n = len(x) - m
    return [x[n + i] * math.sqrt(1 - i / m) + x[i] * math.sqrt(i / m) for i in range(m)] + x[m:n]


def norm(x, rms=None, peak=0.9):
    k = peak / (max(abs(v) for v in x) or 1)
    if rms:
        k = min(k, rms / (math.sqrt(sum(v * v for v in x) / len(x)) or 1))
    return [v * k for v in x]


def mix(*p):
    return [sum(v) for v in zip(*p)]


def mul(a, b):
    return [x * y for x, y in zip(a, b)]


def hits(n, per_sec, make):
    o = [0.0] * n
    for _ in range(int(per_sec * n / SR)):
        at = R.randrange(n)
        for i, v in enumerate(make()):
            o[(at + i) % n] += v
    return o


def ping(f, dec, amp, sec=0.1):
    return [amp * math.sin(TAU * f * i / SR) * math.exp(-i / SR / dec) for i in range(int(sec * SR))]


def write(name, x):
    os.makedirs(OUT, exist_ok=True)
    f = os.path.join(OUT, name + ".wav")
    with wave.open(f, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(array.array("h", [int(max(-1, min(1, v)) * 32767) for v in x]).tobytes())
    rms = math.sqrt(sum(v * v for v in x) / len(x))
    seam = abs(x[0] - x[-1])
    print(f"SES {name}: {len(x) / SR:.1f} sn, rms {rms:.3f}, tepe {max(abs(v) for v in x):.2f}, ek yeri {seam:.3f}")


def make():
    n = int(9 * SR)
    w = noise(9)
    drops = hits(n, 260, lambda: ping(R.uniform(1500, 5200), R.uniform(0.002, 0.006), R.uniform(0.05, 0.5), 0.03))
    write("S_Yagmur", norm(loop(mix([0.55 * v for v in band(w, 900, 6500)], [0.25 * v for v in lp(w, 500)], [0.30 * v for v in drops])), 0.16))
    tin = hits(n, 90, lambda: ping(R.uniform(320, 1300), R.uniform(0.008, 0.03), R.uniform(0.1, 0.6), 0.1))
    write("S_YagmurCati", norm(loop(mix([0.7 * v for v in lp(w, 420)], [0.5 * v for v in tin])), 0.13))
    w = noise(11); n = len(w)
    write("S_Ruzgar", norm(loop(mix(mul(band(w, 120, 420), slow(n, 0.45, 0.15, 1)), [0.35 * v for v in mul(band(w, 500, 900), slow(n, 0.7, 0, 1))])), 0.14))
    w = noise(13); n = len(w)
    swell = [max(0.0, math.sin(TAU * i / SR / 4.0)) ** 2 * 0.8 + 0.2 for i in range(n)]
    lap = hits(n, 1.6, lambda: mul(band(noise(0.35), 250, 1100), [math.sin(math.pi * i / int(0.35 * SR)) * R.uniform(0.6, 1.1) for i in range(int(0.35 * SR))]))
    write("S_Deniz", norm(loop(mix(mul(band(w, 90, 700), swell), [0.25 * v for v in mul(band(w, 700, 2600), swell)], [0.6 * v for v in lap])), 0.13))
    w = noise(12); n = len(w)
    clink = hits(n, 0.5, lambda: ping(R.uniform(900, 2200), 0.03, R.uniform(0.05, 0.2), 0.2))
    write("S_Sokak", norm(loop(mix([0.8 * v for v in mul(lp(w, 260), slow(n, 0.4, 0.4, 1))], [0.10 * v for v in band(w, 400, 1100)], [0.4 * v for v in clink])), 0.09))

    def gull():
        d, o, ph = R.uniform(0.25, 0.4), [], 0.0
        for i in range(int(d * SR)):
            t = i / SR / d
            ph += TAU * (1150 + 500 * math.sin(math.pi * t) - 250 * t) / SR
            o.append((math.sin(ph) + 0.5 * math.sin(2 * ph) + 0.25 * math.sin(3 * ph)) * math.sin(math.pi * t) * 0.5)
        return o
    g = []
    for k in range(4):
        g += gull() + [0.0] * int(R.uniform(0.08, 0.25) * SR)
    write("S_Marti", norm(lp(g, 3500), 0.14))
    for k, name in enumerate(("S_Gok1", "S_Gok2")):
        w = noise(6.5); n = len(w)
        env = [min(1, i / SR / 0.04) * math.exp(-i / SR / (1.3 + 0.5 * k)) for i in range(n)]
        crack = [v * math.exp(-i / SR / 0.12) for i, v in enumerate(band(w, 300, 2500))]
        write(name, norm(mix([1.6 * v for v in mul(mul(lp(lp(w, 130), 130), env), slow(n, 3.5, 0.35, 1))], [(0.5 - 0.3 * k) * v for v in crack]), 0.2))
    # Liman makinesi: dizel ugultusu ve uzaktan zincir
    n = int(9 * SR); w = noise(9)
    hum = [0.5 * math.sin(TAU * 47 * i / SR) + 0.35 * math.sin(TAU * 94 * i / SR + 1) + 0.2 * math.sin(TAU * 141 * i / SR) for i in range(n)]
    puls = [0.6 + 0.4 * abs(math.sin(TAU * 5.875 * i / SR)) for i in range(n)]
    chain = hits(n, 0.7, lambda: ping(R.uniform(420, 900), 0.09, R.uniform(0.1, 0.35), 0.4))
    write("S_LimanMakine", norm(loop(lp(mix(mul(hum, puls), [0.35 * v for v in lp(w, 300)], chain), 1400)), 0.12))
    n = int(5.5 * SR)
    horn = [(math.sin(TAU * 98 * i / SR) + 0.7 * math.sin(TAU * 147.5 * i / SR) + 0.45 * math.sin(TAU * 196 * i / SR) + 0.2 * math.sin(TAU * 295 * i / SR)) * min(1, i / SR / 0.35) * (1 if i / SR < 3.2 else math.exp(-(i / SR - 3.2) / 0.55)) for i in range(n)]
    write("S_Vapur", norm(lp(horn, 700), 0.2))

    def babble(sec, voices):
        n = int(sec * SR); o = [0.0] * n
        for _ in range(voices):
            f0, ph = R.uniform(95, 210), 0.0
            f1 = slow(n, 3.0, 350, 800)
            env = [v * v for v in slow(n, 4.0, 0, 1)]
            pit = slow(n, 2.0, 0.85, 1.2)
            for i in range(n):
                ph += TAU * f0 * pit[i] / SR
                o[i] += env[i] * (math.sin(ph) * 0.5 + math.sin(ph * round(f1[i] / f0)) * 0.5)
        return o
    n = int(10 * SR); w = noise(10)
    dish = hits(n, 1.1, lambda: ping(R.uniform(2200, 4300), 0.05, R.uniform(0.1, 0.4), 0.25))
    write("S_Lokanta", norm(loop(mix([0.25 * v for v in lp(babble(10, 5), 1400)], [0.35 * v for v in dish], [0.18 * v for v in band(w, 1800, 5000)])), 0.09))
    n = int(9 * SR); w = noise(9)
    thud = hits(n, 0.5, lambda: ping(R.uniform(60, 110), 0.09, R.uniform(0.3, 0.7), 0.4))
    write("S_Depo", norm(loop(mix([0.7 * v for v in lp(w, 180)], [0.25 * math.sin(TAU * 100 * i / SR) for i in range(n)], [0.5 * v for v in thud])), 0.08))
    hammer = hits(n, 0.9, lambda: mix(ping(R.uniform(1300, 1900), 0.07, 0.5, 0.3), ping(R.uniform(2700, 3600), 0.04, 0.3, 0.3)))
    comp = [0.3 * math.sin(TAU * 58 * i / SR) * (0.6 + 0.4 * math.sin(TAU * 9 * i / SR)) for i in range(n)]
    write("S_Tamirhane", norm(loop(mix(hammer, comp, [0.3 * v for v in lp(w, 350)])), 0.10))
    def knock(sec, lo, hi, dec, tone=0, td=0.03, amp=0.6):
        x = [v * math.exp(-i / SR / dec) * min(1, i / 40) for i, v in enumerate(band(noise(sec), lo, hi))]
        k = max(abs(v) for v in x) or 1
        x = [v / k for v in x]
        return mix(x, ping(tone, td, amp, sec)) if tone else x
    for k in (1, 2):
        write(f"S_AdimTas{k}", norm(knock(0.16, 500, 3200, 0.018, 130 + 25 * k, 0.02, 0.5), peak=0.5))
        write(f"S_AdimAhsap{k}", norm(knock(0.22, 200, 1500, 0.022, 95 + 18 * k, 0.045, 1.0), peak=0.55))
    write("S_KoliAl", norm(mix(knock(0.35, 700, 3800, 0.07), [0.5 * v for v in knock(0.35, 150, 700, 0.12)]), peak=0.45))
    write("S_KoliKoy", norm(knock(0.35, 120, 1400, 0.045, 82, 0.07, 1.1), peak=0.7))
    write("S_Kapi", norm(knock(0.4, 250, 2200, 0.03, 120, 0.06, 0.8) + [0.0] * int(0.05 * SR) + knock(0.2, 1500, 5000, 0.012), peak=0.55))
    n = int(1.4 * SR)
    write("S_Kepenk", norm(mul(hits(n, 34, lambda: mix(ping(R.uniform(380, 900), 0.03, 0.5, 0.15), ping(R.uniform(1500, 2600), 0.015, 0.3, 0.15))), [math.sin(math.pi * i / n) ** 0.5 for i in range(n)]), peak=0.6))
    write("S_Tabak", norm(mix(ping(2350, 0.06, 0.6, 0.3), ping(3720, 0.04, 0.4, 0.3), ping(5210, 0.02, 0.2, 0.3)), peak=0.4))
    write("S_Para", norm(mix(ping(1960, 0.07, 0.5, 0.45), [0.0] * int(0.09 * SR) + ping(2640, 0.09, 0.6, 0.36)), peak=0.4))
    # Tek silindir: saniyede 22 patlama. Tam sayida devir, dongu eki duyulmaz.
    n = 2 * SR; w = noise(2)
    pop = [math.exp(-((i * 22 / SR) % 1) * 7) for i in range(n)]
    write("S_Motor", norm(lp(mix(mul([math.sin(TAU * 66 * i / SR) + 0.6 * math.sin(TAU * 132 * i / SR) for i in range(n)], pop), [0.7 * v for v in mul(band(w, 200, 1800), pop)]), 1800), 0.16))
    n = int(0.9 * SR); w = noise(0.9)
    write("S_Mars", norm(mul(mix([math.sin(TAU * 88 * i / SR) for i in range(n)], band(w, 300, 1500)), [(0.5 + 0.5 * math.sin(TAU * 9 * i / SR)) * (1 - i / n) for i in range(n)]), peak=0.5))
    print("SES BITTI")


def to_unreal():
    import unreal
    once = {"S_Marti", "S_Gok1", "S_Gok2", "S_Vapur", "S_AdimTas1", "S_AdimTas2", "S_AdimAhsap1", "S_AdimAhsap2", "S_KoliAl", "S_KoliKoy", "S_Kapi", "S_Kepenk", "S_Tabak", "S_Para", "S_Mars"}
    names = sorted(f[:-4] for f in os.listdir(OUT) if f.endswith(".wav"))
    tasks = []
    for n in names:
        t = unreal.AssetImportTask()
        for k, v in dict(filename=os.path.join(OUT, n + ".wav"), destination_path="/Game/Audio", destination_name=n, automated=True, replace_existing=True, save=False).items():
            t.set_editor_property(k, v)
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for n in names:
        s = unreal.load_asset(f"/Game/Audio/{n}")
        s.set_editor_property("looping", n not in once)
        unreal.EditorAssetLibrary.save_asset(f"/Game/Audio/{n}")
        unreal.log(f"SES {n}: {s.get_editor_property('duration'):.1f} sn, dongu {n not in once}")
    unreal.log("SES ALINDI")


if "unreal" in sys.modules or os.path.basename(sys.executable).lower().startswith("unrealeditor"):
    to_unreal()
else:
    make()
