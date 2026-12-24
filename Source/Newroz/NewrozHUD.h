#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NewrozHUD.generated.h"

class AFotografModu;

/**
 * Ekran yazıları: sol üstte tuşlar, altta etkileşim ("E: Rojîn ile konuş") ve konuşma satırı.
 * Canvas ile çiziliyor; ana menü ve ayarlar UMG ile (AnaMenu). Menü açıkken bu yazılar gizlenir.
 */
UCLASS()
class NEWROZ_API ANewrozHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	/** Telefondaki dokunma düğmeleri: Menü düğmesi menüyü, görev kutusu görev listesini açar, Etkileşim düğmesi E gibi. */
	virtual void NotifyHitBoxClick(FName BoxName) override;

	/** Bu oyuncunun fotoğraf modu (P). */
	AFotografModu* GetFotografModu() const { return Foto; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AFotografModu> Foto;

	/** Fotoğraf modunda ayarlar paneli ve çekim bildirimi. */
	void FotoPaneli(float Olcek);
	void Kutu(float X, float Y, float G, float Y2, const FLinearColor& Renk);
	void Yaz(const FString& Metin, float X, float Y, const FLinearColor& Renk, UFont* Yazi, float Olcek, bool bOrtala);
	/** Ayarlardaki etkileşim tuşunun adı (ekrandaki "[E]" ipuçları tuş değişince doğru kalsın). */
	static FString EtkilesimTusAdi();
	/** Metni verilen genişliğe sığacak satırlara böler. */
	TArray<FString> Sar(const FString& Metin, UFont* Yazi, float Olcek, float Genislik) const;
	float SatirYuksekligi(UFont* Yazi, float Olcek) const;

	void GoreviCiz(float Olcek);
	void HedefIsareti(const FVector& Yer, const FString& Ad, float Olcek);
	void GorevListesi(float Olcek);
};
