#include "Halay.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "BonePose.h"
#include "BosYer.h"
#include "Components/SkeletalMeshComponent.h"
#include "HalayRound.h"
#include "HalkKarakteri.h"
#include "KitKarakter.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "SahneParca.h"
#include "Senlik.h"
#include "TwoBoneIK.h"
#include "UObject/ConstructorHelpers.h"

namespace HalayIci
{
	constexpr double AdimBoyu = 30.0;
	/** Ayaklar gövdenin ortasından bu kadar yanda (cm). */
	constexpr double Durus = 11.0;
	constexpr double ElYuksekligi = 90.0;
	constexpr double EnGenis = 700.0;
	constexpr double SiraArasi = 170.0;
	constexpr int32 EnCokSira = 3;
	/** Yerinden bu kadar uzaklaşan (başka yere ışınlanan) halaydan çıkmıştır, geri çekilmez. */
	constexpr double Kopma = 220.0;
	/** Mendilin bir kenarı (cm). */
	constexpr double MendilBoyu = 32.0;

	// Her vuruşun sonunda ayakların yeri (adım). Sıra UHalayRound::StepAt ile aynı: sol, sağ, sol, vur, sağ, sol, sağ, vur
	constexpr double Yer[2][8] = { { -1, -1, -2, -2, -2, -1, -1, 0 }, { 0, -1, -1, -2, -1, -1, 0, 0 } };
	// Vuran ayak biraz önde basar, sonraki adımda geri gelir
	constexpr double On[2][8] = { { 0, 0, 0, 0, 0, 0, 0, 1 }, { 0, 0, 0, 1, 0, 0, 0, 0 } };

	double Yumusak(double X)
	{
		X = FMath::Clamp(X, 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}
}

HalayAdimi::FAdim HalayAdimi::Hesapla(double Vurus, double Cosku)
{
	using namespace HalayIci;
	const double Tam = FMath::FloorToDouble(Vurus);
	const double U = Vurus - Tam;
	const int32 Simdi = int32(((int64(Tam) % 8) + 8) % 8);
	const int32 Sonra = (Simdi + 1) % 8;
	const bool bVuruyor = Sonra % 4 == 3;
	// Ayak vuruşun ilk yarısında yerde bekler, sonra kalkıp tam vuruşta basar
	const double Giden = FMath::Clamp((U - 0.4) / 0.6, 0.0, 1.0);
	const double Canli = 0.75 + 0.6 * Cosku;

	FAdim A;
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bOynar = Yer[i][Simdi] != Yer[i][Sonra] || On[i][Simdi] != On[i][Sonra];
		A.Yana[i] = AdimBoyu * FMath::Lerp(Yer[i][Simdi], Yer[i][Sonra], Yumusak(Giden));
		A.One[i] = 13.0 * FMath::Lerp(On[i][Simdi], On[i][Sonra], Yumusak(Giden));
		if (bOynar) A.Kalk[i] = (bVuruyor ? 17.0 : 7.0) * Canli * FMath::Sin(UE_DOUBLE_PI * FMath::Pow(Giden, bVuruyor ? 1.5 : 1.0));
	}
	A.Govde = AdimBoyu * 0.5 * FMath::Lerp(Yer[0][Simdi] + Yer[1][Simdi], Yer[0][Sonra] + Yer[1][Sonra], Yumusak(U));
	// Basınca dizler yaylanır; vuruşta daha derin
	const double Yay = U * 5.0 * FMath::Exp(1.0 - U * 5.0) * (1.0 - Yumusak((U - 0.6) / 0.4));
	A.Cok = 1.5 + (Simdi % 4 == 3 ? 6.0 : 3.0) * Canli * Yay;
	A.Egil = (Simdi % 4 == 3 ? 7.0 : 2.0) * Canli * Yay;
	// Eller iki vuruşta bir öne gidip gelir
	A.Kol = -9.0 * Canli * FMath::Cos(UE_DOUBLE_PI * Vurus);
	return A;
}

// ---------------------------------------------------------------- duruş

struct FHalayProxy : public FAnimInstanceProxy
{
	FHalayPozu Poz;
	const UAnimSequence* Bekleme = nullptr;
	FName Adlar[14];
	FTransform Bilesen;
	double Sure = 0.0;

	explicit FHalayProxy(UAnimInstance* Anim) : FAnimInstanceProxy(Anim) {}

