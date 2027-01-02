#include "Simir.h"

#include "Algo/BinarySearch.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GeriDonus.h"
#include "GorevYoneticisi.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sinema.h"
#include "Sound/SoundBase.h"
#include "UzakDaglar.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimir, Log, All);

namespace SimirIci
{
	const TCHAR* const Model = TEXT("/Game/Hayvanlar/Simir/simir/SkeletalMeshes/simir.simir");
	const FName GorevYeri(TEXT("hevsel"));
	// Görevin bitiş mesajı okunduktan sonra başlar
	constexpr float Bekleme = 7.5f;
	constexpr int32 Bolum = 4;
	// Saniyedeki kanat vuruşu: bu boyda bir kuş ağır çırpar
	constexpr double VurusHizi = 0.72;
	// Vuruşun bu kadarında kanat iner; iniş kalkıştan uzundur
	constexpr double InisPayi = 0.55;
	// Yön ve yatma, rotanın bu kadar önüne ve arkasına bakılarak bulunur (cm)
	constexpr double Pay = 2500.0;
	constexpr double EnCokYatma = 34.0;
	const FLinearColor Sac[2] = { FLinearColor(0.055f, 0.03f, 0.018f), FLinearColor(0.02f, 0.014f, 0.01f) };

	FQuat Cevir(const FVector& Eksen, double Derece) { return FQuat(Eksen, FMath::DegreesToRadians(Derece)); }

	TSharedPtr<FJsonObject> JsonOku(const TCHAR* Dosya)
	{
		FString Yazi;
		TSharedPtr<FJsonObject> Kok;
		if (!FFileHelper::LoadFileToString(Yazi, *(FPaths::ProjectDir() / TEXT("Veri") / Dosya))) return nullptr;
		return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Yazi), Kok) ? Kok : nullptr;
	}

	TArray<FText> Metin()
	{
		TArray<FText> Sonuc;
		const TSharedPtr<FJsonObject> Kok = JsonOku(TEXT("hikaye.json"));
		const TArray<TSharedPtr<FJsonValue>>* Bolumler = nullptr;
		if (!Kok || !Kok->TryGetArrayField(TEXT("bolumler"), Bolumler)) return Sonuc;
		for (const TSharedPtr<FJsonValue>& B : *Bolumler)
		{
			const TSharedPtr<FJsonObject>* Masal = nullptr;
			if (B->AsObject()->GetIntegerField(TEXT("sira")) != Bolum || !B->AsObject()->TryGetObjectField(TEXT("simir"), Masal)) continue;
			TArray<FString> Satirlar;
			(*Masal)->TryGetStringArrayField(TEXT("metin"), Satirlar);
			for (const FString& S : Satirlar) Sonuc.Add(FText::FromString(S));
		}
		return Sonuc;
	}

	/** Dosyadaki [ileri, yukarı, sağ] metre üçlüsü. */
	bool Uclu(const TSharedPtr<FJsonValue>& Deger, FVector& Cikan)
	{
		const TArray<TSharedPtr<FJsonValue>>* U = nullptr;
		if (!Deger || !Deger->TryGetArray(U) || U->Num() != 3) return false;
		Cikan = FVector((*U)[0]->AsNumber(), (*U)[2]->AsNumber(), (*U)[1]->AsNumber()) * 100.0;
		return true;
	}
}

int32 USimirGovdesi::Kemik(const TCHAR* Ad)
{
	return Cast<USkeletalMesh>(GetSkinnedAsset())->GetRefSkeleton().FindBoneIndex(Ad);
}

