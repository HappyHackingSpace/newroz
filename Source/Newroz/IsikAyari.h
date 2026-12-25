#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IsikAyari.generated.h"

/**
 * Gölgede kalan bazalt simsiyah çıkmasın, güneşli taş da patlamasın diye kamera ayarı (#171).
 * Güneşe ve gök ışığına dokunmaz; onları gece–gündüz döngüsü yönetir.
 * Sokağa yansıyan ışık (Lumen) Config/DefaultEngine.ini'de açık; telefonda ve düşük kalitede çalışmaz,
 * orada bu ayar tek başına yeter.
 */
UCLASS()
class NEWROZ_API UIsikAyari : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;
};