	virtual void PreUpdate(UAnimInstance* Anim, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Anim, DeltaSeconds);
		const UHalayAnim* Halay = CastChecked<UHalayAnim>(Anim);
		Poz = Halay->Poz;
		Bekleme = Halay->Bekleme;
		for (int32 i = 0; i < 14; ++i) Adlar[i] = Halay->Kemikler[i];
		Bilesen = Anim->GetSkelMeshComponent()->GetComponentTransform();
		Sure += DeltaSeconds;
	}

	virtual bool Evaluate(FPoseContext& Cikis) override
	{
		if (!Bekleme)
		{
			Cikis.ResetToRefPose();
			return true;
		}
		FAnimationPoseData Veri(Cikis);
		Bekleme->GetAnimationPose(Veri, FAnimExtractContext(FMath::Fmod(Sure, double(Bekleme->GetPlayLength()))));

		const FBoneContainer& Kemikler = Cikis.Pose.GetBoneContainer();
		const auto No = [this, &Kemikler](int32 Hangi)
		{
			const int32 i = Kemikler.GetPoseBoneIndexForBoneName(Adlar[Hangi]);
			return i == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Kemikler.MakeCompactPoseIndex(FMeshPoseBoneIndex(i));
		};
		const FCompactPoseBoneIndex Kalca = No(0), Bel = No(1);
		const FCompactPoseBoneIndex Bacak[2][3] = { { No(2), No(3), No(4) }, { No(5), No(6), No(7) } };
		const FCompactPoseBoneIndex Kol[2][3] = { { No(8), No(9), No(10) }, { No(11), No(12), No(13) } };
		if (Kalca.GetInt() == INDEX_NONE || Bel.GetInt() == INDEX_NONE) return true;
		for (int32 i = 0; i < 2; ++i) for (int32 k = 0; k < 3; ++k) if (Bacak[i][k].GetInt() == INDEX_NONE || Kol[i][k].GetInt() == INDEX_NONE) return true;

		// Modeller +Y'ye bakıyor, sağları -X
		const FVector On(0, 1, 0), Sag(-1, 0, 0), Ust(0, 0, 1);
		const double W = Poz.Agirlik;
		const HalayAdimi::FAdim A = HalayAdimi::Hesapla(Poz.Vurus, Poz.Cosku);

		FCSPose<FCompactPose> CS;
		CS.InitPose(Cikis.Pose);
		// Dik dursun: kalça, iki ayağın da yetiştiği en yüksek yerde; vuruşta oradan çöker
		double Bilek[2];
		double Boy = UE_DOUBLE_BIG_NUMBER;
		FVector Ayak[2];
		double Yay[2];
		{
			FCSPose<FCompactPose> Once;
			Once.InitPose(Cikis.Pose);
			const FVector K = Once.GetComponentSpaceTransform(Kalca).GetLocation();
			for (int32 i = 0; i < 2; ++i)
			{
				const FVector P[3] = { Once.GetComponentSpaceTransform(Bacak[i][0]).GetLocation(), Once.GetComponentSpaceTransform(Bacak[i][1]).GetLocation(), Once.GetComponentSpaceTransform(Bacak[i][2]).GetLocation() };
				Bilek[i] = P[2].Z;
				// Gövde halkayla dönerken basılı ayak yerinde kalsın diye yay üstünde
				Yay[i] = (A.Yana[i] - A.Govde + (i == 0 ? -1.0 : 1.0) * HalayIci::Durus) / Poz.Yaricap;
				const double Uzak = Poz.Yaricap - A.One[i];
				Ayak[i] = Sag * Uzak * FMath::Sin(Yay[i]) + On * (Poz.Yaricap - Uzak * FMath::Cos(Yay[i])) + Ust * (Bilek[i] + A.Kalk[i]);
				const double Uzunluk = (FVector::Dist(P[0], P[1]) + FVector::Dist(P[1], P[2])) * 0.985;
				const FVector Kok = P[0] + On * (A.One[0] + A.One[1]) * 0.35;
				Boy = FMath::Min(Boy, Bilek[i] + FMath::Sqrt(FMath::Max(1.0, Uzunluk * Uzunluk - FVector::DistSquared2D(Kok, Ayak[i]))) - (P[0].Z - K.Z));
			}
			Boy -= K.Z + A.Cok;
		}
		FTransform T = CS.GetComponentSpaceTransform(Kalca);
		T.AddToTranslation((Ust * Boy + On * (A.One[0] + A.One[1]) * 0.35) * W);
		CS.SetComponentSpaceTransform(Kalca, T);
		T = CS.GetComponentSpaceTransform(Bel);
		T.SetRotation(FQuat(Sag, FMath::DegreesToRadians(A.Egil * W)) * T.GetRotation());
		CS.SetComponentSpaceTransform(Bel, T);

		const auto Uzan = [&CS](const FCompactPoseBoneIndex (&K)[3], const FVector& Hedef, const FVector& Kirim, double Agirlik, const FQuat& Don)
		{
			if (Agirlik <= 0.001) return;
			FTransform Kok = CS.GetComponentSpaceTransform(K[0]), Orta = CS.GetComponentSpaceTransform(K[1]), Uc = CS.GetComponentSpaceTransform(K[2]);
			const FVector Var = FMath::Lerp(Uc.GetLocation(), Hedef, Agirlik);
			AnimationCore::SolveTwoBoneIK(Kok, Orta, Uc, (Kok.GetLocation() + Var) * 0.5 + Kirim, Var, false, 1.0, 1.0);
			Uc.SetRotation(Don * Uc.GetRotation());
			CS.SetComponentSpaceTransform(K[0], Kok);
			CS.SetComponentSpaceTransform(K[1], Orta);
			CS.SetComponentSpaceTransform(K[2], Uc);
		};
		for (int32 i = 0; i < 2; ++i)
		{
			const double Yan = i == 0 ? -1.0 : 1.0;
			// Kalkan ayağın burnu biraz aşağı bakar
			Uzan(Bacak[i], Ayak[i], On * 60.0 + Sag * Yan * 8.0, W, FQuat(Ust, -Yay[i] * W) * FQuat(Sag, FMath::DegreesToRadians(A.Kalk[i] * 1.6 * W)));
		}
		for (int32 i = 0; i < 2; ++i)
		{
			const double Yan = i == 0 ? -1.0 : 1.0;
			const FVector Kirim = On * -22.0 + Sag * Yan * 14.0 + Ust * -30.0;
			Uzan(Kol[i], Bilesen.InverseTransformPosition(Poz.El[i]), Kirim, Poz.ElAgirligi[i], FQuat::Identity);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CS, Cikis.Pose);
		return true;
	}
};