bool USimirGovdesi::Kur()
{
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, SimirIci::Model);
	if (!Model) return false;
	SetSkinnedAssetAndUpdate(Model);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);
	// Kanatlar modeldeki duruşun dışına taşar
	SetBoundsScale(1.6f);

	const FReferenceSkeleton& Iskelet = Model->GetRefSkeleton();
	const int32 Sayi = Iskelet.GetNum();
	Ebeveyn.SetNum(Sayi);
	Asil.SetNum(Sayi);
	for (int32 I = 0; I < Sayi; ++I)
	{
		Ebeveyn[I] = Iskelet.GetParentIndex(I);
		Asil[I] = Ebeveyn[I] == INDEX_NONE ? Iskelet.GetRefBonePose()[I] : Iskelet.GetRefBonePose()[I] * Asil[Ebeveyn[I]];
	}
	Donus.Init(FQuat::Identity, Sayi);
	Yer.SetNumZeroed(Sayi);

	Govde = Kemik(TEXT("govde"));
	Gogus = Kemik(TEXT("gogus"));
	Boyun[0] = Kemik(TEXT("boyun1"));
	Boyun[1] = Kemik(TEXT("boyun2"));
	Bas = Kemik(TEXT("bas"));
	const TCHAR* const KuyrukAdi[] = { TEXT("kuyruk1"), TEXT("kuyruk2"), TEXT("kuyruk3"), TEXT("kuyruk4") };
	const TCHAR* const KanatAdi[2][4] = {
		{ TEXT("omuz_l"), TEXT("onkol_l"), TEXT("el_l"), TEXT("uc_l") },
		{ TEXT("omuz_r"), TEXT("onkol_r"), TEXT("el_r"), TEXT("uc_r") } };
	bool bTamam = Govde != INDEX_NONE && Gogus != INDEX_NONE && Boyun[0] != INDEX_NONE && Boyun[1] != INDEX_NONE && Bas != INDEX_NONE;
	for (int32 I = 0; I < 4; ++I)
	{
		Kuyruk[I] = Kemik(KuyrukAdi[I]);
		Kanat[0][I] = Kemik(KanatAdi[0][I]);
		Kanat[1][I] = Kemik(KanatAdi[1][I]);
		bTamam = bTamam && Kuyruk[I] != INDEX_NONE && Kanat[0][I] != INDEX_NONE && Kanat[1][I] != INDEX_NONE;
	}
	if (!bTamam) Asil.Reset();
	return bTamam;
}

