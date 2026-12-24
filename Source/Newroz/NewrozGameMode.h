#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NewrozGameMode.generated.h"

/** Oyunun kuralları: oyuncuya Kawa'yı, ekran yazılarını ve ana menüyü açan kontrolcüyü verir. */
UCLASS()
class NEWROZ_API ANewrozGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANewrozGameMode();
};
