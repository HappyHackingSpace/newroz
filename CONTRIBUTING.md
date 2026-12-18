# Katkı Rehberi

Newroz'a katkıda bulunmak istediğin için teşekkürler!

Ne yapabileceğine bakmak için: [docs/GOREVLER.md](docs/GOREVLER.md). Projenin nasıl kurulduğunu anlamak için: [docs/GELISTIRME_SURECI.md](docs/GELISTIRME_SURECI.md).

## Nasıl katkı veririm?

1. Repoyu fork'la ve klonla.
2. Yeni bir dal aç: `git switch -c ozellik/kisa-aciklama`
3. Değişikliklerini yap, `npm run build` ile hata olmadığını kontrol et.
4. Anlamlı bir commit mesajı yaz (aşağıya bak).
5. Pull request aç ve neyi neden değiştirdiğini kısaca anlat.

## Dal isimleri

- `ozellik/...` — yeni özellik
- `duzeltme/...` — hata düzeltmesi
- `varlik/...` — model, ses, doku gibi varlıklar
- `belge/...` — dokümantasyon

## Commit mesajları

[Conventional Commits](https://www.conventionalcommits.org/) tarzını tercih ediyoruz:

```
feat: oyuncuya zıplama eklendi
fix: kamera duvarın içine giriyordu
docs: README'ye kontroller eklendi
```

## Varlıklar (3D model, ses, doku)

- Varlıkları `public/` altına koy (ör. `public/models/`, `public/sounds/`).
- 3D modeller için **glTF / GLB** formatını kullan.
- Yalnızca lisansı açık kaynağa uygun (CC0, CC-BY vb.) varlıkları ekle ve kaynağını PR açıklamasına yaz.
- Dosya boyutlarını küçük tutmaya çalış.

## Hikâye ve mekân

Yeni bir karakter, yer ya da olay eklerken [docs/HIKAYE.md](docs/HIKAYE.md) dosyasına kaynağını ve uyarlama olup olmadığını yaz.
Sur İçi'nin planı tek bir yerde durur: `src/world/layout.ts`. Yeni bir yapıyı `src/world/buildings.ts` içindeki parçalarla (minare, kubbe, revak...) kur, `City.ts` içinde yerleştir. Önemli yerler de `src/story/landmarks.ts` içinde.
Etiketler, harita ve görevler bu iki dosyadan beslenir.

## Kod stili

- TypeScript `strict` modda; `npm run typecheck` temiz geçmeli.
- Girintiler 2 boşluk (`.editorconfig` dosyasına bak).

Soruların için issue açabilir ya da toplulukta bize ulaşabilirsin. İyi hack'ler! 🚀