void USimirGovdesi::Durusla(const FSimirDurusu& D)
{
	if (Asil.IsEmpty()) return;
	using SimirIci::Cevir;
	const FVector Ileri = FVector::XAxisVector, Sag = FVector::YAxisVector, Yukari = FVector::ZAxisVector;

	// Vuruşun açısı: 0'da kanat en yukarıda, π'de en aşağıda. İniş ve kalkış ayrı hızda.
	const auto Aci = [&](double Gecikme)
	{
		const double E = FMath::Frac(D.Evre - Gecikme + 1.0);
		return UE_DOUBLE_PI * (E < SimirIci::InisPayi ? E / SimirIci::InisPayi : 1.0 + (E - SimirIci::InisPayi) / (1.0 - SimirIci::InisPayi));
	};
	const double C = D.Cirpma;
	// Kalkarken kanat bükülür, inerken gergindir
	const double Kalkis = FMath::Max(0.0, -FMath::Sin(Aci(0.04)));

	TArray<FQuat, TInlineAllocator<48>> Sapma;
	Sapma.Init(FQuat::Identity, Asil.Num());
	Sapma[Govde] = Cevir(Sag, -2.0 * C * FMath::Sin(Aci(0.0)));
	for (int32 K = 0; K < 2; ++K)
	{
		// Sağ kanatta artı açı yukarı ve geriye; solda tersi
		const double Y = K == 0 ? -1.0 : 1.0;
		const double Omuz = 7.0 + C * (4.0 + 31.0 * FMath::Cos(Aci(0.0)));
		const double Onkol = -3.0 + C * (13.0 * FMath::Cos(Aci(0.09)) - 16.0 * Kalkis);
		const double El = 2.0 + C * (15.0 * FMath::Cos(Aci(0.17)) - 20.0 * Kalkis);
		// Uç telekler havanın direnciyle vuruşun tersine esner
		const double Uc = 6.0 + C * 15.0 * FMath::Sin(Aci(0.06));
		const double Bukum = C * 16.0 * Kalkis;
		const double Burulma = C * 9.0 * FMath::Sin(Aci(0.0));
		Sapma[Kanat[K][0]] = Cevir(Ileri, Y * Omuz) * Cevir(Yukari, Y * Bukum) * Cevir(Sag, Burulma);
		Sapma[Kanat[K][1]] = Cevir(Ileri, Y * Onkol) * Cevir(Yukari, -Y * Bukum * 1.7) * Cevir(Sag, Burulma * 0.5);
		Sapma[Kanat[K][2]] = Cevir(Ileri, Y * El) * Cevir(Yukari, Y * Bukum * 1.5);
		Sapma[Kanat[K][3]] = Cevir(Ileri, Y * Uc);
	}
	// Baş, gövde yatıp sallansa da ufku kaybetmez
	const double Sallanti = 2.0 * C * FMath::Sin(Aci(0.0));
	Sapma[Boyun[0]] = Cevir(Ileri, -D.Yatma * 0.2) * Cevir(Sag, Sallanti * 0.5);
	Sapma[Boyun[1]] = Cevir(Ileri, -D.Yatma * 0.2) * Cevir(Sag, Sallanti * 0.5 + 6.0);
	Sapma[Bas] = Cevir(Ileri, -D.Yatma * 0.25) * Cevir(Sag, 6.0);
	for (int32 I = 0; I < 4; ++I)
	{
		// Yelpaze kuyruk vuruşla hafifçe esner, uca doğru gecikerek; dönüşte dümen olur
		const double Dalga = FMath::Sin(UE_DOUBLE_TWO_PI * (D.Evre - 0.11 * (I + 1)));
		Sapma[Kuyruk[I]] = Cevir(Sag, (1.2 + 0.9 * I) * (0.3 + 0.7 * C) * Dalga) * Cevir(Yukari, D.Yatma * 0.05) * Cevir(Ileri, I == 0 ? -D.Yatma * 0.25 : 0.0);
	}

	for (int32 I = 0; I < Asil.Num(); ++I)
	{
		const int32 Ust = Ebeveyn[I];
		Donus[I] = Ust == INDEX_NONE ? Sapma[I] : Donus[Ust] * Sapma[I];
		Yer[I] = Ust == INDEX_NONE ? Asil[I].GetLocation() : Yer[Ust] + Donus[Ust].RotateVector(Asil[I].GetLocation() - Asil[Ust].GetLocation());
	}
	TArray<FTransform, TInlineAllocator<48>> Yeni;
	Yeni.SetNum(Asil.Num());
	for (int32 I = 0; I < Asil.Num(); ++I)
	{
		const int32 Ust = Ebeveyn[I];
		Yeni[I] = FTransform(Donus[I] * Asil[I].GetRotation(), Yer[I], Asil[I].GetScale3D());
		if (BoneSpaceTransforms.IsValidIndex(I)) BoneSpaceTransforms[I] = Ust == INDEX_NONE ? Yeni[I] : Yeni[I].GetRelativeTransform(Yeni[Ust]);
	}
	MarkRefreshTransformDirty();
}

FTransform USimirGovdesi::Sirt(const FVector& SirtYeri) const
{
	if (Asil.IsEmpty()) return GetComponentTransform();
	const FVector Oynayan = Yer[Gogus] + Donus[Gogus].RotateVector(SirtYeri - Asil[Gogus].GetLocation());
	return FTransform(Donus[Gogus], Oynayan) * GetComponentTransform();
}

bool USimirUcusu::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void USimirUcusu::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (UGorevYoneticisi* Gorevler = Dunya.GetGameInstance() ? Dunya.GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		GorevKancasi = Gorevler->GorevBitti.AddUObject(this, &USimirUcusu::GorevBitti);
	}
}

void USimirUcusu::Deinitialize()
{
	const UGameInstance* Oyun = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	if (UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		Gorevler->GorevBitti.Remove(GorevKancasi);
	}
	Super::Deinitialize();
}

void USimirUcusu::GorevBitti(const FGorevSatiri& Biten)
{
	// Oyuncu beklemeden sıradaki görevi de bitirdiyse sahne artık yersiz kalır
	Bekleme = Biten.Yer == SimirIci::GorevYeri ? SimirIci::Bekleme : -1.f;
}

