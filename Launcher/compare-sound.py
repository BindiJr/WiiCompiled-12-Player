# Two recordings of one race (MKW_RECORD_SOUND: 16-bit stereo, 32000 a second, no header), without and with rollbacks: how
# loud each is over time, clicks, and sounds heard twice (docs/8-player/130-rollback.md section 5).
#   python Launcher/compare-sound.py plain.pcm rollback.pcm [out-folder]   (the folder gets both as .wav, lined up)
import sys
import wave
import numpy as np

RATE = 32000


def load(path):
    a = np.fromfile(path, '<i2')
    return a[:len(a) // 2 * 2].reshape(-1, 2).astype(np.float32) / 32768


def envelope(mono, n=320):  # 10 ms
    m = len(mono) // n
    return np.sqrt((mono[:m * n].reshape(m, n) ** 2).mean(1) + 1e-12)


def shift(a, b):  # how many samples later b is
    ea, eb = envelope(a), envelope(b)
    n = 1 << int(np.ceil(np.log2(len(ea) + len(eb))))
    c = np.fft.irfft(np.fft.rfft(eb - eb.mean(), n) * np.conj(np.fft.rfft(ea - ea.mean(), n)), n)
    k = int(c.argmax())
    return (k - n if k > n // 2 else k) * 320


def clicks(mono):  # a jump far beyond what the sound around it does
    d = np.abs(np.diff(mono, 2))
    k = 64
    m = len(d) // k
    blocks = d[:m * k].reshape(m, k)
    peak, usual = blocks.max(1), np.median(blocks, 1)
    near = np.convolve(peak, np.ones(9) / 9, 'same')
    return np.flatnonzero((peak > 0.08) & (peak > 12 * usual) & (peak > 4 * near)) * k


def doubled(mono, step=RATE // 4, size=RATE // 2):  # the share of half seconds that hold themselves again 1-9 frames later
    hits = n = 0
    for at in range(0, len(mono) - size, step):
        x = mono[at:at + size]
        if np.abs(x).mean() < 0.005:
            continue
        n += 1
        f = np.fft.rfft(x - x.mean(), size * 2)
        whole = np.fft.irfft(np.abs(f) ** 0.6)  # (half whitened: music's own beat counts less)
        lag = whole[RATE // 60:RATE * 9 // 60]
        hits += lag.max() > 0.12 * whole[0]
    return hits / max(n, 1)


x, y = load(sys.argv[1]), load(sys.argv[2])
s = shift(x.mean(1), y.mean(1))
x, y = (x[-s:] if s < 0 else x), (y[s:] if s > 0 else y)
n = min(len(x), len(y))
x, y = x[:n], y[:n]
mx, my = x.mean(1), y.mean(1)
ex, ey = envelope(mx, RATE // 10), envelope(my, RATE // 10)
print(f'{n / RATE:.1f} s compared, lined up by {s / RATE:+.2f} s')
print(f'loudness over time: {np.corrcoef(ex, ey)[0, 1]:.3f} alike; whole: {20 * np.log10(ey.mean() / ex.mean()):+.2f} dB')
worst = 20 * np.log10((ey + 1e-4) / (ex + 1e-4))
print(f'a tenth of a second against the other: half within {np.median(np.abs(worst)):.1f} dB, 95% within {np.percentile(np.abs(worst), 95):.1f} dB')
for name, m in (('without', mx), ('with rollbacks', my)):
    c = clicks(m)
    quiet = (envelope(m) < 1e-4).mean()
    print(f'{name}: {len(c)} clicks {[round(float(t) / RATE, 2) for t in c[:8]]}, {100 * doubled(m):.1f}% echo-like, {100 * quiet:.1f}% silence, loudest {np.abs(m).max():.2f}')
if len(sys.argv) > 3:
    for name, a in (('without', x), ('with-rollbacks', y)):
        with wave.open(f'{sys.argv[3]}/{name}.wav', 'wb') as w:
            w.setnchannels(2), w.setsampwidth(2), w.setframerate(RATE)
            w.writeframes((np.clip(a, -1, 1) * 32767).astype('<i2').tobytes())
