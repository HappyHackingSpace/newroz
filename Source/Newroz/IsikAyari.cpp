#include "IsikAyari.h"

#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"

bool UIsikAyari::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UIsikAyari::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	APostProcessVolume* Hacim = Dunya.SpawnActor<APostProcessVolume>(P);
	if (!Hacim) return;

	Hacim->bUnbound = true;
	// En düşük öncelik: gece pozlaması ve fotoğraf modu gibi başka ayarlar bunun üstüne yazabilsin
	Hacim->Priority = -20.f;
	FPostProcessSettings& A = Hacim->Settings;

	// Karanlık bölgeyi açar, parlak bölgeyi kısar; ikisi aynı karede okunur
	A.bOverride_LocalExposureShadowContrastScale = true;
	A.LocalExposureShadowContrastScale = 0.55f;
	A.bOverride_LocalExposureHighlightContrastScale = true;
	A.LocalExposureHighlightContrastScale = 0.7f;

	// Gölgeye dolan yansıma ışığı
	A.bOverride_IndirectLightingIntensity = true;
	A.IndirectLightingIntensity = 1.6f;

	// Dar sokaktan güneşe çıkınca göz çabuk alışsın
	A.bOverride_AutoExposureSpeedUp = true;
	A.AutoExposureSpeedUp = 4.f;
	A.bOverride_AutoExposureSpeedDown = true;
	A.AutoExposureSpeedDown = 2.f;
}