FName UHalayAnim::KemikAdi(const USkeletalMeshComponent& Govde, const TCHAR* Ad)
{
	const FString Ozetli = FString(Ad) + TEXT("_");
	for (int32 i = 0; i < Govde.GetNumBones(); ++i)
	{
		const FName K = Govde.GetBoneName(i);
		if (K == Ad || K.ToString().StartsWith(Ozetli)) return K;
	}
	return NAME_None;
}

void UHalayAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	static const TCHAR* const Adlar[] = {
		TEXT("pelvis"), TEXT("spine_01"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"),
		TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"),
	};
	static_assert(UE_ARRAY_COUNT(Adlar) == UE_ARRAY_COUNT(Kemikler));
	for (int32 i = 0; i < UE_ARRAY_COUNT(Adlar); ++i) Kemikler[i] = KemikAdi(*GetSkelMeshComponent(), Adlar[i]);
}

FAnimInstanceProxy* UHalayAnim::CreateAnimInstanceProxy() { return new FHalayProxy(this); }
void UHalayAnim::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete static_cast<FHalayProxy*>(Proxy); }

// ---------------------------------------------------------------- mendil

AHalayMendili::AHalayMendili()
{
	PrimaryActorTick.bCanEverTick = true;
	// El yerini bulduktan sonra
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Bez = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Bez"));
	Bez->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bez->bAffectDistanceFieldLighting = false;
	SetRootComponent(Bez);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> B(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));
	Boya = B.Object;
}

void AHalayMendili::BeginPlay()
{
	Super::BeginPlay();
	const AKitKarakter* Kim = Cast<AKitKarakter>(GetOwner());
	if (!Kim)
	{
		Destroy();
		return;
	}
	Kol = UHalayAnim::KemikAdi(*Kim->GetMesh(), TEXT("lowerarm_r"));
	El = UHalayAnim::KemikAdi(*Kim->GetMesh(), TEXT("hand_r"));
	Sar(Tutulan());
	Ciz(true);
	Bez->SetMaterial(0, SahneParca::Boyali(this, Boya, FLinearColor(0.55f, 0.02f, 0.03f)));
}

