#include "Basarimlar.h"

#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogBasarim, Log, All);

void UBasarimlar::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UGorevYoneticisi* Gorevler = Cast<UGorevYoneticisi>(Collection.InitializeDependency(UGorevYoneticisi::StaticClass()));

	ListeyiKur();
	YerleriOku();
	Yukle();
	// Başarımlar gelmeden önce biten görevler de sayılsın; bunlar için bildirim gösterilmez
	bAtesYakildi = AtesGoreviBitti();
	if (Denetle(false)) Kaydet();
	UE_LOG(LogBasarim, Log, TEXT("Başarımlar: %d/%d kazanıldı, %d/%d yer gezildi"),
		Kazanilanlar.Num(), Liste.Num(), Gezilenler.Num(), GezilecekYerler.Num());

	if (Gorevler)
	{
		GorevKancasi = Gorevler->GorevBitti.AddUObject(this, &UBasarimlar::GorevBitti);
	}
	// Yerlere yaklaşıldı mı, halay çekiliyor mu: saniyede dört kez bakmak yeter
	Yoklama = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBasarimlar::Yokla), 0.25f);
}

void UBasarimlar::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Yoklama);
	if (UGorevYoneticisi* Gorevler = GetGameInstance()->GetSubsystem<UGorevYoneticisi>())
	{
		Gorevler->GorevBitti.Remove(GorevKancasi);
	}
	Super::Deinitialize();
}

void UBasarimlar::ListeyiKur()
{
	auto Ekle = [this](const TCHAR* Id, const TCHAR* Ad, const TCHAR* Aciklama, EBasarimKosulu Kosul, int32 Gereken = 0, TArray<FName> Yerler = {})
	{
		Liste.Add({ FName(Id), FText::FromString(Ad), FText::FromString(Aciklama), Kosul, Gereken, MoveTemp(Yerler) });
	};
	// Kimlikler kayıtta durur: sonradan değiştirilmez
	Ekle(TEXT("yolaCiktin"), TEXT("Yola çıktın"), TEXT("Sur İçi'nde 3 yer gez"), EBasarimKosulu::YerGez, 3);
	Ekle(TEXT("gezgin"), TEXT("Gezgin"), TEXT("15 yer gez"), EBasarimKosulu::YerGez, 15);
	Ekle(TEXT("amedKasifi"), TEXT("Amed kâşifi"), TEXT("Bütün yerleri gez"), EBasarimKosulu::YerGez);
	Ekle(TEXT("dortKapi"), TEXT("Dört kapı"), TEXT("Dağ, Urfa, Mardin ve Yeni Kapı'ya git"), EBasarimKosulu::YerGez, 0,
		{ TEXT("dagKapi"), TEXT("urfaKapi"), TEXT("mardinKapi"), TEXT("yeniKapi") });
	Ekle(TEXT("burclar"), TEXT("Burçların dibinde"), TEXT("Keçi, Yedi Kardeş ve Evli Beden burçlarına git"), EBasarimKosulu::YerGez, 0,
		{ TEXT("keciBurcu"), TEXT("yediKardes"), TEXT("evliBeden") });
	Ekle(TEXT("surDisi"), TEXT("Surların ötesi"), TEXT("Hevsel Bahçeleri'ne, Dicle'ye ve On Gözlü Köprü'ye git"), EBasarimKosulu::YerGez, 0,
		{ TEXT("hevsel"), TEXT("dicle"), TEXT("kopru") });
	Ekle(TEXT("newrozAtesi"), TEXT("Newroz ateşi"), TEXT("Bir Newroz ateşi yak"), EBasarimKosulu::AtesYak);
	Ekle(TEXT("halay"), TEXT("Halaya dur"), TEXT("Halay çek"), EBasarimKosulu::HalayCek);
	Ekle(TEXT("ilkGorev"), TEXT("İlk adım"), TEXT("Bir görev bitir"), EBasarimKosulu::GorevBitir, 1);
	Ekle(TEXT("butunGorevler"), TEXT("Kawa'nın yolu"), TEXT("Bütün görevleri bitir"), EBasarimKosulu::GorevBitir);
}

