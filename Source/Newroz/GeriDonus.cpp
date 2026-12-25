#include "GeriDonus.h"

#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GorevYoneticisi.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NewrozAtesi.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sinema.h"

DEFINE_LOG_CATEGORY_STATIC(LogGeriDonus, Log, All);

namespace GeriDonusIci
{
	const FName Yer(TEXT("demirhane"));
	// Görevin bitiş mesajı okunduktan sonra başlar
	constexpr float Bekleme = 7.5f;
	constexpr int32 Bolum = 3;
	// Sahnenin istediği boş yer: ileri doğru 12 m, yanlara 3 m
	constexpr double Boy = 1200.0;
	constexpr double SaklamaYaricapi = 3000.0;
	// Sahnelerin başladığı anlar (sn)
	constexpr float Ogulla = 6.f;
	constexpr float Gelis = 12.f;
	constexpr float Darbe = 18.5f;
	constexpr float Dusus = 19.4f;
	constexpr float Gidis = 24.f;
	constexpr float Yalniz = 31.f;
	constexpr float Son = 38.f;

	TArray<FText> Metin()
	{
		TArray<FText> Sonuc;
		FString Yazi;
		TSharedPtr<FJsonObject> Kok;
		if (!FFileHelper::LoadFileToString(Yazi, *(FPaths::ProjectDir() / TEXT("Veri/hikaye.json")))
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Yazi), Kok)) return Sonuc;
		const TArray<TSharedPtr<FJsonValue>>* Bolumler = nullptr;
		if (!Kok->TryGetArrayField(TEXT("bolumler"), Bolumler)) return Sonuc;
		for (const TSharedPtr<FJsonValue>& B : *Bolumler)
		{
			const TSharedPtr<FJsonObject>* Geri = nullptr;
			if (B->AsObject()->GetIntegerField(TEXT("sira")) != Bolum || !B->AsObject()->TryGetObjectField(TEXT("geriDonus"), Geri)) continue;
			TArray<FString> Satirlar;
			(*Geri)->TryGetStringArrayField(TEXT("metin"), Satirlar);
			for (const FString& S : Satirlar) Sonuc.Add(FText::FromString(S));
		}
		return Sonuc;
	}
}

ASahneKisisi::ASahneKisisi()
{
	// Denetleyicisi yok, yine de yürüsün
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void ASahneKisisi::Yuru(const FVector& Yer, float Hiz)
{
	Hedef = Yer;
	bYuruyor = true;
	Dongu(TEXT(""));
	GetCharacterMovement()->MaxWalkSpeed = Hiz;
}

void ASahneKisisi::Don(const FVector& Yer)
{
	SetActorRotation(FRotator(0.f, (Yer - GetActorLocation()).Rotation().Yaw, 0.f));
}

void ASahneKisisi::Kalk()
{
	MesgulSure = 0.f;
	bYuruyor = false;
	SetActorTickEnabled(true);
}

void ASahneKisisi::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bYuruyor || Mesgul()) return;
	const FVector Fark = Hedef - GetActorLocation();
	if (Fark.Size2D() < 30.0) bYuruyor = false;
	else AddMovementInput(Fark.GetSafeNormal2D());
}

bool UGeriDonus::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UGeriDonus::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (UGorevYoneticisi* Gorevler = Dunya.GetGameInstance() ? Dunya.GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		GorevKancasi = Gorevler->GorevBitti.AddUObject(this, &UGeriDonus::GorevBitti);
	}
}

void UGeriDonus::Deinitialize()
{
	const UGameInstance* Oyun = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		Gorevler->GorevBitti.Remove(GorevKancasi);
	}
	Super::Deinitialize();
}

void UGeriDonus::GorevBitti(const FGorevSatiri& Biten)
{
	// Oyuncu beklemeden sıradaki görevi de bitirdiyse sahne artık yersiz kalır
	Bekleme = Biten.Yer == GeriDonusIci::Yer ? GeriDonusIci::Bekleme : -1.f;
}

void UGeriDonus::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Bekleme < 0.f) return;
	Bekleme = FMath::Max(0.f, Bekleme - DeltaTime);
	const USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	if (Bekleme > 0.f || !Sinema || !Sinema->Hazir()) return;
	Bekleme = -1.f;
	Oynat();
}