FVector AHalayMendili::Tutulan() const
{
	const USkeletalMeshComponent& Govde = *CastChecked<AKitKarakter>(GetOwner())->GetMesh();
	const FVector Bilek = Govde.GetSocketLocation(El);
	return Bilek + (Bilek - Govde.GetSocketLocation(Kol)).GetSafeNormal() * 6.5;
}

void AHalayMendili::Sar(const FVector& Uc)
{
	Dugum.SetNum(En * En);
	for (int32 i = 0; i < En; ++i)
	{
		// Bir köşesinden tutulur, kalanı aşağı sarkar
		for (int32 j = 0; j < En; ++j) Dugum[i * En + j] = Uc + FVector((i - j) * 0.45, (i * j % 3) * 0.4, -(i + j) * 0.68) * HalayIci::MendilBoyu / (En - 1);
	}
	Onceki = Dugum;
}

void AHalayMendili::Adim(const FVector& Uc, double Dt)
{
	const double Aralik = HalayIci::MendilBoyu / (En - 1);
	for (int32 i = 0; i < Dugum.Num(); ++i)
	{
		// Hafif bez: havada yavaş düşer
		const FVector Hiz = (Dugum[i] - Onceki[i]) * 0.975;
		Onceki[i] = Dugum[i];
		Dugum[i] += Hiz + FVector(0, 0, -700.0 * Dt * Dt);
	}
	const auto Bagla = [this](int32 A, int32 B, double Boy, double Guc)
	{
		const FVector Fark = Dugum[B] - Dugum[A];
		const double Uzunluk = Fark.Size();
		if (Uzunluk < UE_KINDA_SMALL_NUMBER) return;
		const FVector Pay = Fark * (Guc * 0.5 * (Uzunluk - Boy) / Uzunluk);
		Dugum[A] += Pay;
		Dugum[B] -= Pay;
	};
	for (int32 Tekrar = 0; Tekrar < 8; ++Tekrar)
	{
		for (int32 i = 0; i < En; ++i)
		{
			for (int32 j = 0; j < En; ++j)
			{
				const int32 N = i * En + j;
				if (j + 1 < En) Bagla(N, N + 1, Aralik, 1.0);
				if (i + 1 < En) Bagla(N, N + En, Aralik, 1.0);
				if (i + 1 < En && j + 1 < En)
				{
					Bagla(N, N + En + 1, Aralik * UE_DOUBLE_SQRT_2, 0.25);
					Bagla(N + 1, N + En, Aralik * UE_DOUBLE_SQRT_2, 0.25);
				}
				// Top gibi buruşmasın
				if (j + 2 < En) Bagla(N, N + 2, Aralik * 2.0, 0.08);
				if (i + 2 < En) Bagla(N, N + 2 * En, Aralik * 2.0, 0.08);
			}
		}
		Dugum[0] = Uc;
	}
}

void AHalayMendili::Ciz(bool bIlk)
{
	// Boya tek yüzlü, arka yüz ayrıca çizilir
	const int32 Tek = En * En;
	const FVector Kok = Dugum[0];
	TArray<FVector> Koseler, Normaller;
	Koseler.SetNumUninitialized(Tek * 2);
	Normaller.SetNumUninitialized(Tek * 2);
	for (int32 i = 0; i < En; ++i)
	{
		for (int32 j = 0; j < En; ++j)
		{
			const int32 N = i * En + j;
			const FVector Boyuna = Dugum[FMath::Min(i + 1, En - 1) * En + j] - Dugum[FMath::Max(i - 1, 0) * En + j];
			const FVector Enine = Dugum[i * En + FMath::Min(j + 1, En - 1)] - Dugum[i * En + FMath::Max(j - 1, 0)];
			Koseler[N] = Koseler[Tek + N] = Dugum[N] - Kok;
			Normaller[N] = FVector::CrossProduct(Boyuna, Enine).GetSafeNormal();
			Normaller[Tek + N] = -Normaller[N];
		}
	}
	SetActorLocation(Kok);
	if (!bIlk)
	{
		Bez->UpdateMeshSection(0, Koseler, Normaller, {}, TArray<FColor>(), {});
		return;
	}
	TArray<int32> Ucgenler;
	for (int32 i = 0; i + 1 < En; ++i)
	{
		for (int32 j = 0; j + 1 < En; ++j)
		{
			const int32 A = i * En + j, B = A + 1, C = A + En, D = C + 1;
			Ucgenler.Append({ A, B, C, B, D, C });
			Ucgenler.Append({ Tek + A, Tek + C, Tek + B, Tek + B, Tek + C, Tek + D });
		}
	}
	Bez->CreateMeshSection(0, Koseler, Ucgenler, Normaller, {}, TArray<FColor>(), {}, false);
}

