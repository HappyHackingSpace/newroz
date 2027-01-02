#include "IsikAyari.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"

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
	A.IndirectLightingIntensity = 2.1f;

	// Dar sokaktan güneşe çıkınca göz çabuk alışsın
	A.bOverride_AutoExposureSpeedUp = true;
	A.AutoExposureSpeedUp = 4.f;
	A.bOverride_AutoExposureSpeedDown = true;
	A.AutoExposureSpeedDown = 2.f;

	// Taşın derzinde, silmenin altında, duvarın dibinde temas gölgesi
	A.bOverride_AmbientOcclusionIntensity = true;
	A.AmbientOcclusionIntensity = 0.65f;
	A.bOverride_AmbientOcclusionRadius = true;
	A.AmbientOcclusionRadius = 120.f;

	// Pusa dolan gök ışığı da masmavi kalmasın. Yoğunluğunu, rengini ve nereden başladığını hava verir
	for (TActorIterator<AExponentialHeightFog> It(&Dunya); It; ++It)
	{
		It->GetComponent()->SetSkyAtmosphereAmbientContributionColorScale(FLinearColor(0.8f, 0.68f, 0.56f));
	}
}
