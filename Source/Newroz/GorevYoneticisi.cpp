#include "GorevYoneticisi.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GorevHedefi.h"
#include "HaritaKesfi.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozAtesi.h"

DEFINE_LOG_CATEGORY_STATIC(LogGorev, Log, All);

void UGorevYoneticisi::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Tablo = LoadObject<UDataTable>(nullptr, TabloYolu);
	if (Tablo && Tablo->GetRowStruct() == FGorevSatiri::StaticStruct())
	{
		Satirlar = Tablo->GetRowNames();
	}
	else
	{
		UE_LOG(LogGorev, Warning, TEXT("Görev tablosu bulunamadı: %s (Araclar/gorevleri_kur.py ile üretilir)"), TabloYolu);
		Tablo = nullptr;
	}
	Yukle();

	// Her oyun dünyası kurulunca sıradaki görevin hedefini koy
	DunyaKancasi = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UGorevYoneticisi::DunyaHazir);
}

void UGorevYoneticisi::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.Remove(DunyaKancasi);
	Super::Deinitialize();
}

const FGorevSatiri* UGorevYoneticisi::Satir(int32 i) const
{
	return Tablo && Satirlar.IsValidIndex(i) ? Tablo->FindRow<FGorevSatiri>(Satirlar[i], TEXT("Gorev")) : nullptr;
}

const FGorevSatiri* UGorevYoneticisi::Guncel() const
{
	return Satir(SiraNo);
}

void UGorevYoneticisi::SirayiBul()
{
	SiraNo = 0;
	while (SiraNo < Satirlar.Num() && Bitenler.Contains(Satirlar[SiraNo]))
	{
		++SiraNo;
	}
}

void UGorevYoneticisi::Yukle()
{
	Bitenler.Reset();
	const UGorevKaydi* Kayit = UGameplayStatics::DoesSaveGameExist(KayitAdi, 0)
		? Cast<UGorevKaydi>(UGameplayStatics::LoadGameFromSlot(KayitAdi, 0)) : nullptr;
	if (Kayit)
	{
		Bitenler.Append(Kayit->Bitenler);
	}
	SirayiBul();
	UE_LOG(LogGorev, Log, TEXT("Görevler: %d/%d bitti"), SiraNo, Satirlar.Num());
}

void UGorevYoneticisi::Kaydet() const
{
	UGorevKaydi* Kayit = Cast<UGorevKaydi>(UGameplayStatics::CreateSaveGameObject(UGorevKaydi::StaticClass()));
	if (!Kayit) return;
	Kayit->Bitenler = Bitenler.Array();
	if (!UGameplayStatics::SaveGameToSlot(Kayit, KayitAdi, 0))
	{
		UE_LOG(LogGorev, Warning, TEXT("Görev ilerlemesi kaydedilemedi"));
	}
}

void UGorevYoneticisi::DunyaHazir(const FActorsInitializedParams& P)
{
	UWorld* Dunya = P.World;
	if (Dunya && Dunya->IsGameWorld() && Dunya->GetGameInstance() == GetGameInstance())
	{
		AtesleriHazirla(Dunya);
		HedefiKur(Dunya);
	}
}

void UGorevYoneticisi::AtesleriHazirla(UWorld* Dunya)
{
	// Araclar/ates_yerlestir.py'deki büyük ateşin boyu
	constexpr float AtesBoyutu = 2.6f;
	for (int32 i = 0; i < Satirlar.Num(); ++i)
	{
		const FGorevSatiri* G = Satir(i);
		if (!G || G->Kosul != EGorevKosulu::AtesiYak) continue;
		// Haritada ateş zaten varsa (Araclar/ates_yerlestir.py) yalnız durumu verilir: görev bittiyse yanık gelsin.
		// Aktörlerin BeginPlay'inden önce çalışıyoruz; Yak() halkı toplar, burada gerekmez.
		if (ANewrozAtesi* Var = AGorevHedefi::AtesBul(Dunya, G->Hedef, G->Yaricap))
		{
			if (Bitenler.Contains(Satirlar[i])) Var->bYanik = true;
			continue;
		}

		// Yükseklik 0; ateş BeginPlay'de altındaki zemine (burcun tepesine) kendisi oturur
		const FTransform Yer(FVector(G->Hedef.X, G->Hedef.Y, 0.f));
		ANewrozAtesi* Ates = Dunya->SpawnActorDeferred<ANewrozAtesi>(ANewrozAtesi::StaticClass(), Yer, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Ates) continue;
		Ates->Boyut = AtesBoyutu;
		// Görev daha önce bittiyse ateş yanık gelsin
		Ates->bYanik = Bitenler.Contains(Satirlar[i]);
		Ates->FinishSpawning(Yer);
		UE_LOG(LogGorev, Log, TEXT("Haritada ateş yok, görev için konuldu: %s"), *G->Yer.ToString());
	}
}

void UGorevYoneticisi::HedefiKur(UWorld* Dunya)
{
	if (AGorevHedefi* Eski = Hedef.Get())
	{
		Eski->Destroy();
	}
	Hedef.Reset();

	const FGorevSatiri* G = Guncel();
	if (!G || !Dunya) return;

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGorevHedefi* Yeni = Dunya->SpawnActor<AGorevHedefi>(G->Hedef, FRotator::ZeroRotator, P);
	if (Yeni)
	{
		Yeni->Kur(*G);
		Hedef = Yeni;
	}
}

void UGorevYoneticisi::Tamamla()
{
	const FGorevSatiri* G = Guncel();
	if (!G) return;

	const FGorevSatiri Biten = *G;
	Bitenler.Add(Satirlar[SiraNo]);
	BildirimUstu = FText::Format(NSLOCTEXT("Gorev", "Bitti", "Görev tamamlandı · {0}/{1}"), SiraNo + 1, Satirlar.Num());
	BildirimYazisi = Biten.BitisMesaji;
	BildirimZamani = FPlatformTime::Seconds();
	SirayiBul();
	Kaydet();
	UE_LOG(LogGorev, Log, TEXT("Görev bitti: %s"), *Biten.Baslik.ToString());

	UWorld* Dunya = Hedef.IsValid() ? Hedef->GetWorld() : GetGameInstance()->GetWorld();
	HedefiKur(Dunya);
	GorevBitti.Broadcast(Biten);
}

void UGorevYoneticisi::Sifirla()
{
	Bitenler.Reset();
	UGameplayStatics::DeleteGameInSlot(KayitAdi, 0);
	SirayiBul();
	BildirimZamani = -1000.0;
	UWorld* Dunya = Hedef.IsValid() ? Hedef->GetWorld() : GetGameInstance()->GetWorld();
	HedefiKur(Dunya);
	// Oyun baştan başlayınca harita da yeniden kararır
	if (UHaritaKesfi* Kesif = Dunya ? Dunya->GetSubsystem<UHaritaKesfi>() : nullptr) Kesif->Sifirla();
}
