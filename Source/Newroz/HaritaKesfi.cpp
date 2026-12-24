#include "HaritaKesfi.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HizliSeyahat.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"

namespace KesifIci
{
	const TCHAR* const KayitAdi = TEXT("Kesif");
	/** Kawa'nın gördüğü çevre (m). */
	constexpr float GorusYaricapi = 32.f;
	/** Yürürken her hücrede dosyaya yazılmasın. */
	constexpr float KayitAraligi = 5.f;
}

bool UHaritaKesfi::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UHaritaKesfi::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	Hucreler.Init(false, KenarSayisi * KenarSayisi);
	if (!UGameplayStatics::DoesSaveGameExist(KesifIci::KayitAdi, 0)) return;

	const UKesifKaydi* Kayit = Cast<UKesifKaydi>(UGameplayStatics::LoadGameFromSlot(KesifIci::KayitAdi, 0));
	if (!Kayit || Kayit->Kenar != KenarSayisi || Kayit->Hucreler.Num() != (Hucreler.Num() + 7) / 8) return;
	for (int32 i = 0; i < Hucreler.Num(); ++i)
	{
		Hucreler[i] = (Kayit->Hucreler[i / 8] >> (i % 8) & 1) != 0;
	}
}

void UHaritaKesfi::Deinitialize()
{
	if (KayitSayaci >= 0.f) Kaydet();
	Super::Deinitialize();
}

bool UHaritaKesfi::Acik(int32 X, int32 Z) const
{
	const int32 i = Z * KenarSayisi + X;
	return X >= 0 && Z >= 0 && X < KenarSayisi && Z < KenarSayisi && Hucreler.IsValidIndex(i) && Hucreler[i];
}

bool UHaritaKesfi::Ac(const FVector2D& Konum, float Yaricap)
{
	if (Hucreler.IsEmpty()) return false;
	bool bYeni = false;
	const FVector2D Yerel = Konum / HucreBoyu + FVector2D(KenarSayisi / 2);
	const float R = Yaricap / HucreBoyu;
	for (int32 Z = FMath::Max(0, FMath::FloorToInt32(Yerel.Y - R)); Z <= FMath::Min<int32>(KenarSayisi - 1, FMath::FloorToInt32(Yerel.Y + R)); ++Z)
	{
		for (int32 X = FMath::Max(0, FMath::FloorToInt32(Yerel.X - R)); X <= FMath::Min<int32>(KenarSayisi - 1, FMath::FloorToInt32(Yerel.X + R)); ++X)
		{
			FBitReference Hucre = Hucreler[Z * KenarSayisi + X];
			if (Hucre || FVector2D::Distance(FVector2D(X + 0.5, Z + 0.5), Yerel) > R) continue;
			Hucre = true;
			bYeni = true;
		}
	}
	return bYeni;
}

void UHaritaKesfi::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (KayitSayaci >= 0.f && (KayitSayaci -= DeltaTime) < 0.f) Kaydet();

	YoklamaSayaci -= DeltaTime;
	if (YoklamaSayaci > 0.f) return;
	YoklamaSayaci = 0.25f;

	bool bYeni = false;
	if (const AKawaCharacter* K = AKawaCharacter::Bul(GetWorld()))
	{
		bYeni = Ac(FVector2D(K->GetActorLocation()) / 100.0, KesifIci::GorusYaricapi);
	}
	// Açılmış kapıya bir kez gidilmiştir; keşif kaydından eski oyunlarda da çevresi açık görünsün
	if (const UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>())
	{
		for (const FSeyahatDuragi& D : Seyahat->Duraklar())
		{
			if (D.bAcik) bYeni |= Ac(D.Konum, KesifIci::GorusYaricapi);
		}
	}
	if (bYeni && KayitSayaci < 0.f) KayitSayaci = KesifIci::KayitAraligi;
}

void UHaritaKesfi::Kaydet()
{
	KayitSayaci = -1.f;
	UKesifKaydi* Kayit = Cast<UKesifKaydi>(UGameplayStatics::CreateSaveGameObject(UKesifKaydi::StaticClass()));
	Kayit->Kenar = KenarSayisi;
	Kayit->Hucreler.SetNumZeroed((Hucreler.Num() + 7) / 8);
	for (TConstSetBitIterator<> It(Hucreler); It; ++It)
	{
		Kayit->Hucreler[It.GetIndex() / 8] |= 1 << (It.GetIndex() % 8);
	}
	UGameplayStatics::SaveGameToSlot(Kayit, KesifIci::KayitAdi, 0);
}

void UHaritaKesfi::Sifirla()
{
	Hucreler.Init(false, KenarSayisi * KenarSayisi);
	KayitSayaci = -1.f;
	UGameplayStatics::DeleteGameInSlot(KesifIci::KayitAdi, 0);
}

#if !UE_BUILD_SHIPPING
namespace KesifIci
{
	FAutoConsoleCommandWithWorld KomutSifirla(TEXT("newroz.KesifSifirla"), TEXT("Haritada gezilmiş yerleri yeniden karartır"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UHaritaKesfi* K = Dunya ? Dunya->GetSubsystem<UHaritaKesfi>() : nullptr) K->Sifirla(); }));
}
#endif
