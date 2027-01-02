#include "ZincirGovde.h"

#include "Engine/SkeletalMesh.h"

bool UZincirGovdesi::Kur(const TCHAR* Yol)
{
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, Yol);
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
	Zincir.Reset();
	for (int32 I = 0;; ++I)
	{
		const int32 Kemik = Iskelet.FindBoneIndex(*FString::Printf(TEXT("k%02d"), I));
		if (Kemik == INDEX_NONE) break;
		Zincir.Add(Kemik);
	}
	Cene = Iskelet.FindBoneIndex(TEXT("cene"));
	return Zincir.Num() > 1;
}

TArray<FVector> UZincirGovdesi::Egri(TConstArrayView<FVector> Noktalar, int32 AraSayisi)
{
	TArray<FVector> Sonuc;
	const int32 Son = Noktalar.Num() - 1;
	if (Son < 1) return Sonuc;
	Sonuc.Reserve(Son * AraSayisi + 1);
	for (int32 I = 0; I < Son; ++I)
	{
		const FVector& B = Noktalar[I];
		const FVector& C = Noktalar[I + 1];
		const FVector A = I > 0 ? Noktalar[I - 1] : 2.0 * B - C;
		const FVector D = I + 2 <= Son ? Noktalar[I + 2] : 2.0 * C - B;
		for (int32 K = 0; K < AraSayisi; ++K)
		{
			Sonuc.Add(FMath::CubicInterp(B, (C - A) * 0.5, C, (D - B) * 0.5, double(K) / AraSayisi));
		}
	}
	Sonuc.Add(Noktalar[Son]);
	return Sonuc;
}

void UZincirGovdesi::Diz(TConstArrayView<FVector> Cizgi, const FVector& Yukari, float Agiz)
{
	const int32 Sayi = Zincir.Num();
	if (Sayi < 2 || Cizgi.Num() < 2 || BoneSpaceTransforms.Num() != Asil.Num()) return;

	TArray<double, TInlineAllocator<256>> Boy;
	Boy.Add(0.0);
	for (int32 I = 1; I < Cizgi.Num(); ++I) Boy.Add(Boy.Last() + FVector::Dist(Cizgi[I - 1], Cizgi[I]));

	// Kemikler çizgiye eşit aralıkla oturur
	TArray<FVector, TInlineAllocator<64>> Yer;
	int32 Dilim = 0;
	for (int32 I = 0; I < Sayi; ++I)
	{
		const double Uzak = Boy.Last() * I / (Sayi - 1);
		while (Dilim < Cizgi.Num() - 2 && Boy[Dilim + 1] < Uzak) ++Dilim;
		const double Pay = (Uzak - Boy[Dilim]) / FMath::Max(Boy[Dilim + 1] - Boy[Dilim], UE_DOUBLE_SMALL_NUMBER);
		Yer.Add(FMath::Lerp(Cizgi[Dilim], Cizgi[Dilim + 1], FMath::Clamp(Pay, 0.0, 1.0)));
	}

	// Sırt yönü uçtan köke taşınır; böylece gövde kendi çevresinde burulmaz
	TArray<FQuat, TInlineAllocator<64>> Donus;
	Donus.SetNum(Sayi);
	FVector Ust = Yukari;
	for (int32 I = Sayi - 1; I >= 0; --I)
	{
		const FVector Yon = (Yer[FMath::Min(I + 1, Sayi - 1)] - Yer[FMath::Max(I - 1, 0)]).GetSafeNormal(UE_SMALL_NUMBER, FVector::YAxisVector);
		Ust = (Ust - Yon * (Ust | Yon)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);
		// Model Y boyunca uzanır, sırtı Z'ye bakar
		Donus[I] = FRotationMatrix::MakeFromYZ(Yon, Ust).ToQuat();
	}

	TArray<FTransform, TInlineAllocator<64>> Yeni;
	Yeni.SetNum(Asil.Num());
	for (int32 I = 0; I < Asil.Num(); ++I)
	{
		const int32 Sira = Zincir.IndexOfByKey(I);
		if (Sira != INDEX_NONE)
		{
			Yeni[I] = FTransform(Donus[Sira] * Asil[I].GetRotation(), Yer[Sira], Asil[I].GetScale3D());
		}
		else if (Ebeveyn[I] == INDEX_NONE)
		{
			Yeni[I] = Asil[I];
		}
		else
		{
			Yeni[I] = Asil[I].GetRelativeTransform(Asil[Ebeveyn[I]]) * Yeni[Ebeveyn[I]];
			if (I == Cene) Yeni[I].SetRotation(Yeni[Ebeveyn[I]].GetRotation() * Asil[Ebeveyn[I]].GetRotation().Inverse() * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-Agiz)) * Asil[I].GetRotation());
		}
		BoneSpaceTransforms[I] = Ebeveyn[I] == INDEX_NONE ? Yeni[I] : Yeni[I].GetRelativeTransform(Yeni[Ebeveyn[I]]);
	}
	MarkRefreshTransformDirty();
}