void USimirUcusu::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Bekleme < 0.f) return;
	Bekleme = FMath::Max(0.f, Bekleme - DeltaTime);
	const USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	if (Bekleme > 0.f || !Sinema || !Sinema->Hazir()) return;
	Bekleme = -1.f;
	Oynat();
}

bool USimirUcusu::Oku()
{
	Rota.Reset();
	Ornek.Reset();
	Yol.Reset();
	Cekimler.Reset();
	const TSharedPtr<FJsonObject> Kok = SimirIci::JsonOku(TEXT("sinema.json"));
	const TSharedPtr<FJsonObject>* Simir = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Noktalar = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
	if (!Kok || !Kok->TryGetObjectField(TEXT("simir"), Simir) || !(*Simir)->TryGetArrayField(TEXT("rota"), Noktalar)
		|| !(*Simir)->TryGetArrayField(TEXT("cekimler"), Liste)) return false;

	for (const TSharedPtr<FJsonValue>& N : *Noktalar)
	{
		FVector P;
		if (!SimirIci::Uclu(N, P)) return false;
		Rota.Add(P);
	}
	if (Rota.Num() < 4) return false;

	const auto Cift = [](const FJsonObject& O, const TCHAR* Ad, FVector (&Cikan)[2])
	{
		const TArray<TSharedPtr<FJsonValue>>* D = nullptr;
		return O.TryGetArrayField(Ad, D) && D->Num() == 2 && SimirIci::Uclu((*D)[0], Cikan[0]) && SimirIci::Uclu((*D)[1], Cikan[1]);
	};
	for (const TSharedPtr<FJsonValue>& Oge : *Liste)
	{
		const FJsonObject& O = *Oge->AsObject();
		FSimirCekimi C;
		C.Bas = O.GetNumberField(TEXT("bas")) * 100.0;
		C.Hiz = O.GetNumberField(TEXT("hiz")) * 100.0;
		C.Sure = static_cast<float>(O.GetNumberField(TEXT("sure")));
		const TArray<TSharedPtr<FJsonValue>>* Vurus = nullptr;
		if (O.TryGetArrayField(TEXT("cirpma"), Vurus) && Vurus->Num() == 2)
		{
			C.Cirpma[0] = (*Vurus)[0]->AsNumber();
			C.Cirpma[1] = (*Vurus)[1]->AsNumber();
		}
		O.TryGetBoolField(TEXT("sabit"), C.bSabit);
		if (C.Sure <= 0.f || !Cift(O, TEXT("kamera"), C.Kamera) || !Cift(O, TEXT("bak"), C.Bak)) return false;
		Cekimler.Add(C);
	}

	// Noktalardan geçen Catmull-Rom eğrisi; aralık uzunluğunun kareköküyle açılır ki sık noktalarda düğüm atmasın
	const auto Al = [this](int32 I)
	{
		if (I < 0) return Rota[0] * 2.0 - Rota[1];
		return I < Rota.Num() ? Rota[I] : Rota.Last() * 2.0 - Rota[Rota.Num() - 2];
	};
	constexpr int32 Parca = 48;
	for (int32 I = 0; I + 1 < Rota.Num(); ++I)
	{
		const FVector P[4] = { Al(I - 1), Al(I), Al(I + 1), Al(I + 2) };
		double T[4] = { 0.0 };
		for (int32 J = 1; J < 4; ++J) T[J] = T[J - 1] + FMath::Sqrt(FMath::Max(1.0, FVector::Dist(P[J - 1], P[J])));
		const auto Ara = [&T](const FVector& A, const FVector& B, int32 Ta, int32 Tb, double Z) { return A + (B - A) * ((Z - T[Ta]) / (T[Tb] - T[Ta])); };
		for (int32 J = 0; J < Parca + (I + 2 == Rota.Num() ? 1 : 0); ++J)
		{
			const double Z = FMath::Lerp(T[1], T[2], static_cast<double>(J) / Parca);
			const FVector A1 = Ara(P[0], P[1], 0, 1, Z), A2 = Ara(P[1], P[2], 1, 2, Z), A3 = Ara(P[2], P[3], 2, 3, Z);
			Ornek.Add(Ara(Ara(A1, A2, 0, 2, Z), Ara(A2, A3, 1, 3, Z), 1, 2, Z));
		}
	}
	Yol.Add(0.0);
	for (int32 I = 1; I < Ornek.Num(); ++I) Yol.Add(Yol.Last() + FVector::Dist(Ornek[I - 1], Ornek[I]));
	return !Cekimler.IsEmpty();
}

