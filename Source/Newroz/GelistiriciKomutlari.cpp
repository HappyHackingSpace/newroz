// Oyunu denerken konsoldan (~) kullanılan kısayollar. Yayın sürümünde yoklar.
//   newroz.AteseGit [n]    Kawa'yı en yakın (ya da yakından uzağa n'inci) Newroz ateşinin önüne götürür
//   newroz.Etkiles [sn]    E'ye basmış gibi yapar
//   newroz.Foto [sn]       ekran görüntüsü alır (Saved/Screenshots)
//   newroz.GoreveGit [sn]  Kawa'yı sıradaki görevin hedefine götürür
//   newroz.GorevAtla [sn]  sıradaki görevi bitmiş sayar
//   newroz.GorevSifirla    görevleri baştan başlatır (kaydı siler)
//   newroz.KapiyaYaklas [n] [sn]  Kawa'yı n'inci kapının 20 m içine, kapıya bakarak koyar (kapıyı açmaz)
//   newroz.KapilariAc      bütün hızlı seyahat noktalarını açar
//   newroz.SeyahatSifirla  açılmış hızlı seyahat noktalarını siler
//   newroz.Harita [sn]     haritayı açar/kapatır (M)
//   newroz.HaritaSec <n> [sn]  haritada n'inci kapıyı seçer
//   newroz.HaritaGit [sn]  haritada seçili kapıya gider (E)
#if !UE_BUILD_SHIPPING

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "HAL/IConsoleManager.h"
#include "KawaCharacter.h"
#include "HizliSeyahat.h"
#include "NewrozAtesi.h"
#include "TimerManager.h"

namespace
{
	AKawaCharacter* Kawa(UWorld* Dunya)
	{
		return AKawaCharacter::Bul(Dunya);
	}

	void Sonra(const TArray<FString>& Arg, UWorld* Dunya, TFunction<void()> Is)
	{
		FTimerHandle Sayac;
		Dunya->GetTimerManager().SetTimer(Sayac, FTimerDelegate::CreateLambda(MoveTemp(Is)), FMath::Max(0.05f, Arg.Num() ? FCString::Atof(*Arg[0]) : 0.f), false);
	}

	UHizliSeyahat* Seyahat(UWorld* Dunya)
	{
		return Dunya ? Dunya->GetSubsystem<UHizliSeyahat>() : nullptr;
	}

	/** İlk argüman sayıysa onu ayırır, kalan (gecikme) Sonra'ya gider. */
	int32 SiraAl(TArray<FString>& Arg)
	{
		const int32 Sira = Arg.Num() ? FCString::Atoi(*Arg[0]) : 0;
		if (Arg.Num()) Arg.RemoveAt(0);
		return Sira;
	}

	FAutoConsoleCommandWithWorldAndArgs KomutYaklas(TEXT("newroz.KapiyaYaklas"), TEXT("Kawa'yı n'inci kapının 20 m içine koyar (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Girdi, UWorld* Dunya)
		{
			TArray<FString> Arg = Girdi;
			const int32 Sira = SiraAl(Arg);
			TWeakObjectPtr<UWorld> W = Dunya;
			Sonra(Arg, Dunya, [W, Sira]()
			{
				AKawaCharacter* K = Kawa(W.Get());
				UHizliSeyahat* S = Seyahat(W.Get());
				FVector Yer;
				FRotator Yon;
				if (!K || !S || !S->KapiOnu(Sira, 20.f, Yer, Yon)) return;
				K->TeleportTo(Yer, Yon);
				if (AController* C = K->GetController()) C->SetControlRotation(Yon + FRotator(-10.f, 0.f, 0.f));
			});
		}));

	FAutoConsoleCommandWithWorld KomutAc(TEXT("newroz.KapilariAc"), TEXT("Bütün hızlı seyahat noktalarını açar"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UHizliSeyahat* S = Seyahat(Dunya)) S->HepsiniAc(); }));

	FAutoConsoleCommandWithWorld KomutSifirla(TEXT("newroz.SeyahatSifirla"), TEXT("Açılmış hızlı seyahat noktalarını siler"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UHizliSeyahat* S = Seyahat(Dunya)) S->Sifirla(); }));

	FAutoConsoleCommandWithWorldAndArgs KomutHarita(TEXT("newroz.Harita"), TEXT("Haritayı açar/kapatır (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
		{
			TWeakObjectPtr<UWorld> W = Dunya;
			Sonra(Arg, Dunya, [W]() { if (UHizliSeyahat* S = Seyahat(W.Get())) S->HaritaAcKapat(); });
		}));

	FAutoConsoleCommandWithWorldAndArgs KomutSec(TEXT("newroz.HaritaSec"), TEXT("Haritada n'inci kapıyı seçer (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Girdi, UWorld* Dunya)
		{
			TArray<FString> Arg = Girdi;
			const int32 Sira = SiraAl(Arg);
			TWeakObjectPtr<UWorld> W = Dunya;
			Sonra(Arg, Dunya, [W, Sira]() { if (UHizliSeyahat* S = Seyahat(W.Get())) S->Sec(Sira); });
		}));

	FAutoConsoleCommandWithWorldAndArgs KomutHaritaGit(TEXT("newroz.HaritaGit"), TEXT("Haritada seçili kapıya gider (kaç saniye sonra)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
		{
			TWeakObjectPtr<UWorld> W = Dunya;
			Sonra(Arg, Dunya, [W]() { if (UHizliSeyahat* S = Seyahat(W.Get())) S->Git(); });
		}));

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
}

#endif
