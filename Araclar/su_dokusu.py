"""
Dicle'nin dalga ve köpük dokularını üretir (#136); dışarıdan doku alınmaz. Çıktı: Kaynaklar/Dokular/su/*.png
İçeri aktaran ve malzemeyi kuran: Araclar/su_malzeme.py

  pip install numpy opencv-python
  python Araclar/su_dokusu.py

su_dalga.png   : rastgele evreli kısa dalgaların toplamı; renk = normal (DirectX), dört yanından dikişsiz döşenir. Karo 6 m.
su_kopuk.png   : köpük ağı; kabarcıkların arası ince çizgi, tek kanal. Karo 3 m.
"""
import os

import cv2
import numpy as np

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CIKTI = os.path.join(KOK, "Kaynaklar", "Dokular", "su")
N = 1024


def dalga(karo=6.0):
    """Akıntı +v yönünde; dalga sırtları akıntıya çoğunlukla dik, ama her yöne dağılmış. Yükseklik ve eğim aynı tayftan gelir."""
    r = np.random.default_rng(136)
    k = np.fft.fftfreq(N, 1.0 / N) * 2 * np.pi / karo
    kx, ky = np.meshgrid(k, k)
    b = np.hypot(kx, ky) + 1e-9
    # Nehirde uzun rüzgâr dalgası yoktur: güç 25-90 cm'lik kırışıklarda, 6 cm altı sönük
    tayf = b ** -3.1 * np.exp(-(2 * np.pi / 1.1 / b) ** 4) * np.exp(-(b * 0.045 / (2 * np.pi)) ** 2)
    yon = 0.35 + 0.65 * (ky / b) ** 2
    h = np.sqrt(tayf) * yon * (r.normal(size=(N, N)) + 1j * r.normal(size=(N, N)))
    alan = lambda f: np.real(np.fft.ifft2(f))
    y, ex, ey = alan(h), alan(1j * kx * h), alan(1j * ky * h)
    # Sırtlar sivri, çukurlar yayvan
    s = np.std(ex) + np.std(ey)
    ex, ey = (e / s * 0.34 * (1 + 0.35 * np.clip(y / y.std(), -2, 2)) for e in (ex, ey))
    n = np.stack([-ex, -ey, np.ones_like(ex)], 2)
    return n / np.linalg.norm(n, axis=2, keepdims=True)


def leke(r, ust, tip=1.5):
    """Dikişsiz yumuşak gürültü, 0-1."""
    f = np.fft.fftfreq(N, 1.0 / N)
    b = np.hypot(*np.meshgrid(f, f))
    g = np.real(np.fft.ifft2(np.where((b > 0) & (b < ust), (b + 1e-9) ** -tip, 0) * np.fft.fft2(r.normal(size=(N, N)))))
    return (g - g.min()) / (g.max() - g.min())


def kopuk():
    """Kabarcıklar: üç ölçekte hücre ağı, akıntıyla eğrilmiş ve yer yer yırtık."""
    r = np.random.default_rng(137)
    u, v = np.meshgrid((np.arange(N) + .5) / N, (np.arange(N) + .5) / N)
    u, v = u + .05 * (leke(r, 12) - .5), v + .09 * (leke(r, 12) - .5)
    top = np.zeros((N, N))
    for n, pay, kal in ((11, .75, .24), (25, .7, .30), (52, .55, .42)):
        gu, gv = np.floor(u * n).astype(int), np.floor(v * n).astype(int)
        s = r.random((n, n, 2)) * .86 + .07
        e1 = np.full((N, N), 9.0)
        e2 = e1.copy()
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                i, j = gu + a, gv + b
                q = s[j % n, i % n]
                d = np.hypot(u * n - i - q[..., 0], v * n - j - q[..., 1])
                e2 = np.minimum(e2, np.maximum(e1, d))
                e1 = np.minimum(e1, d)
        top = np.maximum(top, pay * np.clip(1 - (e2 - e1) / kal, 0, 1) ** 1.6 * np.clip(leke(r, 20) * 2.2 - .35, 0, 1))
    return np.clip(top + np.clip(leke(r, 90, 1.1) - .55, 0, 1) * 1.3, 0, 1)


if __name__ == "__main__":
    os.makedirs(CIKTI, exist_ok=True)
    n = dalga()
    cv2.imwrite(os.path.join(CIKTI, "su_dalga.png"), np.round((n[..., ::-1] * .5 + .5) * 255).astype(np.uint8))
    k = kopuk()
    cv2.imwrite(os.path.join(CIKTI, "su_kopuk.png"), np.round(k * 255).astype(np.uint8))
    print("egim", np.degrees(np.arccos(n[..., 2])).mean().round(1), np.degrees(np.arccos(n[..., 2])).max().round(1), "kopuk", k.mean().round(2))