bool UGeriDonus::YerBul(FTransform& Cikan) const
{
	const UGameInstance* Oyun = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr;
	const FGorevSatiri* Carsi = nullptr;
	for (int32 i = 0; Gorevler && i < Gorevler->Sayi(); ++i)
	{
		const FGorevSatiri* S = Gorevler->Satir(i);
		if (S && S->Yer == GeriDonusIci::Yer) Carsi = S;
	}
	if (!Carsi) return false;

	// Çarşının çevresinde düz ve boş bir şerit: önce yakındakiler
	FCollisionQueryParams Ayar;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) Ayar.AddIgnoredActor(*It);
	const auto Zemin = [&](const FVector& Yer, double& Z)
	{
		FHitResult Alt;
		if (!GetWorld()->LineTraceSingleByChannel(Alt, Yer + FVector(0, 0, 5000), Yer - FVector(0, 0, 5000), ECC_WorldStatic, Ayar) || Alt.ImpactNormal.Z < 0.96) return false;
		Z = Alt.ImpactPoint.Z;
		return !GetWorld()->OverlapBlockingTestByChannel(Alt.ImpactPoint + FVector(0, 0, 210), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(170.f), Ayar);
	};
	for (const double Uzak : { 0.0, 500.0, 1000.0, 1600.0, 2300.0, 3200.0 })
	{
		for (int32 Aci = 0; Aci < 360; Aci += 45)
		{
			const FVector Orta = Carsi->Hedef + FRotator(0, Aci, 0).Vector() * Uzak;
			for (int32 Yon = 0; Yon < 360; Yon += 45)
			{
				const FVector Ileri = FRotator(0, Yon, 0).Vector();
				const FVector Yan(-Ileri.Y, Ileri.X, 0);
				double Ilk = 0.0, Z = 0.0;
				bool bBos = Zemin(Orta, Ilk);
				for (double I = -300.0; bBos && I <= GeriDonusIci::Boy; I += 300.0)
				{
					for (const double Y : { -300.0, 0.0, 300.0 })
					{
						bBos = bBos && Zemin(Orta + Ileri * I + Yan * Y, Z) && FMath::Abs(Z - Ilk) < 60.0;
					}
				}
				if (bBos)
				{
					Cikan = FTransform(FRotator(0, Yon, 0), FVector(Orta.X, Orta.Y, Ilk));
					return true;
				}
			}
			if (Uzak == 0.0) break;
		}
	}
	return false;
}

ASahneKisisi* UGeriDonus::Koy(const TCHAR* Kit, const FVector& Yer, const FVector& Bak, float Boy)
{
	const FTransform T(FRotator(0, (Bak - Yer).Rotation().Yaw, 0), Yer + FVector(0, 0, 92.f * Boy), FVector(Boy));
	ASahneKisisi* Kisi = GetWorld()->SpawnActorDeferred<ASahneKisisi>(ASahneKisisi::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Kisi)
	{
		Kisi->Kit = Kit;
		Kisi->FinishSpawning(T);
	}
	return Kisi;
}

bool UGeriDonus::Oynat()
{
	using namespace GeriDonusIci;
	USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	const TArray<FText> Yazi = Metin();
	if (!Sinema || !Sinema->Hazir() || Yazi.Num() < 6 || !YerBul(Sahne))
	{
		UE_LOG(LogGeriDonus, Warning, TEXT("Geri dönüş oynatılamadı (metin %d satır)"), Yazi.Num());
		return false;
	}

	FSinemaAyari Ayar;
	Ayar.bSepya = true;
	const auto Cekim = [&](const FVector& Bas, const FVector& BasBak, const FVector& Bit, const FVector& BitBak, float Sure, const FText& Soz)
	{
		Ayar.Duraklar.Add({ Bas, BasBak, Sure, Soz, false });
		Ayar.Duraklar.Add({ Bit, BitBak, 0.f, FText::GetEmpty(), true });
	};
	Cekim(Nokta(520, 330, 230), Nokta(0, 0, 110), Nokta(380, 280, 190), Nokta(0, 0, 115), Ogulla, Yazi[0]);
	Cekim(Nokta(210, -190, 165), Nokta(20, 60, 140), Nokta(170, -150, 160), Nokta(20, 60, 145), Gelis - Ogulla, Yazi[1]);
	Cekim(Nokta(-260, 130, 175), Nokta(700, 0, 130), Nokta(-200, 100, 170), Nokta(400, 0, 140), Darbe - 0.5f - Gelis, Yazi[2]);
	Cekim(Nokta(120, 420, 170), Nokta(120, 0, 100), Nokta(100, 380, 130), Nokta(80, 0, 80), Gidis - Darbe + 0.5f, Yazi[3]);
	Cekim(Nokta(-230, -110, 90), Nokta(500, 60, 110), Nokta(-250, -110, 110), Nokta(900, 60, 110), Yalniz - Gidis, Yazi[4]);
	Cekim(Nokta(300, 200, 190), Nokta(0, 0, 120), Nokta(560, 380, 620), Nokta(0, 0, 60), Son - Yalniz, Yazi[5]);
	Ayar.HerKare = [this](float Zaman) { Oyna(Zaman); };
	Ayar.Bitince = [this](bool) { Topla(); };
	if (!Sinema->Oyna(MoveTemp(Ayar))) return false;

	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (!It->IsHidden() && FVector::Dist2D(It->GetActorLocation(), Sahne.GetLocation()) < SaklamaYaricapi)
		{
			It->SetActorHiddenInGame(true);
			Saklanan.Add(*It);
		}
	}
	Baba = Koy(TEXT("/Game/Karakterler/Kawa/kawa"), Nokta(0, 0), Nokta(0, -170), 1.f);
	Ogul = Koy(TEXT("/Game/Karakterler/HalkErkek/halk_erkek"), Nokta(40, 120), Nokta(0, 0), 0.92f);
	// Dêw modeli gelene kadar devriyedekiler gibi iri bir halk kıyafeti
	Dew[0] = Koy(TEXT("/Game/Karakterler/HalkRanger/halk_ranger"), Nokta(1150, -90), Nokta(0, 0), 1.25f);
	Dew[1] = Koy(TEXT("/Game/Karakterler/HalkRanger/halk_ranger"), Nokta(1150, 90), Nokta(0, 0), 1.25f);

	const FTransform OcakYeri(Nokta(0, -190));
	if (ANewrozAtesi* A = GetWorld()->SpawnActorDeferred<ANewrozAtesi>(ANewrozAtesi::StaticClass(), OcakYeri, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		A->Boyut = 0.5f;
		A->bYanik = true;
		A->CagirmaYaricapi = 0.f;
		A->FinishSpawning(OcakYeri);
		Ocak = A;
	}
	Adim = 0;
	SonVurus = 0.f;
	UE_LOG(LogGeriDonus, Log, TEXT("Geri dönüş başladı: %s"), *Sahne.GetLocation().ToCompactString());
	return true;
}