void AHalayMendili::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AKitKarakter* Kim = Cast<AKitKarakter>(GetOwner());
	if (!Kim || !UHalayHalkasi::Basta(*Kim))
	{
		Destroy();
		return;
	}
	const FVector Uc = Tutulan();
	const FVector Eski = Dugum[0];
	if (FVector::DistSquared(Uc, Eski) > FMath::Square(80.0)) Sar(Uc);
	else
	{
		constexpr double Dilim = 1.0 / 90.0;
		Artan = FMath::Min(Artan + DeltaSeconds, 6.0 * Dilim);
		const int32 Kac = FMath::FloorToInt32(Artan / Dilim);
		Artan -= Kac * Dilim;
		for (int32 i = 1; i <= Kac; ++i) Adim(FMath::Lerp(Eski, Uc, double(i) / Kac), Dilim);
		// Bu karede hesap yoksa bez elle birlikte gelsin, yumruktan kopmasın
		if (Kac == 0)
		{
			for (FVector& P : Dugum) P += Uc - Eski;
			for (FVector& P : Onceki) P += Uc - Eski;
		}
	}
	Ciz(false);
}

// ---------------------------------------------------------------- halka

bool UHalayHalkasi::Basta(const AKitKarakter& Kim)
{
	const UHalayAnim* Anim = Kim.HalayCekiyor() ? Cast<UHalayAnim>(Kim.GetMesh()->GetAnimInstance()) : nullptr;
	return Anim && Anim->Poz.bBasta;
}

bool UHalayHalkasi::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

bool UHalayHalkasi::Bul(const AKitKarakter& Kim, int32& H, int32& S, int32& K) const
{
	for (H = 0; H < Halkalar.Num(); ++H)
	{
		for (S = 0; S < Halkalar[H].Siralar.Num(); ++S)
		{
			K = Halkalar[H].Siralar[S].Kisiler.IndexOfByPredicate([&Kim](const FKisi& Biri) { return Biri.Kim == &Kim; });
			if (K != INDEX_NONE) return true;
		}
	}
	return false;
}

void UHalayHalkasi::Kur(const AActor& Anahtar, const FVector& Orta, int32 Kisi, double EnAzYaricap, double OrtaAcisi)
{
	// Dağılan halkalar kalmasın
	Halkalar.RemoveAll([](FHalka& H)
	{
		int32 Kalan = 0;
		for (FSira& S : H.Siralar)
		{
			S.Kisiler.RemoveAll([](const FKisi& K) { return !K.Kim.IsValid(); });
			Kalan += S.Kisiler.Num();
		}
		return Kalan == 0;
	});
	if (Halkalar.ContainsByPredicate([&Anahtar](const FHalka& H) { return H.Anahtar == &Anahtar; })) return;
	FHalka& H = Halkalar.AddDefaulted_GetRef();
	H.Anahtar = &Anahtar;
	H.Orta = Orta;
	// Halka tam kapanmaz, halay başının önü açık kalır
	const double Yaricap = FMath::Clamp(Kisi * HalayAdimi::Aralik / (UE_DOUBLE_TWO_PI * 0.85), EnAzYaricap, FMath::Max(EnAzYaricap, HalayIci::EnGenis));
	for (int32 i = 0; i < HalayIci::EnCokSira; ++i)
	{
		FSira& S = H.Siralar.AddDefaulted_GetRef();
		S.Yaricap = Yaricap + i * HalayIci::SiraArasi;
		S.BasAcisi = FMath::DegreesToRadians(OrtaAcisi) - 0.5 * FMath::Max(0, Kisi - 1) * HalayAdimi::Aralik / S.Yaricap;
	}
}

bool UHalayHalkasi::YerUygun(const FHalka& H, FSira& S, int32 No) const
{
	if (const bool* Bilinen = S.Uygun.Find(No)) return *Bilinen;
	// Oyun boyunca gidip geldiği iki uç da boş ve halkanın hizasında olmalı
	bool bUygun = true;
	for (const double Kayma : { 0.0, 2.0 * HalayIci::AdimBoyu })
	{
		const TOptional<FVector> Z = BosYer::Zemin(*GetWorld(), Nokta(H, S, Aci(S, No) + Kayma / S.Yaricap), 34.f);
		bUygun = bUygun && Z && FMath::Abs(Z->Z - H.Orta.Z) < 120.0;
	}
	S.Uygun.Add(No, bUygun);
	return bUygun;
}

