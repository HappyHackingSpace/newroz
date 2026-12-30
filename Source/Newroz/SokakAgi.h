#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

class UWorld;

/**
 * Halkın yürüdüğü yolları bulur. Haritada gezinme ağı yok; şehrin zemini yarım metrelik karelere bölünür ve her kare
 * ilk gerektiğinde bir kez yoklanır: altında zemin var mı, üstüne bir insan sığıyor mu. Şehir değişince ağ da kendisi değişir.
 *
 * Yol aramak kareler arasına bölünür (Ilerlet), oyun takılmaz.
 */
class NEWROZ_API FSokakAgi
{
public:
	/** Bir karenin kenarı (cm). */
	static constexpr double Kare = 50.0;

	/** Yol bulununca bir kez çağrılır; yol yoksa boş dizi gelir. Noktalar zemindedir. */
	using FBulundu = TFunction<void(TArray<FVector>&&)>;

	explicit FSokakAgi(UWorld& InDunya) : Dunya(&InDunya) {}

	/** İki zemin noktası arasında yol ister. */
	void Iste(const FVector& Bas, const FVector& Son, FBulundu&& Bulundu);

	/** Bekleyen aramaları en fazla bu kadar sürede (sn) ilerletir. */
	void Ilerlet(double EnCokSure);

	/** Zemin noktasında bir insan ayakta durabilir mi; durabilirse zeminin tam yüksekliği Yer'e yazılır. */
	bool Durulur(FVector& Yer);

	/** Verilen noktaya en yakın durulabilir kare (en çok EnUzak uzakta). EnAzAlan verilirse oradan en az bu kadar kareye
	 * yürünebilmeli: eşyaların arasında kalmış bir aralık seçilmesin. */
	bool EnYakin(FVector& Yer, double EnUzak, int32 EnAzAlan = 0);

	int32 Bekleyen() const { return Aramalar.Num(); }
	int32 YoklananKare() const { return Kareler.Num(); }

	/** İnsan gövdesi: yürürken ayağın aştığı basamak bu gövdenin altında kalır (cm). */
	static constexpr float Yaricap = 36.f;
	static constexpr float Boy = 180.f;
	static constexpr float Basamak = 38.f;

	/** Yayalara yol veren, yerinde durmayan şeyler: insanlar, hayvanlar, yük eşeği, açılan han kapısı. */
	static bool Gecici(const AActor* Sey);

	/** Karedeki gövde duvara ya da eşyaya değiyor mu (yalnız kalıcı engeller). */
	static bool Carpiyor(const UWorld& Dunya, const FVector& Zemin, float YariCap = Yaricap, FString* Neye = nullptr);

	/** Zemin var mı, yüksekliği ne; Yer'in 1,2 m üstünden 1,2 m altına bakar. */
	static bool ZeminBul(const UWorld& Dunya, FVector& Yer);

private:
	struct FNokta
	{
		int32 X = 0;
		int32 Y = 0;
		int32 Kat = 0;
		bool operator==(const FNokta& B) const { return X == B.X && Y == B.Y && Kat == B.Kat; }
		friend uint32 GetTypeHash(const FNokta& N) { return HashCombineFast(::GetTypeHash(N.X * 73856093 ^ N.Y * 19349663), ::GetTypeHash(N.Kat)); }
	};
	struct FKare
	{
		float Z = 0.f;
		bool bAcik = false;
	};
	struct FDugum
	{
		FNokta Once;
		float G = 0.f;
		bool bKapali = false;
	};
	struct FSira
	{
		float F = 0.f;
		FNokta N;
		bool operator<(const FSira& B) const { return F < B.F; }
	};
	struct FArama
	{
		FVector Bas;
		FVector Son;
		FNokta Hedef;
		TMap<FNokta, FDugum> Dugumler;
		TArray<FSira> Acik;
		FBulundu Bulundu;
		bool bBasladi = false;
	};

	TWeakObjectPtr<UWorld> Dunya;
	TMap<FNokta, FKare> Kareler;
	TArray<TSharedPtr<FArama>> Aramalar;

	bool AcikAlan(const FVector& Yer, int32 EnAz);
	static int32 KatNo(double Z) { return FMath::FloorToInt32((Z + 100.0) / 300.0); }
	static FVector Orta(const FNokta& N, double Z) { return FVector((N.X + 0.5) * Kare, (N.Y + 0.5) * Kare, Z); }

	/** (X, Y) karesine GeldigiZ yüksekliğinden adım atılabiliyorsa kareyi verir. */
	bool Adim(int32 X, int32 Y, double GeldigiZ, FNokta& N, float& Z);
	/** Düz çizgi boyunca hep açık, duvar dibine sürtmeyen kareler mi? */
	bool DuzGidilir(const FVector& A, const FVector& B);
	bool Kenarda(int32 X, int32 Y, double Z);
	TArray<FVector> Yol(FArama& A, const FNokta& Son);
};