void UBasarimlar::YerleriOku()
{
	FString Metin;
	TSharedPtr<FJsonObject> Kok;
	const TArray<TSharedPtr<FJsonValue>>* Dizi = nullptr;
	if (!FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / TEXT("Veri/hikaye.json"))) ||
		!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Kok) || !Kok.IsValid() || !Kok->TryGetArrayField(TEXT("yerler"), Dizi))
	{
		UE_LOG(LogBasarim, Warning, TEXT("Veri/hikaye.json okunamadı; gezme başarımları kazanılamaz"));
		return;
	}
	for (const TSharedPtr<FJsonValue>& Deger : *Dizi)
	{
		const TSharedPtr<FJsonObject>* Yer = nullptr;
		const TSharedPtr<FJsonObject>* Pos = nullptr;
		FString Id;
		double X = 0.0, Z = 0.0, R = 0.0;
		if (!Deger->TryGetObject(Yer) || !(*Yer)->TryGetStringField(TEXT("id"), Id) || !(*Yer)->TryGetNumberField(TEXT("r"), R) ||
			!(*Yer)->TryGetObjectField(TEXT("pos"), Pos) || !(*Pos)->TryGetNumberField(TEXT("x"), X) || !(*Pos)->TryGetNumberField(TEXT("z"), Z)) continue;
		// Harita düzlemi (x, z) metre → Unreal (X, Y) cm
		GezilecekYerler.Add({ FName(*Id), FVector2D(X, Z) * 100.0, static_cast<float>(R * 100.0) });
	}
	// Listedeki bir kimlik dosyada yoksa o başarım hiç kazanılamaz; sessiz kalmasın
	for (const FBasarim& B : Liste)
	{
		for (const FName& Id : B.Yerler)
		{
			if (!GezilecekYerler.ContainsByPredicate([&Id](const FGezilecekYer& Y) { return Y.Id == Id; }))
			{
				UE_LOG(LogBasarim, Warning, TEXT("'%s' başarımındaki yer hikaye.json'da yok: %s"), *B.Ad.ToString(), *Id.ToString());
			}
		}
	}
}

void UBasarimlar::Ilerleme(const FBasarim& B, int32& Var, int32& Gereken) const
{
	Var = 0;
	Gereken = 1;
	switch (B.Kosul)
	{
	case EBasarimKosulu::YerGez:
	{
		int32 Aday = 0;
		for (const FGezilecekYer& Y : GezilecekYerler)
		{
			if (!B.Yerler.IsEmpty() && !B.Yerler.Contains(Y.Id)) continue;
			++Aday;
			Var += Gezilenler.Contains(Y.Id) ? 1 : 0;
		}
		// Yer listesi eksik okunduysa azıyla kazanılmasın
		Gereken = B.Gereken > 0 ? B.Gereken : B.Yerler.IsEmpty() ? Aday : B.Yerler.Num();
		break;
	}
	case EBasarimKosulu::GorevBitir:
	{
		const UGorevYoneticisi* Gorevler = GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
		Var = Gorevler ? Gorevler->Sira() : 0;
		Gereken = B.Gereken > 0 ? B.Gereken : Gorevler ? Gorevler->Sayi() : 0;
		break;
	}
	case EBasarimKosulu::AtesYak:
		Var = bAtesYakildi ? 1 : 0;
		break;
	case EBasarimKosulu::HalayCek:
		Var = bHalayCekildi ? 1 : 0;
		break;
	}
	if (Kazanildi(B.Id)) Var = FMath::Max(Var, Gereken);
	Var = FMath::Min(Var, Gereken);
}

bool UBasarimlar::Denetle(bool bBildir)
{
	bool bYeni = false;
	for (int32 i = 0; i < Liste.Num(); ++i)
	{
		const FBasarim& B = Liste[i];
		if (Kazanildi(B.Id)) continue;
		int32 Var = 0, Gereken = 0;
		Ilerleme(B, Var, Gereken);
		if (Gereken <= 0 || Var < Gereken) continue;
		Kazanilanlar.Add(B.Id);
		if (bBildir) BildirimSirasi.Add(i);
		bYeni = true;
		UE_LOG(LogBasarim, Log, TEXT("Başarım kazanıldı: %s"), *B.Ad.ToString());
	}
	return bYeni;
}

