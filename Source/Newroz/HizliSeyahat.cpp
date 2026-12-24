#include "HizliSeyahat.h"

#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogHizliSeyahat, Log, All);

namespace
{
	const TCHAR* KayitYeri = TEXT("Seyahat");
	constexpr float ZiyaretYaricapi = 10.f;   // m
	constexpr float VarisUzakligi = 7.f;      // kapının şehir tarafına, m
	constexpr float KararmaSuresi = 0.35f;

	FVector2D Nokta(const TSharedPtr<FJsonObject>& O)
	{
		return O.IsValid() ? FVector2D(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("z"))) : FVector2D::ZeroVector;
	}

	TArray<FVector2D> Cizgi(const TSharedPtr<FJsonObject>& Kok, const TCHAR* Alan)
	{
		TArray<FVector2D> Sonuc;
		const TArray<TSharedPtr<FJsonValue>>* Dizi = nullptr;
		if (!Kok->TryGetArrayField(Alan, Dizi)) return Sonuc;
		for (const TSharedPtr<FJsonValue>& D : *Dizi)
		{
			if (D->Type == EJson::Array)
			{
				const TArray<TSharedPtr<FJsonValue>>& XZ = D->AsArray();
				if (XZ.Num() >= 2) Sonuc.Add(FVector2D(XZ[0]->AsNumber(), XZ[1]->AsNumber()));
			}
			else if (D->Type == EJson::Object)
			{
				Sonuc.Add(Nokta(D->AsObject()));
			}
		}
		return Sonuc;
	}
}

bool UHizliSeyahat::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UHizliSeyahat::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHizliSeyahat, STATGROUP_Tickables);
}

void UHizliSeyahat::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	HaritayiOku();

	if (UGameplayStatics::DoesSaveGameExist(KayitYeri, 0))
	{
		if (const UHizliSeyahatKaydi* Kayit = Cast<UHizliSeyahatKaydi>(UGameplayStatics::LoadGameFromSlot(KayitYeri, 0)))
		{
			for (FSeyahatDuragi& D : Liste) D.bAcik = Kayit->Acilanlar.Contains(D.Id);
		}
	}
}

void UHizliSeyahat::HaritayiOku()
{
	Liste.Reset();
	FString Metin;
	TSharedPtr<FJsonObject> Kok;
	if (!FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / TEXT("Veri/harita.json"))) ||
		!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Kok) || !Kok.IsValid())
	{
		UE_LOG(LogHizliSeyahat, Warning, TEXT("Veri/harita.json okunamadı; hızlı seyahat kapalı"));
		return;
	}

	Sur = Cizgi(Kok, TEXT("disSur"));
	Ickale = Cizgi(Kok, TEXT("ickaleAlani"));
	Dicle = Cizgi(Kok, TEXT("dicle"));

	const TSharedPtr<FJsonObject>* Yerler = nullptr;
	const TSharedPtr<FJsonObject>* DortYol = nullptr;
	Merkez = Kok->TryGetObjectField(TEXT("yerler"), Yerler) && (*Yerler)->TryGetObjectField(TEXT("dortYol"), DortYol)
		? Nokta(*DortYol) : FVector2D::ZeroVector;

	auto Ekle = [this](FName Id, const FString& Ad, const FVector2D& Konum)
	{
		FSeyahatDuragi D;
		D.Id = Id;
		D.Ad = FText::FromString(Ad);
		D.Konum = Konum;
		const FVector2D Ice = (Merkez - Konum).GetSafeNormal();
		D.Varis = Konum + Ice * VarisUzakligi;
		Liste.Add(D);
	};

	const TArray<TSharedPtr<FJsonValue>>* Kapilar = nullptr;
	if (Kok->TryGetArrayField(TEXT("kapilar"), Kapilar))
	{
		for (const TSharedPtr<FJsonValue>& K : *Kapilar)
		{
			const TSharedPtr<FJsonObject> O = K->AsObject();
			const TSharedPtr<FJsonObject>* Konum = nullptr;
			if (O.IsValid() && O->TryGetObjectField(TEXT("konum"), Konum))
			{
				Ekle(FName(O->GetStringField(TEXT("id"))), O->GetStringField(TEXT("name")), Nokta(*Konum));
			}
		}
	}
	const TSharedPtr<FJsonObject>* IckaleKapisi = nullptr;
	if (Kok->TryGetObjectField(TEXT("ickaleKapisi"), IckaleKapisi))
	{
		Ekle(TEXT("ickaleKapi"), TEXT("İçkale Kapısı"), Nokta(*IckaleKapisi));
	}
}

