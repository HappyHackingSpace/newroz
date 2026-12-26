#include "HayvanGovdesi.h"

#include "Engine/SkeletalMesh.h"

namespace
{
	/** Yukarı aşağı eğim: artı değer hayvanın önünü kaldırır. */
	FQuat Egim(double Derece)
	{
		return FRotator(Derece, 0, 0).Quaternion();
	}

	/** İki kemikli bacağın eklemi: üstten ve bilekten ölçülen boylara uyan, X'te Yon tarafına bükülen nokta. */
	FVector Eklem(const FVector& Ust, const FVector& Bilek, double UstBoy, double AltBoy, double Yon)
	{
		const FVector Fark = Bilek - Ust;
		const double Uzaklik = FMath::Clamp(Fark.Size(), FMath::Abs(UstBoy - AltBoy) + 0.1, UstBoy + AltBoy - 0.01);
		const FVector Dogru = Fark.GetSafeNormal(UE_SMALL_NUMBER, -FVector::ZAxisVector);
		const double Boyunca = (UstBoy * UstBoy - AltBoy * AltBoy + Uzaklik * Uzaklik) / (2 * Uzaklik);
		const double Disa = FMath::Sqrt(FMath::Max(0.0, UstBoy * UstBoy - Boyunca * Boyunca));
		// Bacak öne uzanınca diz yukarı bakar
		FVector Yana = FVector(Yon, 0, 0.35);
		Yana = (Yana - Dogru * FVector::DotProduct(Yana, Dogru)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);
		return Ust + Dogru * Boyunca + Yana * Disa;
	}

	FQuat Cevrilen(const FVector& Eski, const FVector& Yeni)
	{
		return FQuat::FindBetweenVectors(Eski, Yeni);
	}
}

void FHayvanDurusu::Karistir(const FHayvanDurusu& Hedef, double Oran)
{
	Kalca = FMath::Lerp(Kalca, Hedef.Kalca, Oran);
	Omuz = FMath::Lerp(Omuz, Hedef.Omuz, Oran);
	Kambur = FMath::Lerp(Kambur, Hedef.Kambur, Oran);
	KalcaYatma = FMath::Lerp(KalcaYatma, Hedef.KalcaYatma, Oran);
	OmuzYatma = FMath::Lerp(OmuzYatma, Hedef.OmuzYatma, Oran);
	for (int32 I = 0; I < 4; ++I)
	{
		Ayak[I] = FMath::Lerp(Ayak[I], Hedef.Ayak[I], Oran);
		Kurek[I] = FMath::Lerp(Kurek[I], Hedef.Kurek[I], Oran);
		Bilek[I] = FMath::Lerp(Bilek[I], Hedef.Bilek[I], Oran);
		Toynak[I] = FMath::Lerp(Toynak[I], Hedef.Toynak[I], Oran);
	}
	bBacakAcili = Hedef.bBacakAcili;
	OnBilek = FMath::Lerp(OnBilek, Hedef.OnBilek, Oran);
	ArkaBilek = FMath::Lerp(ArkaBilek, Hedef.ArkaBilek, Oran);
	Bas = FMath::Lerp(Bas, Hedef.Bas, Oran);
	BasYana = FMath::Lerp(BasYana, Hedef.BasYana, Oran);
	BasEgim = FMath::Lerp(BasEgim, Hedef.BasEgim, Oran);
	KuyrukKalkik = FMath::Lerp(KuyrukKalkik, Hedef.KuyrukKalkik, Oran);
	KuyrukYana = FMath::Lerp(KuyrukYana, Hedef.KuyrukYana, Oran);
	Goz = FMath::Lerp(Goz, Hedef.Goz, Oran);
	for (int32 I = 0; I < 2; ++I)
	{
		Kulak[I] = FMath::Lerp(Kulak[I], Hedef.Kulak[I], Oran);
		KulakYana[I] = FMath::Lerp(KulakYana[I], Hedef.KulakYana[I], Oran);
	}
}

FVector FHayvanDurusu::Adim(const FVector& Duran, double Evre, double AdimBoyu, double Kaldirma, double YerdePay)
{
	Evre = FMath::Frac(Evre);
	if (Evre < YerdePay)
	{
		return Duran + FVector(AdimBoyu * (0.5 - Evre / YerdePay), 0, 0);
	}
	const double Havada = (Evre - YerdePay) / (1 - YerdePay);
	return Duran + FVector(AdimBoyu * (FMath::SmoothStep(0.0, 1.0, Havada) - 0.5), 0, Kaldirma * FMath::Sin(Havada * UE_DOUBLE_PI));
}