bool UBasarimlar::Yokla(float GecenSure)
{
	const UWorld* Dunya = GetGameInstance()->GetWorld();
	// Oyun duruyorken (fotoğraf modu, menü) ilerleme sayılmaz
	if (!Dunya || !Dunya->HasBegunPlay() || Dunya->IsPaused()) return true;
	const APlayerController* Oyuncu = Dunya->GetFirstPlayerController();
	const AKawaCharacter* Kawa = Oyuncu ? Cast<AKawaCharacter>(Oyuncu->GetPawn()) : nullptr;
	if (!Kawa) return true;

	bool bDegisti = false;
	const FVector2D Burasi(Kawa->GetActorLocation());
	for (const FGezilecekYer& Y : GezilecekYerler)
	{
		if (FVector2D::DistSquared(Burasi, Y.Konum) > FMath::Square(Y.Yaricap) || Gezilenler.Contains(Y.Id)) continue;
		Gezilenler.Add(Y.Id);
		bDegisti = true;
	}
	if (!bHalayCekildi && Kawa->HalayCekiyor())
	{
		bHalayCekildi = true;
		bDegisti = true;
	}
	if (bDegisti)
	{
		Denetle(true);
		Kaydet();
	}
	return true;
}

void UBasarimlar::AtesYakildi()
{
	bAtesYakildi = true;
	if (Denetle(true)) Kaydet();
}

bool UBasarimlar::AtesGoreviBitti() const
{
	const UGorevYoneticisi* Gorevler = GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
	for (int32 i = 0; Gorevler && i < Gorevler->Sira(); ++i)
	{
		const FGorevSatiri* Gorev = Gorevler->Satir(i);
		if (Gorev && Gorev->Kosul == EGorevKosulu::AtesiYak) return true;
	}
	return false;
}

void UBasarimlar::GorevBitti(const FGorevSatiri& Biten)
{
	if (Denetle(true)) Kaydet();
}

const FBasarim* UBasarimlar::Bildirim() const
{
	return BildirimSirasi.IsEmpty() ? nullptr : &Liste[BildirimSirasi[0]];
}

void UBasarimlar::BildirimCizildi(float GecenSure)
{
	BildirimSuresi += GecenSure;
	if (BildirimSuresi < BildirimBoyu || BildirimSirasi.IsEmpty()) return;
	BildirimSirasi.RemoveAt(0);
	BildirimSuresi = 0.f;
}

void UBasarimlar::Yukle()
{
	const UBasarimKaydi* Kayit = UGameplayStatics::DoesSaveGameExist(KayitAdi, 0)
		? Cast<UBasarimKaydi>(UGameplayStatics::LoadGameFromSlot(KayitAdi, 0)) : nullptr;
	if (!Kayit) return;
	Kazanilanlar.Append(Kayit->Kazanilanlar);
	Gezilenler.Append(Kayit->Gezilenler);
}

void UBasarimlar::Kaydet() const
{
	UBasarimKaydi* Kayit = Cast<UBasarimKaydi>(UGameplayStatics::CreateSaveGameObject(UBasarimKaydi::StaticClass()));
	if (!Kayit) return;
	Kayit->Kazanilanlar = Kazanilanlar.Array();
	Kayit->Gezilenler = Gezilenler.Array();
	if (!UGameplayStatics::SaveGameToSlot(Kayit, KayitAdi, 0))
	{
		UE_LOG(LogBasarim, Warning, TEXT("Başarımlar kaydedilemedi"));
	}
}

void UBasarimlar::Sifirla()
{
	Kazanilanlar.Reset();
	Gezilenler.Reset();
	BildirimSirasi.Reset();
	BildirimSuresi = 0.f;
	bAtesYakildi = AtesGoreviBitti();
	bHalayCekildi = false;
	UGameplayStatics::DeleteGameInSlot(KayitAdi, 0);
}
