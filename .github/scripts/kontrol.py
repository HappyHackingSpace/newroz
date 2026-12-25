"""CI kontrolleri: Unreal projesinin repoda bozulmadığından emin olur."""
import json
import subprocess
import sys


def git_dosyalari(*desenler):
    cikti = subprocess.run(["git", "ls-files", "-z", *desenler], capture_output=True, check=True).stdout
    return [d for d in cikti.decode("utf-8").split("\0") if d]


def json_kontrol():
    # The game reads Veri/*.json while it runs and nothing compiles them, so a slip made by hand
    # (a missing comma, a quest at a place that was renamed) would otherwise only show in the game
    hatali = 0
    okunan = {}
    dosyalar = git_dosyalari("*.uproject", "*.uplugin", "*.json")
    for d in dosyalar:
        try:
            with open(d, encoding="utf-8") as f:
                okunan[d] = json.load(f)
        except (json.JSONDecodeError, UnicodeDecodeError) as e:
            satir = getattr(e, "lineno", 1)
            print(f"::error file={d},line={satir}::Not valid JSON: {e}")
            hatali = 1
    hikaye = okunan.get("Veri/hikaye.json")
    if isinstance(hikaye, dict):
        kimlikler = [y.get("id") for y in hikaye.get("yerler", [])]
        for k in sorted({k for k in kimlikler if kimlikler.count(k) > 1}, key=str):
            print(f"::error file=Veri/hikaye.json::Two places share the id {k!r}; each place needs its own.")
            hatali = 1
        for g in hikaye.get("gorevler", []):
            if g.get("landmarkId") not in kimlikler:
                print(f"::error file=Veri/hikaye.json::The quest {g.get('title')!r} is at {g.get('landmarkId')!r}, which is not a place in yerler.")
                hatali = 1
    if not hatali:
        print("ok:", len(dosyalar), "JSON files")
    return hatali


def lfs_kontrol():
    # LFS işaretçisi küçük bir metin dosyasıdır; gerçek .uasset/.umap ise ikili veridir.
    hatali = 0
    for d in git_dosyalari("*.uasset", "*.umap"):
        with open(d, "rb") as f:
            bas = f.read(100)
        if b"git-lfs.github.com/spec" not in bas:
            print(f"::error file={d}::Bu dosya Git LFS'e eklenmemiş. 'git lfs install' çalıştırıp dosyayı yeniden ekle.")
            hatali = 1
    if not hatali:
        print("tamam: bütün Unreal varlıkları LFS'te")
    return hatali


def klasor_kontrol():
    yasak = ("Binaries/", "Intermediate/", "Saved/", "DerivedDataCache/")
    bulunan = [d for d in git_dosyalari() if d.startswith(yasak)]
    for d in bulunan[:20]:
        print(f"::error file={d}::Bu klasör her bilgisayarda yeniden oluşur, repoya eklenmemeli.")
    if not bulunan:
        print("tamam")
    return 1 if bulunan else 0


if __name__ == "__main__":
    islem = {"json": json_kontrol, "lfs": lfs_kontrol, "klasor": klasor_kontrol}[sys.argv[1]]
    sys.exit(islem())
