"""Ufuktaki dağları gerçek araziden çıkarır: Diyarbakır'ın çevresindeki 95 km'nin yükseklik verisi şehrin çevresine sarılır.

    pip install numpy opencv-python
    python Araclar/ufuk_verisi.py

Veri, AWS'deki açık Terrain Tiles kümesinden iner (Saved/Ufuk'a). Uzaklık oyunun ufkuna sığsın diye sıkıştırılır;
her dağ gerçek yönünde durur, yükseklikler ABARTI kadar (uzaktakiler daha çok) büyütülür, dünyanın eğriliği düşülür. Çıktılar:
  Veri/ufuk.r16              yön x uzaklık, metre (int16); ağı UzakDaglar.cpp bundan kurar
  Saved/Ufuk/T_Ufuk.png      kırmızı ve yeşil yüzeyin eğimi, mavi gerçek yükseklik, alfa vadi payı; ufuk_malzeme.py aktarır
"""
import math
import os
import urllib.request

import cv2
import numpy as np

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GECICI = os.path.join(KOK, "Saved", "Ufuk")
ENLEM, BOYLAM = 37.9115, 40.2365  # Sur İçi
YAKINLIK = 9  # karo düzeyi: piksel yaklaşık 240 m
ABARTI = 4.0, 5.5  # Karacadağ uzaklığına kadar, ufkun sonundaki Toroslar'da
# UzakDaglar.cpp'deki değerlerle aynı (metre)
IC, DIS, TABAN = 1700.0, 14000.0, -45.0
GERCEK_IC, GERCEK_DIS = 3000.0, 95000.0
YON, HALKA = 720, 96  # dosyadaki ağ
DOKU = (4096, 1024)


def karo(x, y):
    yol = os.path.join(GECICI, f"{YAKINLIK}_{x}_{y}.png")
    if not os.path.exists(yol):
        istek = urllib.request.Request(f"https://s3.amazonaws.com/elevation-tiles-prod/terrarium/{YAKINLIK}/{x}/{y}.png", headers={"User-Agent": "newroz-kit"})
        with urllib.request.urlopen(istek, timeout=120) as c, open(yol + ".part", "wb") as f:
            f.write(c.read())
        os.replace(yol + ".part", yol)
    b, g, r = cv2.split(cv2.imdecode(np.fromfile(yol, np.uint8), cv2.IMREAD_COLOR).astype(np.float64))
    return r * 256 + g + b / 256 - 32768


def piksel(enlem, boylam):
    n = 256 * 2 ** YAKINLIK
    e = np.radians(enlem)
    return (boylam + 180) / 360 * n, (1 - np.arcsinh(np.tan(e)) / math.pi) / 2 * n


def main():
    os.makedirs(GECICI, exist_ok=True)
    dlat = GERCEK_DIS * 1.03 / 111320
    dlon = dlat / math.cos(math.radians(ENLEM))
    x0, y0 = (int(v // 256) for v in piksel(ENLEM + dlat, BOYLAM - dlon))
    x1, y1 = (int(v // 256) for v in piksel(ENLEM - dlat, BOYLAM + dlon))
    arazi = np.vstack([np.hstack([karo(x, y) for x in range(x0, x1 + 1)]) for y in range(y0, y1 + 1)]).astype(np.float32)

    def kesit(yon, halka):
        """Yön x halka ızgarasında oyundaki yükseklik (m), gerçek yükseklik ve halkaların yarıçapı."""
        aci = np.arange(yon) / yon * math.tau  # 0 doğu, 90 derece güney
        r = IC * (DIS / IC) ** (np.arange(halka) / (halka - 1))
        uzak = GERCEK_IC * (GERCEK_DIS / GERCEK_IC) ** (np.arange(halka) / (halka - 1))
        enlem = ENLEM - np.outer(uzak, np.sin(aci)) / 111320
        boylam = BOYLAM + np.outer(uzak, np.cos(aci)) / (111320 * math.cos(math.radians(ENLEM)))
        px, py = piksel(enlem, boylam)
        gercek = cv2.remap(arazi, (px - x0 * 256 - 0.5).astype(np.float32), (py - y0 * 256 - 0.5).astype(np.float32), cv2.INTER_CUBIC)
        sehir = 660.0
        egrilik = (uzak ** 2 / (2 * 6371000) * 0.87)[:, None]
        t = np.clip((r - 2000) / 2200, 0, 1)[:, None]
        cikis = t * t * (3 - 2 * t)
        abarti = np.interp(r, (8500, 12500), ABARTI)[:, None]
        z = TABAN + cikis * (35 + (gercek - sehir - egrilik) * abarti * (r / uzak)[:, None])
        # Vadiler de büyür; ufkun altında kalan dipler boşuna derinleşmesin
        return np.maximum(z, -160), gercek, r, aci

    z, gercek, r, _ = kesit(YON, HALKA)
    np.round(z).astype("<i2").tofile(os.path.join(KOK, "Veri", "ufuk.r16"))
    print("en yüksek", round(float(gercek.max())), "m; oyunda", round(float(z.max())), "m; en alçak", round(float(z.min())))

    z, gercek, r, aci = kesit(*DOKU)
    dr = np.gradient(z, axis=0) / np.gradient(r)[:, None]
    da = (np.roll(z, -1, 1) - np.roll(z, 1, 1)) / (2 * math.tau / DOKU[0] * r[:, None])
    ex, ey = dr * np.cos(aci) - da * np.sin(aci), dr * np.sin(aci) + da * np.cos(aci)
    boy = np.sqrt(ex ** 2 + ey ** 2 + 1)
    sar = np.hstack([gercek[:, -64:], gercek, gercek[:, :64]]).astype(np.float32)
    vadi = np.clip(0.5 + (sar - cv2.GaussianBlur(sar, (0, 0), 14))[:, 64:-64] / 500, 0, 1)
    kanal = [np.clip(gercek / 3000, 0, 1), 0.5 - ey / boy / 2, 0.5 - ex / boy / 2, vadi]  # OpenCV sırası: mavi, yeşil, kırmızı
    _, veri = cv2.imencode(".png", (np.dstack(kanal) * 255 + 0.5).astype(np.uint8))
    veri.tofile(os.path.join(GECICI, "T_Ufuk.png"))


main()