void UGeriDonus::Oyna(float Zaman)
{
	using namespace GeriDonusIci;
	if (!Baba.IsValid() || !Ogul.IsValid() || !Dew[0].IsValid() || !Dew[1].IsValid()) return;

	// Ocağın başında çekiç sallar
	if (Zaman < Ogulla && Zaman > SonVurus)
	{
		SonVurus = Zaman + 1.7f;
		Baba->TekSeferlik(TEXT("Sword_Attack"), 1.f);
	}
	const auto Sira = [&](int32 Kacinci, float An) { return Adim == Kacinci && Zaman >= An && ++Adim; };
	if (Sira(0, Ogulla))
	{
		Baba->Don(Ogul->GetActorLocation());
		Ogul->Dongu(TEXT("Idle_Talking_Loop"));
	}
	if (Sira(1, Gelis))
	{
		Ogul->Dongu(TEXT(""));
		Ogul->Don(Nokta(1000, 0));
		Baba->Don(Nokta(1000, 0));
		Dew[0]->Yuru(Nokta(290, -80), 170.f);
		Dew[1]->Yuru(Nokta(290, 120), 170.f);
	}
	if (Sira(2, Darbe - 2.5f)) Baba->Yuru(Nokta(120, -20), 260.f);
	if (Sira(3, Darbe))
	{
		Dew[0]->SetActorLocation(Nokta(270, -50, 115));
		Dew[0]->Don(Baba->GetActorLocation());
		Dew[0]->TekSeferlik(TEXT("Punch_Cross"), 1.f);
	}
	if (Sira(4, Dusus))
	{
		Baba->TekSeferlik(TEXT("Death01"), 1.f);
		// Yerde kalsın: kendi güncellemesi onu hemen ayağa kaldırırdı
		Baba->SetActorTickEnabled(false);
	}
	if (Sira(5, Gidis))
	{
		Ogul->SetActorLocation(Nokta(330, 20, 90));
		Dew[0]->SetActorLocation(Nokta(330, -90, 115));
		Dew[1]->SetActorLocation(Nokta(330, 130, 115));
		Ogul->Yuru(Nokta(1500, 20), 150.f);
		Dew[0]->Yuru(Nokta(1500, -90), 150.f);
		Dew[1]->Yuru(Nokta(1500, 130), 150.f);
	}
	if (Sira(6, Yalniz))
	{
		Baba->Kalk();
		Baba->SetActorLocation(Nokta(0, 0, 92));
		Baba->Don(Nokta(0, -190));
		Ogul->SetActorHiddenInGame(true);
		for (const TWeakObjectPtr<ASahneKisisi>& D : Dew) D->SetActorHiddenInGame(true);
	}
}

void UGeriDonus::Topla()
{
	for (const TWeakObjectPtr<ASahneKisisi>& K : { Baba, Ogul, Dew[0], Dew[1] })
	{
		if (K.IsValid()) K->Destroy();
	}
	if (Ocak.IsValid()) Ocak->Destroy();
	for (const TWeakObjectPtr<AActor>& S : Saklanan)
	{
		if (S.IsValid()) S->SetActorHiddenInGame(false);
	}
	Saklanan.Reset();
	UE_LOG(LogGeriDonus, Log, TEXT("Geri dönüş toplandı"));
}

#if !UE_BUILD_SHIPPING
namespace GeriDonusIci
{
	FAutoConsoleCommandWithWorld Komut(TEXT("newroz.GeriDonusOynat"), TEXT("Kawa'nın oğulları sahnesini oynatır"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UGeriDonus* G = Dunya ? Dunya->GetSubsystem<UGeriDonus>() : nullptr) G->Oynat(); }));
}
#endif