FVector USimirUcusu::Nokta(double Uzaklik) const
{
	const double U = FMath::Clamp(Uzaklik, 0.0, Yol.Last());
	const int32 Sonraki = FMath::Clamp(Algo::UpperBound(Yol, U), 1, Yol.Num() - 1);
	const double Boy = FMath::Max(1.0, Yol[Sonraki] - Yol[Sonraki - 1]);
	return FMath::Lerp(Ornek[Sonraki - 1], Ornek[Sonraki], (U - Yol[Sonraki - 1]) / Boy);
}

FVector USimirUcusu::Yon(double Uzaklik) const
{
	return (Nokta(Uzaklik + SimirIci::Pay) - Nokta(Uzaklik - SimirIci::Pay)).GetSafeNormal();
}

const FSimirCekimi& USimirUcusu::Cekim(float Zaman, double& Oran) const
{
	int32 I = 0;
	for (; I + 1 < Cekimler.Num() && Zaman >= Cekimler[I].Sure; ++I) Zaman -= Cekimler[I].Sure;
	Oran = FMath::Clamp(Zaman / Cekimler[I].Sure, 0.f, 1.f);
	return Cekimler[I];
}

void USimirUcusu::Kamera(float Zaman, FVector& Goz, FVector& Bak) const
{
	double Oran = 0.0;
	const FSimirCekimi& C = Cekim(Zaman, Oran);
	const double Uzaklik = C.Bas + C.Hiz * C.Sure * Oran;
	const double Yumusak = FMath::SmoothStep(0.0, 1.0, Oran);
	// Kamera kuşun yönüyle döner ama onunla yatmaz
	const FTransform Cerceve(FRotator(0.0, Yon(Uzaklik).Rotation().Yaw, 0.0), Nokta(Uzaklik));
	Goz = C.bSabit ? FMath::Lerp(C.Kamera[0], C.Kamera[1], Yumusak) : Cerceve.TransformPosition(FMath::Lerp(C.Kamera[0], C.Kamera[1], Yumusak));
	Bak = Cerceve.TransformPosition(FMath::Lerp(C.Bak[0], C.Bak[1], Yumusak));
}

