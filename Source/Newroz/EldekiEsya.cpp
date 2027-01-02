#include "EldekiEsya.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "KitKarakter.h"
#include "TwoBoneIK.h"
#include "Yuz.h"

namespace EldekiIci
{
	// Modelin kendi uzayında sapın tutulan yeri (Araclar/aksesuar_parcalari.py); ucu sıfır noktasındadır
	const FVector BastonSapi(0.f, 4.2f, 88.2f);
	const FVector DegnekSapi(0.f, 0.f, 95.f);

	// Halkın modeli +Y'ye bakar, sağı -X'tir
	const FVector On(0.f, 1.f, 0.f);

	constexpr float UzakDegnek = 6000.f;
	constexpr float UzakTespih = 1500.f;
	constexpr int32 TaneSayisi = 33;
	constexpr int32 Dugum = TaneSayisi + 1;
	constexpr float Aralik = 1.16f;
	constexpr float ImameBoyu = 7.f;

	/** Yürüyüşün bu kesiminde değnek havada, öne gider: karşı ayakla birlikte. */
	constexpr float KalkisEvresi = 0.36f;
}

bool UEldekiEsya::ElBos(const FString& HareketAdi)
{
	for (const TCHAR* Ad : { TEXT("Idle_Loop"), TEXT("Idle_Talking_Loop"), TEXT("Walk_Loop"), TEXT("Jog_Fwd_Loop") })
	{
		if (HareketAdi.EndsWith(Ad)) return true;
	}
	return false;
}

UEldekiEsya* UEldekiEsya::Ver(AActor& Kisi, USkeletalMeshComponent& Govde, const FString& Ad, const FString& Klasor, const TStaticArray<FLinearColor, 3>& Renkler)
{
	UEldekiEsya* E = NewObject<UEldekiEsya>(&Kisi, NAME_None, RF_Transient);
	if (!E->Kur(Govde, Ad, Klasor, Renkler))
	{
		E->DestroyComponent();
		return nullptr;
	}
	E->RegisterComponent();
	return E;
}

bool UEldekiEsya::Kur(USkeletalMeshComponent& Govde, const FString& Ad, const FString& Klasor, const TStaticArray<FLinearColor, 3>& Renkler)
{
	using namespace EldekiIci;
	Mesh = &Govde;
	bTespih = Ad == TEXT("tespih");
	bBaston = Ad == TEXT("baston");
	auto Model = [&Klasor](const FString& ModelAdi) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *Klasor, *ModelAdi, *ModelAdi)); };
	UStaticMesh* Parca = Model(bTespih ? FString(TEXT("tespih_imame")) : Ad);
	UStaticMesh* Tane = bTespih ? Model(TEXT("tespih_tane")) : nullptr;
	if (!Parca || (bTespih && !Tane)) return false;

	// Değnek sağ elde, tespih solda
	if (bTespih) KoluOku(TEXT("_l"), TEXT("Idle_Torch_Loop"));
	else KoluOku(TEXT("_r"), TEXT("Sword_Attack"));
	if (Kol.Ust == INDEX_NONE || Kol.Alt == INDEX_NONE || Kol.El == INDEX_NONE || Kol.Isaret == INDEX_NONE) return false;

	auto Hazirla = [this, &Renkler](UStaticMeshComponent& B, UStaticMesh* M, float Uzak)
	{
		B.SetupAttachment(Mesh);
		B.SetStaticMesh(M);
		B.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B.SetCullDistance(Uzak);
		for (int32 i = 0; i < 3; ++i) B.SetCustomPrimitiveDataVector4(i * 4, FVector4(Renkler[i].R, Renkler[i].G, Renkler[i].B, 1.0));
		B.RegisterComponent();
	};
	Esya = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Hazirla(*Esya, Parca, bTespih ? UzakTespih : UzakDegnek);
	if (bTespih)
	{
		Taneler = NewObject<UInstancedStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
		Hazirla(*Taneler, Tane, UzakTespih);
		Taneler->SetCastShadow(false);
		TArray<FTransform> Bos;
		Bos.Init(FTransform::Identity, TaneSayisi);
		Taneler->AddInstances(Bos, false);
	}
	Goster(false);
	// Yaşın duruşu kolları da oynatır: sap ondan sonra kavranır
	if (UBeden* Beden = GetOwner()->FindComponentByClass<UBeden>()) Beden->Ardindan.BindUObject(this, &UEldekiEsya::HareketBitti);
	else Bag = Mesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UEldekiEsya::HareketBitti));
	return true;
}

