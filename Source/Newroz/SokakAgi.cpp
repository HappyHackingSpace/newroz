#include "SokakAgi.h"

#include "Algo/Reverse.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EsekliSatici.h"
#include "EtkilesimliNesneler.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"

bool FSokakAgi::Gecici(const AActor* Sey)
{
	return Sey && (Sey->IsA<APawn>() || Sey->IsA<AEsekliSatici>() || Sey->IsA<AHanKapisi>());
}

bool FSokakAgi::ZeminBul(const UWorld& Dunya, FVector& Yer)
{
	FCollisionQueryParams Ayar(SCENE_QUERY_STAT(SokakAgi), false);
	FHitResult Zemin;
	// Yoldaki bir insanın kafasına basılmasın: gelip geçici olan atlanıp altına bakılır
	for (int32 Deneme = 0; Deneme < 4; ++Deneme)
	{
		if (!Dunya.LineTraceSingleByChannel(Zemin, Yer + FVector(0, 0, 120), Yer - FVector(0, 0, 120), ECC_Pawn, Ayar)) return false;
		if (!Gecici(Zemin.GetActor()))
		{
			if (Zemin.bStartPenetrating || Zemin.ImpactNormal.Z < 0.7) return false;
			Yer.Z = Zemin.ImpactPoint.Z;
			return true;
		}
		Ayar.AddIgnoredActor(Zemin.GetActor());
	}
	return false;
}

bool FSokakAgi::Carpiyor(const UWorld& Dunya, const FVector& Zemin, float YariCap, FString* Neye)
{
	const float Yari = (Boy - Basamak) / 2.f;
	TArray<FOverlapResult> Degen;
	const FCollisionQueryParams Ayar(SCENE_QUERY_STAT(SokakAgi), false);
	Dunya.OverlapMultiByChannel(Degen, Zemin + FVector(0, 0, Basamak + Yari), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(YariCap, Yari), Ayar);
	const FOverlapResult* Engel = Degen.FindByPredicate([](const FOverlapResult& D) { return D.bBlockingHit && !Gecici(D.GetActor()); });
	if (Engel && Neye) *Neye = FString::Printf(TEXT("%s/%s"), *GetNameSafe(Engel->GetActor()), *GetNameSafe(Engel->GetComponent()));
	return Engel != nullptr;
}

bool FSokakAgi::Adim(int32 X, int32 Y, double GeldigiZ, FNokta& N, float& Z)
{
	UWorld* D = Dunya.Get();
	if (!D) return false;
	// Aynı yerde sokak ve üstünden geçen dam olabilir: kareler kat kat tutulur
	N = { X, Y, KatNo(GeldigiZ) };
	const FKare* Var = Kareler.Find(N);
	if (!Var || FMath::Abs(Var->Z - GeldigiZ) > 120.f)
	{
		FVector Yer = Orta(N, GeldigiZ);
		// Zemin bulunamadıysa saklanmaz: aynı kareye başka yükseklikten gelinebilir
		if (!ZeminBul(*D, Yer)) return false;
		N.Kat = KatNo(Yer.Z);
		Var = Kareler.Find(N);
		if (!Var || FMath::Abs(Var->Z - Yer.Z) > 20.f)
		{
			Var = &Kareler.Add(N, { static_cast<float>(Yer.Z), !Carpiyor(*D, Yer) });
		}
	}
	Z = Var->Z;
	return Var->bAcik && FMath::Abs(Z - GeldigiZ) < Basamak - 1.f;
}

bool FSokakAgi::Durulur(FVector& Yer)
{
	FNokta N;
	float Z;
	UWorld* D = Dunya.Get();
	if (!D || !ZeminBul(*D, Yer)) return false;
	if (!Adim(FMath::FloorToInt32(Yer.X / Kare), FMath::FloorToInt32(Yer.Y / Kare), Yer.Z, N, Z)) return false;
	return !Carpiyor(*D, Yer);
}