bool UHayvanGovdesi::Kur(EHayvanTuru Tur)
{
	const bool bKedi = Tur == EHayvanTuru::Kedi;
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, bKedi
		? TEXT("/Game/Hayvanlar/Kedi/kedi/SkeletalMeshes/kedi.kedi") : TEXT("/Game/Hayvanlar/Esek/esek/SkeletalMeshes/esek.esek"));
	if (!Model) return false;
	SetSkinnedAssetAndUpdate(Model);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCanEverAffectNavigation(false);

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

	Surulen.Init(false, Sayi);
	bool bTamam = true;
	const auto Kemik = [&](const TCHAR* Ad)
	{
		const int32 Sira = Iskelet.FindBoneIndex(Ad);
		bTamam &= Sira != INDEX_NONE;
		if (Sira != INDEX_NONE) Surulen[Sira] = true;
		return Sira;
	};
	const auto Bacaklar = [&](const TCHAR* const (&Adlar)[4][4])
	{
		for (int32 B = 0; B < 4; ++B) for (int32 K = 0; K < 4; ++K) Bacak[B].Kemik[K] = Kemik(Adlar[B][K]);
	};
	if (bKedi)
	{
		Govde[0] = Kemik(TEXT("Kalca")); Govde[1] = Kemik(TEXT("Bel")); Govde[2] = Kemik(TEXT("Gogus"));
		Boyun = { Kemik(TEXT("Boyun")) };
		Bas = Kemik(TEXT("Bas"));
		Kapak[0] = Kemik(TEXT("KapakSol")); Kapak[1] = Kemik(TEXT("KapakSag"));
		Bacaklar({
			{ TEXT("OnSolUst"), TEXT("OnSolAlt"), TEXT("OnSolBilek"), TEXT("OnSolPati") },
			{ TEXT("OnSagUst"), TEXT("OnSagAlt"), TEXT("OnSagBilek"), TEXT("OnSagPati") },
			{ TEXT("ArkaSolUst"), TEXT("ArkaSolAlt"), TEXT("ArkaSolBilek"), TEXT("ArkaSolPati") },
			{ TEXT("ArkaSagUst"), TEXT("ArkaSagAlt"), TEXT("ArkaSagBilek"), TEXT("ArkaSagPati") } });
		Kuyruk = { Kemik(TEXT("Kuyruk1")), Kemik(TEXT("Kuyruk2")), Kemik(TEXT("Kuyruk3")), Kemik(TEXT("Kuyruk4")), Kemik(TEXT("Kuyruk5")), Kemik(TEXT("Kuyruk6")) };
	}
	else
	{
		Govde[0] = Kemik(TEXT("Hips")); Govde[1] = Kemik(TEXT("Spine")); Govde[2] = Kemik(TEXT("Chest"));
		Boyun = { Kemik(TEXT("Neck1")), Kemik(TEXT("Neck2")), Kemik(TEXT("Neck3")) };
		Bas = Kemik(TEXT("Head"));
		Kapak[0] = Kemik(TEXT("KapakSol")); Kapak[1] = Kemik(TEXT("KapakSag"));
		KapakEkseni[0] = FVector(0.868, 0.403, -0.290).GetSafeNormal();
		KapakEkseni[1] = -FVector(0.868, -0.403, -0.290).GetSafeNormal();
		Kulak[0] = Kemik(TEXT("Ear_L")); Kulak[1] = Kemik(TEXT("Ear_R"));
		Bacaklar({
			{ TEXT("Front_Upper_L"), TEXT("Front_Lower_L"), TEXT("Front_Cannon_L"), TEXT("Front_Hoof_L") },
			{ TEXT("Front_Upper_R"), TEXT("Front_Lower_R"), TEXT("Front_Cannon_R"), TEXT("Front_Hoof_R") },
			{ TEXT("Hind_Upper_L"), TEXT("Hind_Lower_L"), TEXT("Hind_Cannon_L"), TEXT("Hind_Hoof_L") },
			{ TEXT("Hind_Upper_R"), TEXT("Hind_Lower_R"), TEXT("Hind_Cannon_R"), TEXT("Hind_Hoof_R") } });
		Kuyruk = { Kemik(TEXT("Tail1")), Kemik(TEXT("Tail2")), Kemik(TEXT("Tail3")), Kemik(TEXT("Tail4")), Kemik(TEXT("Tail5")) };
		// Yuların halkası burunluğun altında
		YularAsil = FVector(86.5, 0, 95.6);
	}
	if (!bTamam)
	{
		Asil.Reset();
		return false;
	}
	for (int32 I = Govde[0]; I != INDEX_NONE; I = Ebeveyn[I]) Surulen[I] = true;

	// Sıfır noktası ön ve arka ayakların tam ortası olsun
	double Orta = 0;
	for (const FBacak& B : Bacak) Orta += Asil[B.Kemik[3]].GetLocation().X / 4;
	for (FTransform& T : Asil) T.AddToTranslation(FVector(-Orta, 0, 0));
	YularAsil.X -= Orta;
	return true;
}