void UEldekiEsya::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	if (Mesh && Bag.IsValid()) Mesh->UnregisterOnBoneTransformsFinalizedDelegate(Bag);
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UEldekiEsya::KoluOku(const TCHAR* Yan, const TCHAR* YumrukHareketi)
{
	const USkeletalMesh* Model = Mesh->GetSkeletalMeshAsset();
	if (!Model) return;
	const FReferenceSkeleton& Iskelet = Model->GetRefSkeleton();
	auto Bul = [&Iskelet, Yan](const TCHAR* Ad) { return Iskelet.FindBoneIndex(FName(FString(Ad) + Yan)); };
	Kol.Ust = Bul(TEXT("upperarm"));
	Kol.Alt = Bul(TEXT("lowerarm"));
	Kol.El = Bul(TEXT("hand"));
	Kol.Isaret = Bul(TEXT("index_02"));
	const int32 Orta = Bul(TEXT("middle_01"));
	const int32 Bas = Bul(TEXT("thumb_02"));
	if (Kol.El == INDEX_NONE || Orta == INDEX_NONE || Bas == INDEX_NONE) return;

	auto Poz = [&Iskelet](int32 Kemik)
	{
		FTransform T = FTransform::Identity;
		for (int32 i = Kemik; i != INDEX_NONE; i = Iskelet.GetParentIndex(i)) T = T * Iskelet.GetRefBonePose()[i];
		return T;
	};
	const FTransform El = Poz(Kol.El);
	const FVector Parmak = Poz(Orta).GetLocation() - El.GetLocation();
	const FVector Basparmak = Poz(Bas).GetLocation() - El.GetLocation();
	Kol.ElDonusu = El.GetRotation();
	Kol.Yonler = FRotationMatrix::MakeFromXY(Parmak, Basparmak).ToQuat();
	// Duruş pozunda avuç yere bakar
	FVector AvucYonu = Kol.Yonler.GetAxisZ();
	if (AvucYonu.Z > 0.0) AvucYonu = -AvucYonu;
	Kol.Avuc = El.InverseTransformPositionNoScale(El.GetLocation() + Parmak * 0.85 + AvucYonu * 2.8);

	// Kapalı parmaklar hazır bir hareketten alınır
	AKitKarakter* Kisi = Cast<AKitKarakter>(GetOwner());
	const UAnimSequence* Yumruk = Kisi ? Kisi->Anim(YumrukHareketi) : nullptr;
	const USkeleton* Ortak = Model->GetSkeleton();
	for (int32 i = Kol.El + 1; Yumruk && Ortak && i < Iskelet.GetNum(); ++i)
	{
		if (!Iskelet.BoneIsChildOf(i, Kol.El)) continue;
		const int32 k = Ortak->GetReferenceSkeleton().FindBoneIndex(Iskelet.GetBoneName(i));
		if (k == INDEX_NONE) continue;
		FTransform T;
		Yumruk->GetBoneTransform(T, FSkeletonPoseBoneIndex(k), FAnimExtractContext(0.0), false);
		T.SetTranslation(Iskelet.GetRefBonePose()[i].GetTranslation());
		Kol.Parmaklar.Emplace(i, T);
	}
}

void UEldekiEsya::Goster(bool bGoster)
{
	if (bGorunur == bGoster) return;
	bGorunur = bGoster;
	Esya->SetVisibility(bGoster);
	if (Taneler) Taneler->SetVisibility(bGoster);
	Adim = -1.f;
	Ucu = FVector::ZeroVector;
	Ip.Reset();
}

void UEldekiEsya::HareketBitti()
{
	const UWorld* Dunya = GetWorld();
	if (!Dunya || !Mesh || !Esya) return;
	UAnimSingleNodeInstance* Oynatan = Mesh->GetSingleNodeInstance();
	const UAnimationAsset* Hareket = Oynatan ? Oynatan->GetCurrentAsset() : nullptr;
	const FString Ad = Hareket ? Hareket->GetName() : FString();
	Goster(ElBos(Ad));
	if (!bGorunur)
	{
		Pay = 0.f;
		return;
	}
	const double Simdi = Dunya->GetTimeSeconds();
	const float Sure = SonZaman < 0.0 ? 0.f : float(FMath::Clamp(Simdi - SonZaman, 0.0, 0.1));
	SonZaman = Simdi;

	// Az önce hesaplanan duruş yerinde düzeltilir: önceki karenin duruşu öbür tamponda sağlam kalır, hareket izi bozulmaz.
	// Parçalar da gövdenin bu tamponunu okur.
	TArray<FTransform>& Kemikler = const_cast<TArray<FTransform>&>(Mesh->GetComponentSpaceTransforms());
	if (!Kemikler.IsValidIndex(Kol.El)) return;

	const bool bYuruyor = Ad.EndsWith(TEXT("Walk_Loop")) || Ad.EndsWith(TEXT("Jog_Fwd_Loop"));
	if (bTespih)
	{
		Tespih(Kemikler, Sure, Ad.EndsWith(TEXT("Idle_Loop")));
		return;
	}
	const float Boy = FMath::Max(Oynatan->GetLength(), 0.1f);
	Degnek(Kemikler, Sure, bYuruyor, Oynatan->GetCurrentTime() / Boy, Boy / FMath::Max(Oynatan->GetPlayRate(), 0.1f));
}