bool FSokakAgi::EnYakin(FVector& Yer, double EnUzak, int32 EnAzAlan)
{
	for (double R = 0; R <= EnUzak; R += Kare)
	{
		const int32 Yon = R == 0 ? 1 : FMath::CeilToInt32(2 * UE_DOUBLE_PI * R / Kare);
		for (int32 i = 0; i < Yon; ++i)
		{
			const double Aci = 2 * UE_DOUBLE_PI * i / Yon;
			FVector Aday = Yer + FVector(FMath::Cos(Aci), FMath::Sin(Aci), 0) * R;
			if (Durulur(Aday) && (EnAzAlan <= 0 || AcikAlan(Aday, EnAzAlan)))
			{
				Yer = Aday;
				return true;
			}
		}
	}
	return false;
}

bool FSokakAgi::AcikAlan(const FVector& Yer, int32 EnAz)
{
	const FNokta Ilk{ FMath::FloorToInt32(Yer.X / Kare), FMath::FloorToInt32(Yer.Y / Kare), KatNo(Yer.Z) };
	TSet<FNokta> Gorulen = { Ilk };
	TArray<TPair<FNokta, float>> Sira = { { Ilk, static_cast<float>(Yer.Z) } };
	for (int32 k = 0; k < Sira.Num(); ++k)
	{
		if (Sira.Num() >= EnAz) return true;
		const TPair<FNokta, float> S = Sira[k];
		for (int32 i = 0; i < 4; ++i)
		{
			FNokta N;
			float Z;
			if (!Adim(S.Key.X + (i == 0) - (i == 1), S.Key.Y + (i == 2) - (i == 3), S.Value, N, Z) || Gorulen.Contains(N)) continue;
			Gorulen.Add(N);
			Sira.Add({ N, Z });
		}
	}
	return false;
}

void FSokakAgi::Iste(const FVector& Bas, const FVector& Son, FBulundu&& Bulundu)
{
	TSharedPtr<FArama> A = MakeShared<FArama>();
	A->Bas = Bas;
	A->Son = Son;
	A->Bulundu = MoveTemp(Bulundu);
	Aramalar.Add(A);
}

bool FSokakAgi::Kenarda(int32 X, int32 Y, double Z)
{
	for (int32 i = 0; i < 4; ++i)
	{
		FNokta N;
		float Zn;
		if (!Adim(X + (i == 0) - (i == 1), Y + (i == 2) - (i == 3), Z, N, Zn)) return true;
	}
	return false;
}