void UHizliSeyahat::Kaydet() const
{
	UHizliSeyahatKaydi* Kayit = Cast<UHizliSeyahatKaydi>(UGameplayStatics::CreateSaveGameObject(UHizliSeyahatKaydi::StaticClass()));
	for (const FSeyahatDuragi& D : Liste)
	{
		if (D.bAcik) Kayit->Acilanlar.Add(D.Id);
	}
	UGameplayStatics::SaveGameToSlot(Kayit, KayitYeri, 0);
}

void UHizliSeyahat::Bildir(const FText& Yazi, float Sure)
{
	BildirimYazisi = Yazi;
	BildirimSure = Sure;
}

void UHizliSeyahat::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	BildirimSure = FMath::Max(0.f, BildirimSure - DeltaTime);

	// Kapıların yakınına gelindi mi? Saniyede dört kez bakmak yeter
	YoklamaSayaci -= DeltaTime;
	if (YoklamaSayaci > 0.f || bYolda) return;
	YoklamaSayaci = 0.25f;

	const AKawaCharacter* K = AKawaCharacter::Bul(GetWorld());
	if (!K) return;
	const FVector2D Burasi(K->GetActorLocation().X / 100.f, K->GetActorLocation().Y / 100.f);
	for (FSeyahatDuragi& D : Liste)
	{
		if (D.bAcik || FVector2D::Distance(Burasi, D.Konum) > ZiyaretYaricapi) continue;
		D.bAcik = true;
		Kaydet();
#if PLATFORM_ANDROID || PLATFORM_IOS
		Bildir(FText::Format(NSLOCTEXT("Newroz", "SeyahatAcildiDokunma", "Hızlı seyahat noktası açıldı: {0}"), D.Ad));
#else
		Bildir(FText::Format(NSLOCTEXT("Newroz", "SeyahatAcildi", "Hızlı seyahat noktası açıldı: {0}  (M: harita)"), D.Ad));
#endif
	}
}

void UHizliSeyahat::ImleciAyarla(bool bGoster)
{
	APlayerController* Oyuncu = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Oyuncu) return;
	Oyuncu->SetShowMouseCursor(bGoster);
	// Fare tıklaması yalnız Kawa'nın HaritaTikla eylemiyle işlenir. HUD tıklama kutuları yalnız dokunmayla
	// tetiklensin (bEnableTouchEvents); ikisi birden aynı tıklamayı işlerse harita kapanıp yeniden açılır.
	Oyuncu->bEnableClickEvents = false;
	// Telefonda ekran joystickleri haritanın düğmelerinin üstünde kalıp dokunuşu almasın
	Oyuncu->SetVirtualJoystickVisibility(!bGoster);
	// Haritada sürüklenen parmak ya da fare arkadaki kamerayı döndürmesin
	Oyuncu->SetIgnoreLookInput(bGoster);
	if (bGoster)
	{
		FInputModeGameAndUI Mod;
		Mod.SetHideCursorDuringCapture(false);
		Mod.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Oyuncu->SetInputMode(Mod);
	}
	else
	{
		Oyuncu->SetInputMode(FInputModeGameOnly());
	}
	if (AKawaCharacter* K = Cast<AKawaCharacter>(Oyuncu->GetPawn()))
	{
		K->HaritaTuslari(bGoster);
	}
}

void UHizliSeyahat::HaritaAcKapat()
{
	if (bHaritaAcik)
	{
		HaritayiKapat();
		return;
	}
	if (Liste.IsEmpty() || bYolda) return;
	bHaritaAcik = true;
	// Seçim açık bir kapıdan başlasın
	const int32 Acik = Liste.IndexOfByPredicate([](const FSeyahatDuragi& D) { return D.bAcik; });
	if (!Liste.IsValidIndex(SeciliDurak) || (!Liste[SeciliDurak].bAcik && Acik != INDEX_NONE)) SeciliDurak = FMath::Max(0, Acik);
	ImleciAyarla(true);
}

void UHizliSeyahat::HaritayiKapat()
{
	if (!bHaritaAcik) return;
	bHaritaAcik = false;
	ImleciAyarla(false);
}

void UHizliSeyahat::SecimiKaydir(int32 Yon)
{
	if (Liste.IsEmpty()) return;
	SeciliDurak = (SeciliDurak + Yon + Liste.Num()) % Liste.Num();
}