FVector UEldekiEsya::Zemin(const FVector& Yer) const
{
	FHitResult Vurus;
	FCollisionQueryParams Sorgu(SCENE_QUERY_STAT(NewrozDegnek), false, GetOwner());
	if (GetWorld()->LineTraceSingleByChannel(Vurus, Yer + FVector(0, 0, 45), Yer - FVector(0, 0, 45), ECC_Visibility, Sorgu)) return Vurus.ImpactPoint;
	return Yer;
}

void UEldekiEsya::Degnek(TArray<FTransform>& Kemikler, float Sure, bool bYuruyor, float Evre, float Tur)
{
	using namespace EldekiIci;
	const FTransform& Yer = Mesh->GetComponentTransform();
	const FVector Sap = bBaston ? BastonSapi : DegnekSapi;
	const float Hiz = float(GetOwner()->GetVelocity().Size2D());

	// Ucun yerdeki yeri: durunca ayağın az önünde, yürürken bir sonraki adımın varacağı yerde
	const FVector Ev(bBaston ? -31.f : -37.f, bBaston ? 14.f : 22.f, 0.f);
	const FVector Hedef = Yer.TransformPosition(Ev + On * (bYuruyor ? FMath::Min(Hiz * 0.14f, 24.f) : 0.f));
	if (Ucu.IsZero() || FVector::DistSquared(Ucu, Hedef) > FMath::Square(150.0))
	{
		Ucu = Zemin(Hedef);
		Adim = -1.f;
	}
	const double Uzaklik = FVector::Dist2D(Ucu, Hedef);
	if (Adim < 0.f)
	{
		const bool bEvresi = bYuruyor && SonEvre < KalkisEvresi && Evre >= KalkisEvresi;
		if (bEvresi || Uzaklik > (bYuruyor ? 85.0 : 14.0))
		{
			Adim = 0.f;
			AdimBasi = Ucu;
		}
	}
	SonEvre = Evre;
	if (Adim >= 0.f)
	{
		Adim += Sure / (bYuruyor ? FMath::Max(Tur * (1.f - KalkisEvresi), 0.15f) : 0.4f);
		const FVector Varis = Zemin(Hedef);
		if (Adim >= 1.f)
		{
			Ucu = Varis;
			Adim = -1.f;
		}
		else
		{
			const float a = FMath::SmoothStep(0.f, 1.f, Adim);
			Ucu = FMath::Lerp(AdimBasi, Varis, a) + FVector(0, 0, 7.f * FMath::Sin(PI * Adim));
		}
	}

	// Değneğin boyu değişmez: el, uçtan kendi yerine uzanan doğrunun üstünde sapın olduğu yere gider
	const float Salinim = bYuruyor ? 9.f * FMath::Cos(2.f * PI * Evre) : 0.f;
	const FVector ElEvi(bBaston ? -29.f : -33.f, (bBaston ? 10.f : 17.f) + Salinim, Sap.Z);
	const FVector Uc = Yer.InverseTransformPosition(Ucu);
	// Bastonun kıvrımı geriye bakar
	const FVector ModelOnu = bBaston ? -On : On;
	const FQuat Yon = FRotationMatrix::MakeFromZY(ElEvi - Uc - ModelOnu * Sap.Y, ModelOnu).ToQuat();

	// Bastonu üstten, değneği yandan kavrar
	const FQuat Kavrayis = bBaston ? FRotationMatrix::MakeFromYX(-Yon.GetAxisY(), FVector(-1, 0, 0)).ToQuat() : FRotationMatrix::MakeFromYX(Yon.GetAxisZ(), FVector(0.25f, 1.f, 0.f)).ToQuat();
	const FQuat ElYonu = Kavrayis * Kol.Yonler.Inverse() * Kol.ElDonusu;
	FVector ElYeri = Uc + Yon.RotateVector(Sap) - ElYonu.RotateVector(Kol.Avuc);
	// Geride kalan değneğe kol yetişmezse el bırakmaz, değneğin ucu kalkar
	const FVector Omuz = Kemikler[Kol.Ust].GetLocation(), Dirsek = Kemikler[Kol.Alt].GetLocation();
	const double Yetisir = (FVector::Dist(Omuz, Dirsek) + FVector::Dist(Dirsek, Kemikler[Kol.El].GetLocation())) * 0.985;
	const FVector Kalkis = Omuz + (ElYeri - Omuz).GetClampedToMaxSize(Yetisir) - ElYeri;
	ElYeri += Kalkis;
	Esya->SetRelativeLocationAndRotation(Uc + Kalkis, Yon);
	Pay = FMath::FInterpConstantTo(Pay, 1.f, Sure, 4.f);
	KoluBuk(Kemikler, ElYeri, ElYonu, FVector(-30.f, -45.f, -25.f), Pay);
}

