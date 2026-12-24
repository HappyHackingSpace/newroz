#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NewrozHUD.generated.h"

class AFotografModu;

/**
 * Ekran yazıları: sol üstte tuşlar, altta etkileşim ("E: Rojîn ile konuş") ve konuşma satırı.
 * Şimdilik Canvas ile çiziliyor; ana menü ve ayarlar gelince UMG'ye taşınabilir (#140).
 */
UCLASS()
class NEWROZ_API ANewrozHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	/** Dokunma kutuları (telefon) ve harita açıkken fare: görev kutusu, Etkileşim düğmesi, harita düğmesi ve kapılar. */
	virtual void NotifyHitBoxClick(FName BoxName) override;

	/** Harita açıkken ekranda bir yere tıklandı/dokunuldu: altında bir kapı ya da düğme varsa çalıştırır. */
	bool Tikla(const FVector2D& Konum);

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
	/** Bu karede çizilen tıklanabilir alanlar (harita satırları, kapılar, düğmeler). */
	TArray<TPair<FBox2D, FName>> Tiklanabilir;
	void Alan(const FVector2D& Yer, const FVector2D& Boyut, FName Ad);
	/** Hızlı seyahat haritası (M): sur, İçkale, Dicle, Kawa ve kapılar; yanda kapı listesi. */
	void HaritayiCiz(class UHizliSeyahat& Seyahat, float Olcek);
	/** Kapı açıldı, kilitli, yolda... (YOrani: ekranın neresinde). */
	void SeyahatBildirimi(const UHizliSeyahat& Seyahat, float YOrani, float Olcek);
	void Yaz(const FString& Metin, float X, float Y, const FLinearColor& Renk, UFont* Yazi, float Olcek, bool bOrtala);
	/** Metni verilen genişliğe sığacak satırlara böler. */
	TArray<FString> Sar(const FString& Metin, UFont* Yazi, float Olcek, float Genislik) const;
	float SatirYuksekligi(UFont* Yazi, float Olcek) const;

	void GoreviCiz(float Olcek);
	void HedefIsareti(const FVector& Yer, const FString& Ad, float Olcek);
	void GorevListesi(float Olcek);
};
