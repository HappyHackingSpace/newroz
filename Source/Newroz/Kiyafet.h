#pragma once

#include "CoreMinimal.h"
#include "Yuz.h"

class AActor;

/**
 * Yöresel kıyafet kataloğu (#90, docs/KIYAFETLER.md): Veri/kiyafetler.json'daki parçalar halkın iskeletini paylaşan
 * ayrı modellerdir, renkleri malzemeye değil parçanın kendisine yazılır. Karakter oluşturucu ekranı yapılınca (#88)
 * RastgeleTakim yerine oyuncunun seçtiği FKiyafetSecimi listesi Giydir'e verilir.
 */
struct NEWROZ_API FKiyafetSecimi
{
	/** kiyafetler.json'daki parça adı (ör. "sapik"). */
	FString Parca;
	/** O parçanın renk takımlarından hangisi. */
	int32 Renk = 0;
};

namespace Kiyafet
{
	/** Birbirine uyan parçalar ve renkler; ilki ana parçadır. Yaşlı erkek şal û şapik ve klaw giyer, çocuk takı takmaz. Katalog okunamazsa boş döner. */
	NEWROZ_API TArray<FKiyafetSecimi> RastgeleTakim(bool bKadin, const FRandomStream& Rastgele, EYas Yas = EYas::Genc);

	/** Bir parçanın kaç renk takımı var; böyle bir parça yoksa 0. */
	NEWROZ_API int32 RenkSayisi(const FString& Parca);

	/** Katalogdaki bütün parça adları. */
	NEWROZ_API TArray<FString> Parcalar();

	/** Giyilmez, elde taşınır: baston, tespih (UEldekiEsya). */
	NEWROZ_API bool Elde(const FString& Parca);

	/** Parçanın modelinin yolu; böyle bir parça yoksa boş. */
	NEWROZ_API FString ModelYolu(const FString& Parca);

	/**
	 * Hazır halk kitini giymiş birinin (halk_erkek, halk_kadin) kıyafetini çıkarıp seçilenleri giydirir; yüzü, elleri kalır.
	 * Ana model değiştiği için oynayan hareketi çağıran yeniden başlatır. Yuzu verilirse yüzü de değişir (Yuz::Tak). Giydiremezse dokunmaz, false döner.
	 */
	NEWROZ_API bool Giydir(AActor& Kisi, bool bKadin, const TArray<FKiyafetSecimi>& Takim, const FRandomStream& Rastgele, const FYuzSecimi* Yuzu = nullptr);

	/** Adı olan kişilerin parçalarının telefonda kullandığı en ayrıntılı basamak. */
	inline constexpr int32 KilikTelefonLod = 1;

	/**
	 * Hikâyede adı olan birinin kılığı: Veri/kiyafetler.json, kisiler (ör. "kawa"). Hazır halk kitini giymiş Kisi'ye kendi kıyafetini,
	 * yüzünü ve boyunu verir; çarpışma kapsülü değişmez. Kılık ya da bir modeli yoksa dokunmaz, false döner.
	 */
	NEWROZ_API bool KilikGiydir(AActor& Kisi, const FString& Ad);

	/** Veri dosyasındaki kılıkların adları. */
	NEWROZ_API TArray<FString> Kiliklar();

	/** Bir kılığın parçaları; öyle biri yoksa boş. */
	NEWROZ_API TArray<FKiyafetSecimi> KilikTakimi(const FString& Ad);
}