void UEldekiEsya::Tespih(TArray<FTransform>& Kemikler, float Sure, bool bDuruyor)
{
	using namespace EldekiIci;
	// Duran kişi elini beline kaldırıp tanelere bakar gibi tutar; yürürken, konuşurken kol hazır hareketindedir
	Pay = FMath::FInterpTo(Pay, bDuruyor ? 1.f : 0.f, Sure, 3.f);
	if (Pay > 0.01f)
	{
		const FQuat ElYonu = FRotationMatrix::MakeFromXY(FVector(-0.55f, 0.80f, 0.10f), FVector(0.10f, -0.10f, 1.f)).ToQuat() * Kol.Yonler.Inverse() * Kol.ElDonusu;
		KoluBuk(Kemikler, FVector(21.f, 17.f, 103.f), ElYonu, FVector(30.f, -40.f, -30.f), FMath::SmoothStep(0.f, 1.f, Pay));
	}
	for (const TPair<int32, FTransform>& P : Kol.Parmaklar) Kemikler[P.Key] = P.Value * Kemikler[Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetParentIndex(P.Key)];

	const FTransform& Yer = Mesh->GetComponentTransform();
	const FTransform El = Kemikler[Kol.El] * Yer;
	const FQuat Yonler = El.GetRotation() * Kol.ElDonusu.Inverse() * Kol.Yonler;
	// İp işaret parmağının üstünden iki yana iner
	const FVector Parmak = (Kemikler[Kol.Isaret] * Yer).GetLocation() + Yonler.GetAxisX() * 1.0;
	const FVector Yan = Yonler.GetAxisX() * 1.05;
	const FVector Ust = Parmak + FVector(0, 0, 1.2);
	if (Ip.Num() != Dugum + 1 || FVector::DistSquared(Ip[0], Ust) > FMath::Square(60.0))
	{
		Ip.SetNum(Dugum + 1);
		for (int32 i = 0; i < Dugum; ++i)
		{
			const int32 Derin = FMath::Min(i, Dugum - i);
			Ip[i] = Ust + Yan * (i == 0 ? 0.0 : i <= Dugum / 2 ? 1.0 : -1.0) - FVector(0, 0, Derin * Aralik);
		}
		Ip[Dugum] = Ip[Dugum / 2] - FVector(0, 0, ImameBoyu);
		EskiIp = Ip;
	}

	// Duran kişi taneleri birer birer çeker
	if (bDuruyor)
	{
		CekmeSuresi += Sure;
		if (CekmeSuresi > 1.5f) CekmeSuresi = 0.f;
		Cekilen = FMath::Fmod(Cekilen + Sure * (CekmeSuresi < 0.3f ? 1.f / 0.3f : 0.f), float(Dugum));
	}

	const int32 Imame = (Dugum / 2 + FMath::FloorToInt(Cekilen)) % Dugum;
	const int32 Kare = FMath::Clamp(FMath::CeilToInt(Sure / 0.012f), 1, 6);
	const double Dt = Sure / Kare;
	for (int32 k = 0; k < Kare && Dt > 0.0; ++k)
	{
		for (int32 i = 0; i <= Dugum; ++i)
		{
			const FVector Hiz = (Ip[i] - EskiIp[i]) * 0.97;
			EskiIp[i] = Ip[i];
			Ip[i] += Hiz.GetClampedToMaxSize(6.0) + FVector(0, 0, -981.0 * Dt * Dt);
		}
		for (int32 t = 0; t < 14; ++t)
		{
			Ip[0] = Ust;
			Ip[1] = Ust + Yan - FVector(0, 0, 0.5);
			Ip[Dugum - 1] = Ust - Yan - FVector(0, 0, 0.5);
			auto Bagla = [this](int32 a, int32 b, double Boy, bool bYalnizIt)
			{
				const FVector F = Ip[b] - Ip[a];
				const double D = FMath::Max(F.Size(), 0.001);
				if (bYalnizIt && D >= Boy) return;
				const FVector Duzelt = F * (0.5 * (D - Boy) / D);
				Ip[a] += Duzelt;
				Ip[b] -= Duzelt;
			};
			for (int32 i = 0; i < Dugum; ++i) Bagla(i, (i + 1) % Dugum, Aralik, false);
			// Karşılıklı taneler iç içe girmesin
			for (int32 i = 2; i < Dugum / 2; ++i) Bagla(i, Dugum - i, 1.12, true);
			Bagla(Imame, Dugum, ImameBoyu, false);
			// El hızla kalkınca ip uzamasın
			for (int32 i = 1; i < Dugum; ++i) Ip[i] = Ust + (Ip[i] - Ust).GetClampedToMaxSize((FMath::Min(i, Dugum - i) + 1) * Aralik);
			Ip[Dugum] = Ip[Imame] + (Ip[Dugum] - Ip[Imame]).GetClampedToMaxSize(ImameBoyu);
		}
	}

	TArray<FTransform> Yeni;
	Yeni.Reserve(TaneSayisi);
	auto IpteYer = [this](float s) { const int32 i = FMath::FloorToInt(s); return FMath::Lerp(Ip[i % Dugum], Ip[(i + 1) % Dugum], FMath::Frac(s)); };
	for (int32 i = 1; i <= TaneSayisi; ++i)
	{
		const float s = FMath::Fmod(Dugum / 2 + i + Cekilen, float(Dugum));
		const FVector Ipin = IpteYer(s + 0.3f) - IpteYer(s + float(Dugum) - 0.3f);
		Yeni.Emplace(FTransform(FQuat::FindBetweenVectors(FVector::UpVector, Ipin), IpteYer(s)).GetRelativeTransform(Yer));
	}
	Taneler->BatchUpdateInstancesTransforms(0, Yeni, false, true, true);
	const FVector Bas = IpteYer(FMath::Fmod(Dugum / 2 + Cekilen, float(Dugum)));
	Esya->SetRelativeTransform(FTransform(FQuat::FindBetweenVectors(FVector::UpVector, Bas - Ip[Dugum]), Bas).GetRelativeTransform(Yer));
}