bool USimirUcusu::Oynat()
{
	USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	const TArray<FText> Yazi = SimirIci::Metin();
	if (!Sinema || !Sinema->Hazir() || !Oku() || Yazi.Num() < Cekimler.Num())
	{
		UE_LOG(LogSimir, Warning, TEXT("Sîmir uçamadı (%d çekim, metin %d satır)"), Cekimler.Num(), Yazi.Num());
		return false;
	}

	AActor* Yeni = GetWorld()->SpawnActor<AActor>();
	USimirGovdesi* Govde = Yeni ? NewObject<USimirGovdesi>(Yeni) : nullptr;
	if (!Govde || !Govde->Kur())
	{
		UE_LOG(LogSimir, Warning, TEXT("Sîmir'in modeli yüklenemedi"));
		if (Yeni) Yeni->Destroy();
		return false;
	}
	Yeni->SetRootComponent(Govde);
	Govde->RegisterComponent();
	Kus = Yeni;
	Beden = Govde;

	const TCHAR* const Kitler[2] = { TEXT("/Game/Karakterler/HalkKadin/halk_kadin"), TEXT("/Game/Karakterler/HalkErkek/halk_erkek") };
	for (int32 I = 0; I < 2; ++I)
	{
		const FTransform T(Nokta(Cekimler[0].Bas));
		ASahneKisisi* Kisi = GetWorld()->SpawnActorDeferred<ASahneKisisi>(ASahneKisisi::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Kisi) continue;
		Kisi->Kit = Kitler[I];
		Kisi->FinishSpawning(T);
		Kisi->SetActorEnableCollision(false);
		Kisi->GetCharacterMovement()->DisableMovement();
		Kisi->Dongu(TEXT("Spell_Simple_Idle_Loop"));
		// Kitin saçı beyaz gelir, bunlar genç
		TInlineComponentArray<USkeletalMeshComponent*> Parcalar(Kisi);
		for (USkeletalMeshComponent* P : Parcalar)
		{
			for (int32 M = 0; M < P->GetNumMaterials(); ++M)
			{
				if (!P->GetMaterial(M) || !P->GetMaterial(M)->GetName().Contains(TEXT("Hair"))) continue;
				if (UMaterialInstanceDynamic* Sac = P->CreateDynamicMaterialInstance(M)) Sac->SetVectorParameterValue(TEXT("BaseColorFactor"), SimirIci::Sac[I]);
			}
		}
		Yolcu[I] = Kisi;
	}

	FSinemaAyari Ayar;
	for (int32 I = 0; I < Cekimler.Num(); ++I)
	{
		FSinemaDuragi D;
		D.Sure = Cekimler[I].Sure;
		D.Yazi = Yazi[I];
		D.bKes = true;
		Ayar.Duraklar.Add(D);
	}
	Ayar.Kamera = [this](float Zaman, FVector& Goz, FVector& Bak) { Kamera(Zaman, Goz, Bak); };
	Ayar.HerKare = [this](float Zaman) { Oyna(Zaman); };
	Ayar.Bitince = [this](bool) { Topla(); };
	if (!Sinema->Oyna(MoveTemp(Ayar)))
	{
		Topla();
		return false;
	}
	SonVurus = INDEX_NONE;
	Ses = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Wing.S_Wing"));
	Oyna(0.f);
	UE_LOG(LogSimir, Log, TEXT("Sîmir havalandı: rota %.0f m"), Yol.Last() / 100.0);
	return true;
}

void USimirUcusu::Oyna(float Zaman)
{
	if (!Kus.IsValid() || !Beden.IsValid()) return;
	double Oran = 0.0;
	const FSimirCekimi& C = Cekim(Zaman, Oran);
	const double Uzaklik = C.Bas + C.Hiz * C.Sure * Oran;
	const FVector Ileri = Yon(Uzaklik);

	// Dönüşün keskinliği kadar içe yatar
	const FVector Once = Yon(Uzaklik - SimirIci::Pay), Sonra = Yon(Uzaklik + SimirIci::Pay);
	const double Donus = FMath::FindDeltaAngleRadians(Once.HeadingAngle(), Sonra.HeadingAngle()) / (2.0 * SimirIci::Pay);
	const double Yatma = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(C.Hiz * C.Hiz * Donus / 980.0)), -SimirIci::EnCokYatma, SimirIci::EnCokYatma);

	FSimirDurusu D;
	D.Evre = FMath::Frac(Zaman * SimirIci::VurusHizi);
	D.Cirpma = FMath::Lerp(C.Cirpma[0], C.Cirpma[1], FMath::SmoothStep(0.0, 1.0, Oran));
	D.Yatma = Yatma;
	// Kanat inerken gövde yükselir
	const double Yaylanma = -28.0 * D.Cirpma * FMath::Cos(UE_DOUBLE_TWO_PI * (D.Evre - 0.1));
	Kus->SetActorLocationAndRotation(Nokta(Uzaklik) + FVector(0, 0, Yaylanma), FRotator(Ileri.Rotation().Pitch, Ileri.Rotation().Yaw, Yatma));
	Beden->Durusla(D);

	// Her inişte bir kanat sesi; süzülürken duyulmaz, uzaklaştıkça kısılır
	const int32 Vurus = FMath::FloorToInt32(Zaman * SimirIci::VurusHizi);
	if (Vurus != SonVurus)
	{
		SonVurus = Vurus;
		FVector Goz, Bak;
		Kamera(Zaman, Goz, Bak);
		const double Guc = FMath::Clamp(D.Cirpma, 0.0, 1.0) * FMath::Min(1.0, 1800.0 / FMath::Max(1.0, FVector::Dist(Goz, Kus->GetActorLocation())));
		if (Ses && Guc > 0.1) UGameplayStatics::PlaySound2D(this, Ses, static_cast<float>(Guc), FMath::FRandRange(0.92f, 1.06f));
	}

	// Yolcular boynun dibinde, bacakları tüylerin arasında, öne eğilmiş
	const FVector Yerler[2] = { FVector(150, 0, 82), FVector(62, 0, 72) };
	for (int32 I = 0; I < 2; ++I)
	{
		if (Yolcu[I].IsValid()) Yolcu[I]->SetActorTransform(FTransform(FRotator(-16.0, 0, 0), Yerler[I], FVector(0.94)) * Beden->Sirt(FVector::ZeroVector));
	}
}

