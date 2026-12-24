// Oyunu denerken konsoldan (~) kullanılan kısayollar. Yayın sürümünde yoklar.
//   newroz.AteseGit [n]    Kawa'yı en yakın (ya da yakından uzağa n'inci) Newroz ateşinin önüne götürür
//   newroz.Etkiles [sn]    E'ye basmış gibi yapar
//   newroz.Foto [sn]       ekran görüntüsü alır (Saved/Screenshots)
//   newroz.GoreveGit [sn]  Kawa'yı sıradaki görevin hedefine götürür
//   newroz.GorevAtla [sn]  sıradaki görevi bitmiş sayar
//   newroz.GorevSifirla    görevleri baştan başlatır (kaydı siler)
//   newroz.Basarimlar      başarımları ve ilerlemeyi günlüğe yazar
//   newroz.BasarimSifirla  başarımları ve gezilen yerleri siler
#if !UE_BUILD_SHIPPING

#include "Basarimlar.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "HAL/IConsoleManager.h"
#include "KawaCharacter.h"
#include "NewrozAtesi.h"
#include "TimerManager.h"

namespace
{
	AKawaCharacter* Kawa(UWorld* Dunya)
	{
		const APlayerController* Oyuncu = Dunya ? Dunya->GetFirstPlayerController() : nullptr;
		return Oyuncu ? Cast<AKawaCharacter>(Oyuncu->GetPawn()) : nullptr;
	}

	void Sonra(const TArray<FString>& Arg, UWorld* Dunya, TFunction<void()> Is)
	{
		FTimerHandle Sayac;
		Dunya->GetTimerManager().SetTimer(Sayac, FTimerDelegate::CreateLambda(MoveTemp(Is)), FMath::Max(0.05f, Arg.Num() ? FCString::Atof(*Arg[0]) : 0.f), false);
	}

	FAutoConsoleCommandWithWorldAndArgs KomutGit(TEXT("newroz.AteseGit"), TEXT("Kawa'yı en yakın Newroz ateşinin önüne götürür"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
	{
		AKawaCharacter* K = Kawa(Dunya);
		if (!K) return;
		TArray<ANewrozAtesi*> Atesler;
		for (TActorIterator<ANewrozAtesi> It(Dunya); It; ++It) Atesler.Add(*It);
		if (Atesler.IsEmpty()) return;
		Atesler.Sort([K](const ANewrozAtesi& A, const ANewrozAtesi& B) { return A.GetDistanceTo(K) < B.GetDistanceTo(K); });
		const ANewrozAtesi* Ates = Atesler[FMath::Clamp(Arg.Num() ? FCString::Atoi(*Arg[0]) - 1 : 0, 0, Atesler.Num() - 1)];
		const FVector Yon = (K->GetActorLocation() - Ates->GetActorLocation()).GetSafeNormal2D();
		K->SetActorLocation(Ates->GetActorLocation() + Yon * 170.f * Ates->Boyut + FVector(0.f, 0.f, 100.f));
		K->SetActorRotation((-Yon).Rotation());
		if (K->GetController()) K->GetController()->SetControlRotation((-Yon).Rotation());
	}));

	FAutoConsoleCommandWithWorldAndArgs KomutEtkiles(TEXT("newroz.Etkiles"), TEXT("E'ye basmış gibi yapar (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
	{
		TWeakObjectPtr<UWorld> W = Dunya;
		Sonra(Arg, Dunya, [W]() { if (AKawaCharacter* K = Kawa(W.Get())) K->Etkiles(); });
	}));

	FAutoConsoleCommandWithWorldAndArgs KomutFoto(TEXT("newroz.Foto"), TEXT("Ekran görüntüsü alır (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
	{
		TWeakObjectPtr<UWorld> W = Dunya;
		Sonra(Arg, Dunya, [W]() { if (W.IsValid() && W->GetFirstPlayerController()) W->GetFirstPlayerController()->ConsoleCommand(TEXT("HighResShot 1600x900")); });
	}));

	UGorevYoneticisi* Gorevler(UWorld* Dunya)
	{
		return Dunya && Dunya->GetGameInstance() ? Dunya->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs KomutGoreveGit(TEXT("newroz.GoreveGit"), TEXT("Kawa'yı sıradaki görevin hedefine götürür (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
	{
		TWeakObjectPtr<UWorld> W = Dunya;
		Sonra(Arg, Dunya, [W]()
		{
			AKawaCharacter* K = Kawa(W.Get());
			const UGorevYoneticisi* G = Gorevler(W.Get());
			const FGorevSatiri* Gorev = G ? G->Guncel() : nullptr;
			if (!K || !Gorev) return;
			// Hedefin kenarına, ortasına bakacak şekilde; biraz yukarıdan bırakılır, zemine kendisi düşer
			FVector Yon = (K->GetActorLocation() - Gorev->Hedef).GetSafeNormal2D();
			if (Yon.IsNearlyZero()) Yon = FVector::ForwardVector;
			const FVector Yer = Gorev->Hedef + Yon * Gorev->Yaricap * 0.8f;
			K->TeleportTo(FVector(Yer.X, Yer.Y, Gorev->Hedef.Z + 300.f), (-Yon).Rotation());
			if (K->GetController()) K->GetController()->SetControlRotation((-Yon).Rotation());
		});
	}));

	FAutoConsoleCommandWithWorldAndArgs KomutGorevAtla(TEXT("newroz.GorevAtla"), TEXT("Sıradaki görevi bitmiş sayar (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
	{
		TWeakObjectPtr<UWorld> W = Dunya;
		Sonra(Arg, Dunya, [W]() { if (UGorevYoneticisi* G = Gorevler(W.Get())) G->Tamamla(); });
	}));

	FAutoConsoleCommandWithWorldAndArgs KomutGorevSifirla(TEXT("newroz.GorevSifirla"), TEXT("Görevleri baştan başlatır (kaydı siler)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
	{
		if (UGorevYoneticisi* G = Gorevler(Dunya)) G->Sifirla();
	}));

	UBasarimlar* Basarimlar(UWorld* Dunya)
	{
		return Dunya && Dunya->GetGameInstance() ? Dunya->GetGameInstance()->GetSubsystem<UBasarimlar>() : nullptr;
	}

	FAutoConsoleCommandWithWorld KomutBasarimlar(TEXT("newroz.Basarimlar"), TEXT("Başarımları ve ilerlemeyi günlüğe yazar"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya)
	{
		const UBasarimlar* B = Basarimlar(Dunya);
		if (!B) return;
		for (const FBasarim& Satir : B->Hepsi())
		{
			int32 Var = 0, Gereken = 0;
			B->Ilerleme(Satir, Var, Gereken);
			UE_LOG(LogTemp, Display, TEXT("[%s] %s: %s (%d/%d)"), B->Kazanildi(Satir.Id) ? TEXT("x") : TEXT(" "), *Satir.Ad.ToString(), *Satir.Aciklama.ToString(), Var, Gereken);
		}
	}));

	FAutoConsoleCommandWithWorld KomutBasarimSifirla(TEXT("newroz.BasarimSifirla"), TEXT("Başarımları ve gezilen yerleri siler"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya)
	{
		if (UBasarimlar* B = Basarimlar(Dunya)) B->Sifirla();
	}));
}

#endif
