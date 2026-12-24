"""
Jenerikteki isimleri (Veri/katkida_bulunanlar.json) git geçmişinden çıkarır.

Proje derlenirken kendiliğinden çalışır (Newroz.uproject → PreBuildSteps); elle çalıştırmak için:
  python Araclar/katkida_bulunanlar.py

İsimler ilk commit sırasıyla yazılır. Listedeki bir isim silinmez, yalnız yeni gelen eklenir;
e-posta adresleri dosyaya yazılmaz.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

KOK = Path(__file__).resolve().parent.parent
DOSYA = KOK / "Veri" / "katkida_bulunanlar.json"

# Git'te başka adla görünen hesaplar
AYNI_KISI = {"yaxest": "yakupturhan0"}


def git(*arg):
    return subprocess.run(["git", "-C", str(KOK), *arg], capture_output=True, text=True, encoding="utf-8", timeout=20)


def isim(ad, eposta):
    # GitHub'ın gizli adresi hesap adını taşır: 123+hesap@users.noreply.github.com
    m = re.fullmatch(r"(?:\d+\+)?([^@]+)@users\.noreply\.github\.com", eposta)
    ad = m.group(1) if m else ad.strip()
    return AYNI_KISI.get(ad, ad)


def main():
    # Denenen dallardaki adlar girmesin: birleşen işler sayılır
    dal = "origin/main" if git("rev-parse", "--verify", "-q", "origin/main").returncode == 0 else "HEAD"
    kayit = git("log", "--reverse", "--format=%an%x09%ae", dal)
    if kayit.returncode != 0:
        raise RuntimeError(kayit.stderr.strip())

    eski = json.loads(DOSYA.read_text(encoding="utf-8"))["isimler"] if DOSYA.exists() else []
    isimler = list(eski)
    for satir in kayit.stdout.splitlines():
        ad, _, eposta = satir.partition("\t")
        ad = isim(ad, eposta)
        if ad and not ad.endswith("[bot]") and ad not in isimler:
            isimler.append(ad)
    if isimler != eski:
        DOSYA.write_text(json.dumps({"isimler": isimler}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
        print(f"Jenerik isimleri yenilendi: {len(isimler)} kişi")


if __name__ == "__main__":
    try:
        main()
    except Exception as hata:
        # Git yoksa ya da geçmiş eksikse eski liste kalsın, derleme durmasın
        print(f"Jenerik isimleri yenilenmedi: {hata}")
    sys.exit(0)