bool UHalayHalkasi::Gir(AKitKarakter& Kim, const AActor& Anahtar, bool bBasa)
{
	int32 h, s, k;
	if (Bul(Kim, h, s, k))
	{
		if (Halkalar[h].Anahtar == &Anahtar) return true;
		Halkalar[h].Siralar[s].Kisiler.RemoveAt(k);
	}
	FHalka* H = Halkalar.FindByPredicate([&Anahtar](const FHalka& Biri) { return Biri.Anahtar == &Anahtar; });
	if (!H) return false;
	for (FSira& S : H->Siralar)
	{
		S.Kisiler.RemoveAll([](const FKisi& Biri) { return !Biri.Kim.IsValid(); });
		int32 Ilk = 0, Son = -1;
		for (const FKisi& Biri : S.Kisiler)
		{
			Ilk = FMath::Min(Ilk, Biri.No);
			Son = FMath::Max(Son, Biri.No);
		}
		const int32 Sigar = FMath::FloorToInt32(UE_DOUBLE_TWO_PI * S.Yaricap / HalayAdimi::Aralik) - 2;
		TOptional<int32> Secilen;
		if (bBasa)
		{
			const int32 Bas = S.Kisiler.IsEmpty() ? 0 : Algo::MinElementBy(S.Kisiler, &FKisi::No)->No - 1;
			for (int32 No = Bas; No > Son - Sigar && !Secilen; --No) if (YerUygun(*H, S, No)) Secilen = No;
		}
		// Son yer Kawa'ya kalsın, sonradan gelse de ilk sıranın başına geçebilsin
		for (int32 No = Ilk; No < Ilk + Sigar - 1 && !Secilen; ++No)
		{
			if (!S.Kisiler.ContainsByPredicate([No](const FKisi& Biri) { return Biri.No == No; }) && YerUygun(*H, S, No)) Secilen = No;
		}
		if (!Secilen) continue;
		FKisi& Yeni = S.Kisiler.AddDefaulted_GetRef();
		Yeni.Kim = &Kim;
		Yeni.No = *Secilen;
		return true;
	}
	return false;
}

void UHalayHalkasi::Cik(const AKitKarakter& Kim)
{
	int32 H, S, K;
	if (!Bul(Kim, H, S, K)) return;
	if (Halkalar[H].Anahtar != &Kim)
	{
		Halkalar[H].Siralar[S].Kisiler.RemoveAt(K);
		return;
	}
	const FHalka Dagilan = MoveTemp(Halkalar[H]);
	Halkalar.RemoveAt(H);
	for (const FSira& Sira : Dagilan.Siralar)
	{
		for (const FKisi& Biri : Sira.Kisiler)
		{
			if (AHalkKarakteri* Kisi = Cast<AHalkKarakteri>(Biri.Kim.Get())) Kisi->HalayaKatil(false, nullptr);
		}
	}
}

const AActor* UHalayHalkasi::Merkezi(const AKitKarakter& Kim) const
{
	int32 H, S, K;
	return Bul(Kim, H, S, K) ? Halkalar[H].Anahtar.Get() : nullptr;
}

TOptional<FVector> UHalayHalkasi::Yer(const AKitKarakter& Kim) const
{
	int32 H, S, K;
	if (!Bul(Kim, H, S, K)) return {};
	const FSira& Sira = Halkalar[H].Siralar[S];
	return Nokta(Halkalar[H], Sira, Aci(Sira, Sira.Kisiler[K].No));
}

FVector UHalayHalkasi::Yol(const AKitKarakter& Kim) const
{
	const FVector Burasi = Kim.GetActorLocation();
	int32 H, S, K;
	if (!Bul(Kim, H, S, K)) return Burasi;
	const FHalka& Halka = Halkalar[H];
	const FSira& Sira = Halka.Siralar[S];
	const double Hedef = Aci(Sira, Sira.Kisiler[K].No);
	const FVector Fark = Burasi - Halka.Orta;
	const double Simdi = FMath::Atan2(Fark.Y, Fark.X);
	const double Kalan = FMath::FindDeltaAngleRadians(Simdi, Hedef);
	if (FMath::Abs(Kalan) < 0.45) return Nokta(Halka, Sira, Hedef);
	const double Gidilen = Simdi + FMath::Sign(Kalan) * 0.4;
	return Halka.Orta + FVector(FMath::Cos(Gidilen), FMath::Sin(Gidilen), 0.0) * FMath::Max(Fark.Size2D(), Sira.Yaricap + 100.0);
}