void FSokakAgi::Ilerlet(double EnCokSure)
{
	if (Aramalar.IsEmpty()) return;
	const double Biter = FPlatformTime::Seconds() + EnCokSure;
	auto Vakit = [Biter]() { return FPlatformTime::Seconds() < Biter; };
	do
	{
		// Sonuç bildirilirken yeni arama istenebilir: dizi değişse de bu arama elde kalsın
		const TSharedPtr<FArama> A = Aramalar[0];
		auto Bitir = [this, &A](TArray<FVector>&& Sonuc)
		{
			Aramalar.RemoveSingle(A);
			A->Bulundu(MoveTemp(Sonuc));
		};
		if (!A->bBasladi)
		{
			A->bBasladi = true;
			FVector Bas = A->Bas, Son = A->Son;
			if (!EnYakin(Bas, 200.0) || !EnYakin(Son, 200.0))
			{
				Bitir({});
				continue;
			}
			A->Bas = Bas;
			A->Son = Son;
			A->Hedef = { FMath::FloorToInt32(Son.X / Kare), FMath::FloorToInt32(Son.Y / Kare), KatNo(Son.Z) };
			const FNokta Ilk{ FMath::FloorToInt32(Bas.X / Kare), FMath::FloorToInt32(Bas.Y / Kare), KatNo(Bas.Z) };
			A->Dugumler.Add(Ilk, { Ilk, 0.f, false });
			A->Acik.HeapPush({ 0.f, Ilk });
		}
		bool bBitti = false;
		while (!A->Acik.IsEmpty() && Vakit())
		{
			FSira S;
			A->Acik.HeapPop(S, EAllowShrinking::No);
			FDugum& Dugum = A->Dugumler.FindChecked(S.N);
			if (Dugum.bKapali) continue;
			Dugum.bKapali = true;
			if (S.N == A->Hedef)
			{
				Bitir(Yol(*A, S.N));
				bBitti = true;
				break;
			}
			// Yol yoksa şehrin tamamı gezilmesin
			if (A->Dugumler.Num() > 250000) { A->Acik.Reset(); break; }
			const float G = Dugum.G;
			const double Z = Kareler.Contains(S.N) ? Kareler[S.N].Z : A->Bas.Z;
			FNokta Komsu[8];
			float KomsuZ[8];
			bool Acik[8];
			int32 Kapali = 0;
			static const int32 DX[8] = { 1, 0, -1, 0, 1, -1, -1, 1 }, DY[8] = { 0, 1, 0, -1, 1, 1, -1, -1 };
			for (int32 i = 0; i < 8; ++i)
			{
				Acik[i] = Adim(S.N.X + DX[i], S.N.Y + DY[i], Z, Komsu[i], KomsuZ[i]);
				Kapali += !Acik[i];
			}
			for (int32 i = 0; i < 8; ++i)
			{
				// Köşeyi keserek geçmek yok: çaprazın iki yanı da açık olmalı
				if (!Acik[i] || (i >= 4 && (!Acik[i - 4] || !Acik[(i - 3) % 4]))) continue;
				// Duvar dibi pahalı: insanlar sokağın ortasından yürür. Merdiven de düz yoldan pahalı
				const float Uzunluk = i < 4 ? 1.f : 1.41421f;
				const float Yeni = G + Uzunluk * (1.f + 0.22f * Kapali) + FMath::Abs(KomsuZ[i] - static_cast<float>(Z)) * 0.03f;
				FDugum* Var = A->Dugumler.Find(Komsu[i]);
				if (Var && (Var->bKapali || Var->G <= Yeni)) continue;
				if (Var) { Var->G = Yeni; Var->Once = S.N; }
				else A->Dugumler.Add(Komsu[i], { S.N, Yeni, false });
				const float Kalan = FMath::Sqrt(static_cast<float>(FMath::Square(Komsu[i].X - A->Hedef.X) + FMath::Square(Komsu[i].Y - A->Hedef.Y)));
				// Kalanı biraz büyük saymak en kısa yolu azıcık uzatır, gezilen kareyi çok azaltır
				A->Acik.HeapPush({ Yeni + 1.35f * Kalan, Komsu[i] });
			}
		}
		if (!bBitti && A->Acik.IsEmpty()) Bitir({});
	} while (!Aramalar.IsEmpty() && Vakit());
}

bool FSokakAgi::DuzGidilir(const FVector& A, const FVector& B)
{
	const double Uzak = FVector::Dist2D(A, B);
	if (Uzak > 1200.0 || FMath::Abs(A.Z - B.Z) > 60.0) return false;
	const int32 Parca = FMath::CeilToInt32(Uzak / 20.0);
	double Z = A.Z;
	for (int32 i = 1; i <= Parca; ++i)
	{
		const FVector P = FMath::Lerp(A, B, static_cast<double>(i) / Parca);
		const int32 X = FMath::FloorToInt32(P.X / Kare), Y = FMath::FloorToInt32(P.Y / Kare);
		FNokta N;
		float Zn;
		if (!Adim(X, Y, Z, N, Zn) || Kenarda(X, Y, Zn)) return false;
		Z = Zn;
	}
	return true;
}

TArray<FVector> FSokakAgi::Yol(FArama& A, const FNokta& Son)
{
	TArray<FVector> Ham;
	for (FNokta N = Son;;)
	{
		const FKare* K = Kareler.Find(N);
		Ham.Add(Orta(N, K ? K->Z : A.Bas.Z));
		const FNokta Once = A.Dugumler.FindChecked(N).Once;
		if (Once == N) break;
		N = Once;
	}
	Algo::Reverse(Ham);
	// Zikzakları at: görülen en uzak noktaya doğrudan yürünür
	TArray<FVector> Sade;
	Sade.Add(Ham[0]);
	for (int32 i = 0; i < Ham.Num() - 1;)
	{
		int32 j = i + 1;
		for (const int32 Atla : { 24, 14, 8, 4, 2 })
		{
			if (i + Atla < Ham.Num() && DuzGidilir(Ham[i], Ham[i + Atla])) { j = i + Atla; break; }
		}
		Sade.Add(Ham[j]);
		i = j;
	}
	if (FVector::Dist(Sade.Last(), A.Son) > 5.0) Sade.Add(A.Son);
	return Sade;
}
