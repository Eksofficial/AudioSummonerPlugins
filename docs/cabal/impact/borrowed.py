# Impact from the instruments: Crack, Body, Boom and Debris are hits of Testudo, Caltrop, Springald, Palisade and Deadfall
# (built from hit.cpp). Needs numpy and scipy.   python3 borrowed.py <folder with the built renderers> <out folder>
import sys, subprocess, numpy as np
from scipy import signal
from scipy.io import wavfile
B, OUT = sys.argv[1], sys.argv[2]; SR = 48000
KEY = {'Testudo': 2, 'Caltrop': 2, 'Palisade': 2, 'Springald': 33, 'Deadfall': 28}

def hit(src, key=None, semi=0):
    name, preset, stones = src[0], src[1], name_is_stones(src)
    exe = 'Palisade' if stones else name
    k = KEY[exe] if key is None else key
    subprocess.run([f'{B}/{exe}', str(preset), str(k), f'{OUT}/.hit'] + (['stones'] if stones else []), check=True)
    x = np.fromfile(f'{OUT}/.hit', np.float32).reshape(-1, 2).astype(float)
    pk = np.abs(x).max(); on = np.argmax(np.abs(x).max(1) > 0.03 * pk); x = x[on:] / pk
    if semi:                                                  # tape style: down is longer and bigger
        up, down = 1000, int(round(1000 * 2 ** (semi / 12)))
        x = signal.resample_poly(x, up, down, axis=0)
    return x

def name_is_stones(src): return src[0] == 'Stones'
def land(x):                                                  # a falling weight starts where it lands, not where it is let go
    w = 960; e = np.array([np.sqrt((x[i:i + w] ** 2).mean()) for i in range(0, len(x) - w, 240)])
    return x[max(0, int(np.argmax(e > 0.6 * e.max())) * 240 - 240):]

def die(x, t60, hold=0.04):                                   # a hit dies away; some presets drone on
    t = np.maximum(0, np.arange(len(x)) / SR - hold)
    return x * np.exp(-6.9 * t / t60)[:, None]

def filt(x, kind, f): return signal.sosfilt(signal.butter(2, f, kind, fs=SR, output='sos'), x, axis=0)

def room(x, secs, wet, seed):
    rng = np.random.default_rng(seed); n = int(secs * SR); t = np.arange(n) / SR
    ir = rng.standard_normal((n, 2)) * np.exp(-6.9 * t / secs)[:, None]
    ir = filt(filt(ir, 'lowpass', 5000), 'highpass', 120); ir[:int(.012 * SR)] = 0
    for d, g in ((.013, .5), (.021, .4), (.034, .32)): ir[int(d * SR)] += g * 6
    y = signal.fftconvolve(x, ir, axes=0)
    return y / (np.abs(y).max() + 1e-9) * wet

def add(bus, x, db, at=0.0, pan=0.0):
    a = int(at * SR); n = min(len(x), len(bus) - a)
    if n > 0: bus[a:a + n] += x[:n] * 10 ** (db / 20) * np.array([1 - max(0, pan), 1 + min(0, pan)])

def make(seed, secs, crack, body, boom, debris, rsecs, rwet):
    n = int(secs * SR); dry = np.zeros((n, 2)); low = np.zeros((n, 2)); rng = np.random.default_rng(seed)
    c = die(hit(*crack[:1], semi=crack[1]), 0.5); add(dry, filt(c, 'highpass', 300), crack[2])
    b = die(hit(*body[:1], semi=body[1]), 0.75 * secs); add(dry, filt(b, 'highpass', 50), body[2])
    add(dry, filt(b, 'highpass', 90), body[2] - 9, 0.011, 0.5); add(dry, filt(b, 'highpass', 90), body[2] - 10, 0.017, -0.5)   # a wide body
    add(low, filt(die(land(hit(*boom[:1], semi=boom[1])), 0.85 * secs, 0.12), 'lowpass', 2500), boom[2])
    d = filt(die(hit(*debris[:1], semi=debris[1]), 0.9 * secs, 0.2), 'highpass', 200)
    for k in range(5):                                        # five falls, none alike
        add(dry, d, debris[2] - 2 * k, 0.05 + 0.13 * k + rng.uniform(0, .08), rng.uniform(-.8, .8))
    mix = dry + low
    mix += room(filt(dry, 'highpass', 150) + 0.25 * low, rsecs, 10 ** (rwet / 20) * np.abs(mix).max(), seed)[:n]
    mix = filt(mix, 'highpass', 18)
    mix = np.tanh(1.3 * mix / np.abs(mix).max()) / np.tanh(1.3)
    # a gentle look-ahead limiter: at most a few dB
    ceil = 0.891
    for drive in np.arange(1.0, 2.01, 0.1):
        y = mix * drive; need = np.minimum(1, ceil / (np.abs(y).max(1) + 1e-9))
        from scipy.ndimage import minimum_filter1d, uniform_filter1d
        g = uniform_filter1d(minimum_filter1d(need, 960), 480)
        out = np.clip(y * g[:, None], -ceil, ceil)
        w = int(.4 * SR); m = out.mean(1)
        loud = max(np.sqrt((m[i:i + w] ** 2).mean()) for i in range(0, max(1, len(m) - w), 2400))
        if 20 * np.log10(loud + 1e-9) > -10: break
    fade = int(.25 * SR); out[-fade:] *= np.linspace(1, 0, fade)[:, None]
    return out

# (instrument, preset number), semitones, dB
HITS = {
    '1_Stone_Slam':  (1, 3.4, (('Testudo', 4), -2, -4), (('Springald', 6), -5, -2), (('Deadfall', 5), 0, 0),   (('Stones', 29), -3, -12), 1.6, -20),
    '2_Metal_Crush': (2, 3.2, (('Caltrop', 10), -7, -5), (('Palisade', 14), -12, -1), (('Deadfall', 19), 0, -1), (('Stones', 15), -5, -13), 1.9, -19),
    '3_Timber_Break':(3, 2.6, (('Palisade', 9), -3, -1), (('Springald', 37), -4, -1), (('Deadfall', 12), 0, -4), (('Stones', 9), -5, -9),  0.9, -21),
    '4_Deep_Drop':   (4, 4.6, (('Testudo', 1), -7, -8), (('Deadfall', 8), -5, -5),   (('Deadfall', 23), -3, 0),  (('Stones', 29), -10, -17), 3.4, -15),
    '5_Giant_Stomp': (5, 3.2, (('Testudo', 3), -9, -5), (('Springald', 28), -7, -3), (('Deadfall', 32), -2, 0),  (('Stones', 14), -9, -14), 1.5, -20),
    '6_War_Blast':   (6, 4.0, (('Testudo', 2), -4, -3), (('Springald', 27), -12, 0), (('Deadfall', 5), -5, -1),  (('Stones', 9), -12, -10), 2.8, -13),
}
alls = []
for name, (seed, secs, crack, body, boom, debris, rs, rw) in HITS.items():
    x = make(seed, secs, crack, body, boom, debris, rs, rw)
    wavfile.write(f'{OUT}/{name}.wav', SR, (x * 2147483647).astype(np.int32)); alls += [x, np.zeros((24000, 2))]
    print(name, 'done')
wavfile.write(f'{OUT}/Impact2_all.wav', SR, (np.concatenate(alls) * 2147483647).astype(np.int32))