void USimirUcusu::Topla()
{
	for (TWeakObjectPtr<ASahneKisisi>& Y : Yolcu)
	{
		if (Y.IsValid()) Y->Destroy();
	}
	if (Kus.IsValid()) Kus->Destroy();
	UE_LOG(LogSimir, Log, TEXT("Sîmir sahnesi toplandı"));
}

void USimirUcusu::RotayiDenetle()
{
	if (!Oku())
	{
		UE_LOG(LogSimir, Warning, TEXT("Rota okunamadı"));
		return;
	}
	double EnAz = UE_DOUBLE_BIG_NUMBER, Neresi = 0.0;
	FString Engel;
	const auto Yakla = [&](double Bosluk, double Uzaklik, const FString& Ad)
	{
		if (Bosluk >= EnAz) return;
		EnAz = Bosluk;
		Neresi = Uzaklik;
		Engel = Ad;
	};
	for (const FSimirCekimi& C : Cekimler)
	{
		for (double U = C.Bas; U <= C.Bas + C.Hiz * C.Sure; U += 200.0)
		{
			const FVector P = Nokta(U);
			const FVector Yan = FVector::CrossProduct(FVector::UpVector, Yon(U)).GetSafeNormal();
			// Gövdenin ve iki kanadın altı
			for (const double Y : { -1000.0, -500.0, 0.0, 500.0, 1000.0 })
			{
				const FVector K = P + Yan * Y;
				FHitResult Alt;
				if (GetWorld()->LineTraceSingleByChannel(Alt, K + FVector(0, 0, 20000), K - FVector(0, 0, 200000), ECC_Visibility))
				{
					Yakla(K.Z - Alt.ImpactPoint.Z, U, GetNameSafe(Alt.GetActor()));
				}
				// Uzak dağların çarpışması yok, yüksekliği hesaptan gelir
				if (K.Size2D() > 170000.0) Yakla(K.Z - UUzakDaglar::Yukseklik(FMath::Atan2(K.Y, K.X), K.Size2D() / 100.0) * 100.0, U, TEXT("uzak dağlar"));
			}
		}
	}
	UE_LOG(LogSimir, Log, TEXT("Rota %.0f m; engele en yakın %.1f m, rotanın %.0f. metresinde (%s)"), Yol.Last() / 100.0, EnAz / 100.0, Neresi / 100.0, *Engel);
}

#if !UE_BUILD_SHIPPING
namespace SimirIci
{
	FAutoConsoleCommandWithWorld Oynatma(TEXT("newroz.SimirOynat"), TEXT("Sîmir'in dağlara uçuşunu oynatır"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (USimirUcusu* S = Dunya ? Dunya->GetSubsystem<USimirUcusu>() : nullptr) S->Oynat(); }));
	FAutoConsoleCommandWithWorld Denetim(TEXT("newroz.SimirRota"), TEXT("Sîmir'in rotasında engele en yakın yeri yazar"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (USimirUcusu* S = Dunya ? Dunya->GetSubsystem<USimirUcusu>() : nullptr) S->RotayiDenetle(); }));
}
#endif
