#include "HalkUretici.h"

#include "Components/BillboardComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "HalkKarakteri.h"

AHalkUretici::AHalkUretici()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
#if WITH_EDITORONLY_DATA
	// Simge yalnız editörde var; oyunda boş gelir
	if (UBillboardComponent* Simge = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Simge")))
	{
		Simge->SetupAttachment(RootComponent);
	}
#endif
}

void AHalkUretici::BeginPlay()
{
	Super::BeginPlay();

	struct FKiyafet { const TCHAR* Kit; bool bKadin; };
	static const FKiyafet Kiyafetler[] = {
		{ TEXT("/Game/Karakterler/HalkErkek/halk_erkek"), false },
		{ TEXT("/Game/Karakterler/HalkKadin/halk_kadin"), true },
	};

	const FVector Merkez = GetActorLocation();
	TArray<FVector> Baslangiclar;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) Baslangiclar.Add(It->GetActorLocation());

	int32 Konan = 0;
	for (int32 Deneme = 0; Deneme < Sayi * 8 && Konan < Sayi; ++Deneme)
	{
		const FVector2D Rastgele = FMath::RandPointInCircle(Yaricap);
		const FVector Ust = Merkez + FVector(Rastgele.X, Rastgele.Y, 2000.f);
		const FVector Alt = Merkez + FVector(Rastgele.X, Rastgele.Y, -2000.f);

		FHitResult Zemin;
		// Karakterlerin bastığı zemini bul (Pawn kanalı: bazı zeminler görüş ışınını geçiriyor)
		if (!GetWorld()->LineTraceSingleByChannel(Zemin, Ust, Alt, ECC_Pawn)) continue;
		// Sokak hizasında değilse (çatı, sur üstü) atla
		if (FMath::Abs(Zemin.ImpactPoint.Z - Merkez.Z) > 250.f || Zemin.ImpactNormal.Z < 0.8f) continue;

		// Oyuncunun doğduğu yerin dibine kimse konmasın
		if (Baslangiclar.ContainsByPredicate([&](const FVector& B) { return FVector::Dist2D(B, Zemin.ImpactPoint) < 400.f; })) continue;

		const FKiyafet& Kiyafet = Kiyafetler[FMath::RandRange(0, UE_ARRAY_COUNT(Kiyafetler) - 1)];
		const FTransform Yer(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Zemin.ImpactPoint + FVector(0.f, 0.f, 95.f));
		AHalkKarakteri* Kisi = GetWorld()->SpawnActorDeferred<AHalkKarakteri>(AHalkKarakteri::StaticClass(), Yer, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding);
		if (!Kisi) continue;
		Kisi->Kit = Kiyafet.Kit;
		Kisi->bKadin = Kiyafet.bKadin;
		// Çocuklar hep dolaşır; sohbete büyükler durur
		if (FMath::FRand() < CocukOrani) Kisi->Yas = EYas::Cocuk;
		Kisi->bSohbetci = Kisi->Yas != EYas::Cocuk && FMath::FRand() < SohbetOrani;
		Kisi->DolasmaYaricapi = Yaricap;
		Kisi->FinishSpawning(Yer);
		++Konan;
	}
}