void UHalayHalkasi::Siklastir(FHalka& H, float DeltaSeconds) const
{
	for (FSira& S : H.Siralar)
	{
		S.Kisiler.RemoveAll([](const FKisi& K) { return !K.Kim.IsValid(); });
		if (S.Kisiler.IsEmpty()) continue;
		const int32 Bas = Algo::MinElementBy(S.Kisiler, &FKisi::No)->No;
		for (FKisi& K : S.Kisiler)
		{
			const int32 Yan = K.No - 1;
			if (Yan > Bas && !S.Kisiler.ContainsByPredicate([Yan](const FKisi& Biri) { return Biri.No == Yan; }) && YerUygun(H, S, Yan)) K.No = Yan;
			K.Kayan = K.bVardi ? FMath::FInterpConstantTo(K.Kayan, double(K.No), double(DeltaSeconds), 0.7) : K.No;
		}
	}
}

void UHalayHalkasi::Ilerlet(FHalka& H, float DeltaSeconds)
{
	if (H.Kare == GFrameCounter) return;
	H.Kare = GFrameCounter;
	Siklastir(H, DeltaSeconds);
	H.Vurus += DeltaSeconds / UHalayRound::Beat;
	const UHalayRound* Oyun = GetWorld()->GetSubsystem<UHalayRound>();
	const USenlik* Senlik = GetWorld()->GetSubsystem<USenlik>();
	TOptional<double> Davul = Oyun ? Oyun->BeatsAt(H.Anahtar.Get()) : TOptional<double>();
	const bool bOyunda = Davul.IsSet();
	if (!Davul && Senlik) Davul = Senlik->DavulVurusu(H.Anahtar.Get());
	H.Cosku = FMath::FInterpTo(H.Cosku, bOyunda ? Oyun->Joy() : 0.35f, DeltaSeconds, 2.f);
	// Küçük fark adımı biraz hızlandırıp yavaşlatarak kapanır; davul bambaşka yerdeyse herkes bir an durup onunla yeniden başlar
	const double Kare = DeltaSeconds / UHalayRound::Beat;
	const double Fark = Davul ? FMath::Fmod(*Davul - H.Vurus + 804.0, 8.0) - 4.0 : 0.0;
	const bool bKaymis = FMath::Abs(Fark) > 1.0;
	H.Agirlik = FMath::Clamp(H.Agirlik + (bKaymis ? -4.f : 2.5f) * DeltaSeconds, 0.f, 1.f);
	if (!bKaymis) H.Vurus += FMath::Clamp(Fark, -0.5 * Kare, 0.5 * Kare);
	else if (H.Agirlik <= 0.f) H.Vurus = *Davul;
}