bool UHizliSeyahat::Git(int32 Sira)
{
	if (Sira == INDEX_NONE) Sira = SeciliDurak;
	if (!Liste.IsValidIndex(Sira) || bYolda) return false;
	SeciliDurak = Sira;
	if (!Liste[Sira].bAcik)
	{
		Bildir(FText::Format(NSLOCTEXT("Newroz", "SeyahatKilitli", "{0} kilitli: önce oraya yürüyerek git"), Liste[Sira].Ad), 3.f);
		return false;
	}

	HaritayiKapat();
	bYolda = true;
	Bildir(FText::Format(NSLOCTEXT("Newroz", "SeyahatYolda", "{0} yolunda…"), Liste[Sira].Ad), KararmaSuresi * 2.f + 0.6f);

	APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	if (Oyuncu && Oyuncu->PlayerCameraManager)
	{
		Oyuncu->PlayerCameraManager->StartCameraFade(0.f, 1.f, KararmaSuresi, FLinearColor::Black, false, true);
	}
	FTimerHandle Sayac;
	GetWorld()->GetTimerManager().SetTimer(Sayac, FTimerDelegate::CreateUObject(this, &UHizliSeyahat::Isinla, Sira), KararmaSuresi + 0.05f, false);
	return true;
}

bool UHizliSeyahat::KapiOnu(int32 Sira, float Uzaklik, FVector& Yer, FRotator& Yon) const
{
	if (!Liste.IsValidIndex(Sira) || !GetWorld()) return false;
	const FSeyahatDuragi& D = Liste[Sira];
	const FVector2D Ice = (Merkez - D.Konum).GetSafeNormal();
	const FVector2D Nokta2 = D.Konum + Ice * Uzaklik;

	// Zemini bul: arazi (Veri/arazi.json, ~55 m'ye çıkıyor) ve kapı kemerinin üstü de kalsın diye yüksekten başla,
	// her vuruştan sonra altından aramayı sürdür; en alttaki düz yüzey zemindir (kemer ya da çatı değil)
	const FVector Ust(Nokta2.X * 100.f, Nokta2.Y * 100.f, 20000.f);
	const FVector Alt(Nokta2.X * 100.f, Nokta2.Y * 100.f, -20000.f);
	FCollisionQueryParams Ayar(SCENE_QUERY_STAT(HizliSeyahat), false);
	const AKawaCharacter* K = AKawaCharacter::Bul(GetWorld());
	if (K) Ayar.AddIgnoredActor(K);
	// Hiç zemin bulunmazsa Kawa'nın bulunduğu yükseklik
	float Z = K ? K->GetActorLocation().Z - 100.f : 0.f;
	FVector Bas = Ust;
	for (int32 i = 0; i < 16; ++i)
	{
		FHitResult Zemin;
		if (!GetWorld()->LineTraceSingleByChannel(Zemin, Bas, Alt, ECC_Pawn, Ayar)) break;
		if (Zemin.ImpactNormal.Z > 0.7f) Z = Zemin.ImpactPoint.Z;
		Bas = Zemin.ImpactPoint - FVector(0.f, 0.f, 5.f);
	}
	Yer = FVector(Ust.X, Ust.Y, Z + 100.f);
	// Kapıya bakan yön (Uzaklik eksiyse kapıdan dışarı, sur dışına bakar)
	Yon = FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(-Ice.Y, -Ice.X)), 0.f);
	return true;
}

void UHizliSeyahat::Isinla(int32 Sira)
{
	FVector Yer;
	FRotator Yon;
	AKawaCharacter* K = AKawaCharacter::Bul(GetWorld());
	// Varışta şehre baksın (kapıya sırtı dönük)
	if (K && KapiOnu(Sira, VarisUzakligi, Yer, Yon))
	{
		const FRotator Sehre = Yon + FRotator(0.f, 180.f, 0.f);
		K->TeleportTo(Yer, Sehre);
		if (AController* C = K->GetController()) C->SetControlRotation(Sehre + FRotator(-12.f, 0.f, 0.f));
	}
	if (APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController(); Oyuncu && Oyuncu->PlayerCameraManager)
	{
		Oyuncu->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.6f, FLinearColor::Black, false, false);
	}
	bYolda = false;
	if (Liste.IsValidIndex(Sira))
	{
		Bildir(Liste[Sira].Ad, 2.5f);
	}
}

void UHizliSeyahat::Sifirla()
{
	for (FSeyahatDuragi& D : Liste) D.bAcik = false;
	if (UGameplayStatics::DoesSaveGameExist(KayitYeri, 0)) UGameplayStatics::DeleteGameInSlot(KayitYeri, 0);
	Bildir(NSLOCTEXT("Newroz", "SeyahatSifir", "Hızlı seyahat noktaları sıfırlandı"), 2.f);
}

void UHizliSeyahat::HepsiniAc()
{
	for (FSeyahatDuragi& D : Liste) D.bAcik = true;
	Kaydet();
}