void UEldekiEsya::KoluBuk(TArray<FTransform>& Kemikler, const FVector& ElYeri, const FQuat& ElYonu, const FVector& Dirsek, float Agirlik) const
{
	const FTransform EskiUst = Kemikler[Kol.Ust], EskiAlt = Kemikler[Kol.Alt], EskiEl = Kemikler[Kol.El];
	FTransform Ust = EskiUst, Alt = EskiAlt, El = EskiEl;
	const FVector Hedef = FMath::Lerp(EskiEl.GetLocation(), ElYeri, double(Agirlik));
	const FVector DirsekHedefi = FMath::Lerp(EskiAlt.GetLocation(), EskiUst.GetLocation() + Dirsek, double(Agirlik));
	AnimationCore::SolveTwoBoneIK(Ust, Alt, El, DirsekHedefi, Hedef, false, 1.0, 1.0);
	El.SetRotation(FQuat::Slerp(EskiEl.GetRotation(), ElYonu, Agirlik));

	// Kolun ve parmakların öbür kemikleri bağlı oldukları parçayla birlikte gider
	const FReferenceSkeleton& Iskelet = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FTransform UstFark = EskiUst.Inverse() * Ust, AltFark = EskiAlt.Inverse() * Alt, ElFark = EskiEl.Inverse() * El;
	for (int32 i = Kol.Ust; i < Kemikler.Num(); ++i)
	{
		if (i == Kol.El || Iskelet.BoneIsChildOf(i, Kol.El)) Kemikler[i] = Kemikler[i] * ElFark;
		else if (i == Kol.Alt || Iskelet.BoneIsChildOf(i, Kol.Alt)) Kemikler[i] = Kemikler[i] * AltFark;
		else if (i == Kol.Ust || Iskelet.BoneIsChildOf(i, Kol.Ust)) Kemikler[i] = Kemikler[i] * UstFark;
	}
	if (!bTespih)
	{
		for (const TPair<int32, FTransform>& P : Kol.Parmaklar) Kemikler[P.Key] = P.Value * Kemikler[Iskelet.GetParentIndex(P.Key)];
	}
}