void UHalayHalkasi::Oynat(AKitKarakter& Kim, float DeltaSeconds)
{
	UHalayAnim* Anim = Cast<UHalayAnim>(Kim.GetMesh()->GetAnimInstance());
	if (!Anim) return;
	FHalayPozu& Poz = Anim->Poz;
	int32 h, s, k;
	if (!Bul(Kim, h, s, k))
	{
		// Tek başına: olduğu yerin çevresinde
		if (!Anim->Baslangic) Anim->Baslangic = Kim.GetActorLocation();
		if (FVector::Dist2D(*Anim->Baslangic, Kim.GetActorLocation()) > HalayIci::Kopma)
		{
			Kim.HalayiBirak();
			return;
		}
		Poz.Vurus += DeltaSeconds / UHalayRound::Beat;
		Poz.Yaricap = 1e5;
		Poz.Agirlik = FMath::Min(1.f, Poz.Agirlik + 2.5f * DeltaSeconds);
		Poz.ElAgirligi[0] = Poz.ElAgirligi[1] = 0.f;
		Poz.bBasta = false;
		FVector Yeni = *Anim->Baslangic + Kim.GetActorRightVector() * HalayAdimi::Hesapla(Poz.Vurus, Poz.Cosku).Govde * Poz.Agirlik;
		Yeni.Z = Kim.GetActorLocation().Z;
		Kim.SetActorLocation(Yeni, true);
		return;
	}
	FHalka& H = Halkalar[h];
	Ilerlet(H, DeltaSeconds);
	FSira& S = H.Siralar[s];
	FKisi& Ben = S.Kisiler[k];
	if (!Ben.bVardi) Ben.Kayan = Ben.No;
	Ben.bVardi = true;
	Ben.Agirlik = FMath::Min(1.f, Ben.Agirlik + 2.5f * DeltaSeconds);
	Ben.Gecis = FMath::Min(1.f, Ben.Gecis + 2.f * DeltaSeconds);

	const HalayAdimi::FAdim A = HalayAdimi::Hesapla(H.Vurus, H.Cosku);
	const auto Durdugu = [&](const FKisi& Biri)
	{
		FVector P = Nokta(H, S, Aci(S, Biri.Kayan) - A.Govde * H.Agirlik * Biri.Agirlik / S.Yaricap);
		P.Z = Biri.Kim->GetActorLocation().Z - Biri.Kim->GetDefaultHalfHeight();
		return P;
	};
	const FVector P = Durdugu(Ben);
	const FVector Ice = (H.Orta - P).GetSafeNormal2D();
	const FVector Hedef(P.X, P.Y, Kim.GetActorLocation().Z);
	if (FVector::Dist2D(Hedef, Kim.GetActorLocation()) > HalayIci::Kopma)
	{
		Kim.HalayiBirak();
		return;
	}
	const double Gecis = Ben.Gecis >= 1.f ? 1.0 : FMath::Clamp(double(DeltaSeconds) * 2.0 / FMath::Max(0.02, 1.0 - Ben.Gecis), 0.0, 1.0);
	Kim.SetActorLocationAndRotation(FMath::Lerp(Kim.GetActorLocation(), Hedef, Gecis), FQuat::Slerp(Kim.GetActorQuat(), Ice.ToOrientationQuat(), Gecis));

	Poz.Vurus = H.Vurus;
	Poz.Cosku = H.Cosku;
	Poz.Agirlik = H.Agirlik * Ben.Agirlik;
	Poz.Yaricap = S.Yaricap;
	const FVector Sag = FVector::CrossProduct(FVector::UpVector, Ice);
	const FKisi* Yanimda[2] = { nullptr, nullptr };
	bool bBas = true;
	for (const FKisi& Biri : S.Kisiler)
	{
		if (!Biri.Kim.IsValid() || !Biri.bVardi) continue;
		const bool bYetisir = FMath::Abs(Biri.Kayan - Ben.Kayan) < 1.3;
		if (bYetisir && Biri.No == Ben.No + 1) Yanimda[0] = &Biri;
		if (bYetisir && Biri.No == Ben.No - 1) Yanimda[1] = &Biri;
		bBas = bBas && Biri.No >= Ben.No;
	}
	Poz.bBasta = bBas;
	if (Poz.bBasta && !Ben.Mendil.IsValid())
	{
		FActorSpawnParameters Nasil;
		Nasil.Owner = &Kim;
		Nasil.ObjectFlags |= RF_Transient;
		Ben.Mendil = GetWorld()->SpawnActor<AHalayMendili>(Kim.GetActorLocation(), FRotator::ZeroRotator, Nasil);
	}
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bMendil = i == 1 && Poz.bBasta;
		Ben.El[i] = FMath::Clamp(Ben.El[i] + (Yanimda[i] || bMendil ? 3.f : -3.f) * DeltaSeconds, 0.f, 1.f);
		Poz.ElAgirligi[i] = Ben.El[i];
		if (Yanimda[i])
		{
			const FVector Q = Durdugu(*Yanimda[i]);
			const FVector Orta = (P + Q) * 0.5;
			Poz.El[i] = Orta + (H.Orta - Orta).GetSafeNormal2D() * (10.0 + A.Kol) + FVector(0, 0, HalayIci::ElYuksekligi + FMath::Abs(A.Kol) * 0.4) + (P - Q).GetSafeNormal() * 4.5;
		}
		else if (bMendil)
		{
			// Halay başının boştaki eli havada döner
			const double Don = UE_DOUBLE_PI * H.Vurus;
			Poz.El[i] = P + Sag * (47.0 + 7.0 * FMath::Cos(Don)) + Ice * (16.0 + 7.0 * FMath::Sin(Don)) + FVector(0, 0, 166.0 + 4.0 * FMath::Sin(2.0 * Don));
		}
	}
}
