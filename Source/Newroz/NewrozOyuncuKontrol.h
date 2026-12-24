#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NewrozOyuncuKontrol.generated.h"

class UAnaMenu;
class UInputAction;
class UInputMappingContext;

/**
 * Oyuncunun kontrolcüsü: ana menüyü (#140) açıp kapatır ve ayarları (ses, tuşlar) oyuna uygular.
 * Oyun açılınca şehir arkada görünürken ana menü gelir; oyunda Esc (oyun kolunda Menü) duraklatıp menüyü açar.
 * Geliştirirken menüyü atlamak için konsolda: newroz.AnaMenu 0
 */
UCLASS()
class NEWROZ_API ANewrozOyuncuKontrol : public APlayerController
{
	GENERATED_BODY()

public:
	ANewrozOyuncuKontrol();

	void MenuyuAc();
	void MenuyuKapat();
	bool MenuAcik() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void MenuTusu();
	/** Menü açılınca parmağın kalktığını oyun görmez; basılı kalan dokunmaları bırakır (FlushPressedKeys bunu yapmaz). */
	void DokunmalariBirak();
	void AyarlariUygula();

	/** Kawa'nın tuş eşlemesi en son bu atamalarla kuruldu. */
	TArray<FKey> UygulananTuslar;

	UPROPERTY(Transient)
	TObjectPtr<UAnaMenu> Menu;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuEylemi;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuTuslari;

	bool bOyunBasladi = false;
};