void UHayvanGovdesi::Cevir(int32 Kemik, const FQuat& YeniDonus)
{
	const int32 Ust = Ebeveyn[Kemik];
	Donus[Kemik] = YeniDonus;
	Yer[Kemik] = Yer[Ust] + Donus[Ust].RotateVector(Asil[Kemik].GetLocation() - Asil[Ust].GetLocation());
}

void UHayvanGovdesi::Durusla(const FHayvanDurusu& D)
{
	if (Asil.IsEmpty()) return;
	const auto AsilYer = [this](int32 Kemik) { return Asil[Kemik].GetLocation(); };
	const auto Orta = [&](int32 B) { return (AsilYer(Bacak[B].Kemik[0]) + AsilYer(Bacak[B + 1].Kemik[0])) / 2; };

	// Gövde: kalçadan omuza verilen yöne yatar, kamburu kalçayla göğse paylaşılır
	const FVector AsilKalca = Orta(2);
	const FQuat Yatis = Cevrilen(Orta(0) - AsilKalca, D.Omuz - D.Kalca);
	const int32 Kok = Ebeveyn[Govde[0]];
	for (int32 I = Kok; I != INDEX_NONE; I = Ebeveyn[I])
	{
		Donus[I] = FQuat::Identity;
		Yer[I] = AsilYer(I);
	}
	const FQuat KalcaYatisi = FRotator(0, 0, D.KalcaYatma).Quaternion(), OmuzYatisi = FRotator(0, 0, D.OmuzYatma).Quaternion();
	Donus[Govde[0]] = Yatis * Egim(D.Kambur) * KalcaYatisi;
	Yer[Govde[0]] = D.Kalca - Donus[Govde[0]].RotateVector(AsilKalca - AsilYer(Govde[0]));
	Cevir(Govde[1], Yatis * FQuat::Slerp(KalcaYatisi, OmuzYatisi, 0.5));
	Cevir(Govde[2], Yatis * Egim(-D.Kambur) * OmuzYatisi);

	// Boyun başın verilen yerine uzanır, yana bakışın yarısını üstlenir
	const FQuat BasDonusu = FRotator(D.BasEgim, D.BasYana, 0).Quaternion();
	Cevir(Boyun[0], Donus[Govde[2]]);
	const FQuat Uzanis = FRotator(0, D.BasYana * 0.5, 0).Quaternion() * Cevrilen(AsilYer(Bas) - AsilYer(Boyun[0]), D.Bas - Yer[Boyun[0]]);
	for (int32 I = 0; I < Boyun.Num(); ++I) Cevir(Boyun[I], FQuat::Slerp(Donus[Govde[2]], Uzanis, Boyun.Num() == 1 ? 1.0 : 0.6 + 0.4 * I / (Boyun.Num() - 1)));
	Cevir(Bas, BasDonusu);
	Yular = Yer[Bas] + BasDonusu.RotateVector(YularAsil - AsilYer(Bas));
	for (int32 I = 0; I < 2; ++I)
	{
		if (Kulak[I] != INDEX_NONE) Cevir(Kulak[I], BasDonusu * Egim(D.Kulak[I]) * FRotator(0, I == 0 ? -D.KulakYana[I] : D.KulakYana[I], 0).Quaternion());
		// Kedinin kapağı modelde kapalı durur, açılınca başın içine döner; eşeğinki açık durur, göz yuvarının üstünden iner
		if (Kapak[I] != INDEX_NONE) Cevir(Kapak[I], BasDonusu * (KapakEkseni[I].IsZero() ? Egim(105 * D.Goz) : FQuat(KapakEkseni[I], FMath::DegreesToRadians(46 * (1 - D.Goz)))));
	}

	for (int32 B = 0; B < 4; ++B)
	{
		const int32* K = Bacak[B].Kemik;
		const bool bOn = B < 2;
		Cevir(K[0], FQuat::Identity);
		Yer[K[0]].X += D.Kurek[B];
		// Havadaki ayak bilekten geriye kıvrılır
		const double Kalkik = FMath::Max(0.0, D.Ayak[B].Z) / AsilYer(K[2]).Z;
		FQuat Bilek = Egim(D.bBacakAcili ? D.Bilek[B] : (bOn ? D.OnBilek : D.ArkaBilek) - FMath::Min(70.0, 170 * Kalkik) * (bOn ? 1.0 : 0.55));
		const FVector AyakYeri = D.Ayak[B] + FVector(0, 0, AsilYer(K[3]).Z);
		const FVector UstKemik = AsilYer(K[1]) - AsilYer(K[0]), AltKemik = AsilYer(K[2]) - AsilYer(K[1]), BilekKemigi = AsilYer(K[2]) - AsilYer(K[3]);
		// Geride kalan ayağa bacak yetişmiyorsa topuk kalkar: bilek bacağın uzandığı yöne döner
		const FQuat Uzanan = Cevrilen(BilekKemigi, Yer[K[0]] - AyakYeri);
		const double Erisim = (UstKemik.Size() + AltKemik.Size()) * 0.985;
		for (int32 I = 0; I < 10 && FVector::Dist(AyakYeri + Bilek.RotateVector(BilekKemigi), Yer[K[0]]) > Erisim; ++I)
		{
			Bilek = FQuat::Slerp(Bilek, Uzanan, 1.0 / (10 - I));
		}
		const FVector BilekYeri = AyakYeri + Bilek.RotateVector(BilekKemigi);
		const FVector Diz = Eklem(Yer[K[0]], BilekYeri, UstKemik.Size(), AltKemik.Size(), bOn ? -1 : 1);
		Donus[K[0]] = Cevrilen(UstKemik, Diz - Yer[K[0]]);
		Cevir(K[1], Cevrilen(AltKemik, BilekYeri - Diz));
		Cevir(K[2], Bilek);
		// Yere serilen bilekte pati de biraz kalkar, yoksa deri birleşim yerinde boğulur
		Cevir(K[3], Egim(D.bBacakAcili ? D.Toynak[B] : (bOn ? D.OnBilek : D.ArkaBilek) * 0.35 - FMath::Min(40.0, 90 * Kalkik)));
	}

	// Kuyruk uca doğru kıvrılır, yere değince uzanır
	Cevir(Kuyruk[0], Donus[Govde[0]]);
	for (int32 I = 0; I + 1 < Kuyruk.Num(); ++I)
	{
		const double Oran = static_cast<double>(I) / (Kuyruk.Num() - 1);
		const double Kalkik = FMath::DegreesToRadians(D.KuyrukKalkik + 18 * FMath::Sin(Oran * UE_DOUBLE_PI));
		const double Yana = FMath::DegreesToRadians(D.KuyrukYana * (0.35 + Oran));
		const FVector Bogum = AsilYer(Kuyruk[I + 1]) - AsilYer(Kuyruk[I]);
		FVector Yon = FVector(-FMath::Cos(Kalkik) * FMath::Cos(Yana), FMath::Cos(Kalkik) * FMath::Sin(Yana), FMath::Sin(Kalkik)) * Bogum.Size();
		Yon.Z = FMath::Max(Yon.Z, 2.2 - Yer[Kuyruk[I]].Z);
		Cevir(Kuyruk[I], Cevrilen(Bogum, Yon));
		Cevir(Kuyruk[I + 1], Donus[Kuyruk[I]]);
	}

	TArray<FTransform, TInlineAllocator<48>> Yeni;
	Yeni.SetNum(Asil.Num());
	for (int32 I = 0; I < Asil.Num(); ++I)
	{
		const int32 Ust = Ebeveyn[I];
		// Duruşta adı geçmeyen kemik (çene gibi) üstündekiyle birlikte döner
		if (Ust != INDEX_NONE && !Surulen[I]) Cevir(I, Donus[Ust]);
		Yeni[I] = FTransform(Donus[I] * Asil[I].GetRotation(), Yer[I], Asil[I].GetScale3D());
		if (BoneSpaceTransforms.IsValidIndex(I)) BoneSpaceTransforms[I] = Ust == INDEX_NONE ? Yeni[I] : Yeni[I].GetRelativeTransform(Yeni[Ust]);
	}
	MarkRefreshTransformDirty();
}
