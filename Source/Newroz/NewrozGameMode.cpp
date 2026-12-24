#include "NewrozGameMode.h"
#include "KawaCharacter.h"
#include "NewrozHUD.h"
#include "NewrozOyuncuKontrol.h"

ANewrozGameMode::ANewrozGameMode()
{
	DefaultPawnClass = AKawaCharacter::StaticClass();
	HUDClass = ANewrozHUD::StaticClass();
	PlayerControllerClass = ANewrozOyuncuKontrol::StaticClass();
}
