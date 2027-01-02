#include "BahceArazi.h"

#include "Algo/BinarySearch.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PlanData.h"

bool FBahceArazi::Yukle(const FJsonObject& Plan)
{
	const TSharedPtr<FJsonObject> Bilgi = PlanData::Read(TEXT("arazi.json"));
	TArray<uint8> Ham;
	int32 Ornek = 0;
	double Aralik = 0.0;
	const TArray<TSharedPtr<FJsonValue>>* Uclar = nullptr;
	if (!Bilgi || !Bilgi->TryGetNumberField(TEXT("boyut"), Ornek) || !Bilgi->TryGetNumberField(TEXT("aralikMetre"), Aralik)
		|| !Bilgi->TryGetArrayField(TEXT("yukseklikAraligiMetre"), Uclar) || Uclar->Num() != 2
		|| !FFileHelper::LoadFileToArray(Ham, *(FPaths::ProjectDir() / TEXT("Veri") / Bilgi->GetStringField(TEXT("dosya"))))
		|| Ornek < 2 || Aralik <= 0.0 || Ham.Num() != Ornek * Ornek * int32(sizeof(uint16)))
	{
		return false;
	}
	// Harita araziyi seyrelterek kuruyor (Araclar/haritayi_kur.py): yalnız onun köşeleri alınır
	const int32 Atla = FMath::Max(1, FMath::RoundToInt32(Adim / Aralik));
	const double Alt = (*Uclar)[0]->AsNumber(), Ust = (*Uclar)[1]->AsNumber();
	Boy = (Ornek - 1) / Atla + 1;
	Kenar = (Ornek - 1) * Aralik * 0.5;
	Izgara.SetNumUninitialized(Boy * Boy);
	for (int32 Y = 0; Y < Boy; ++Y)
	{
		for (int32 X = 0; X < Boy; ++X)
		{
			const int32 K = (Y * Atla * Ornek + X * Atla) * int32(sizeof(uint16));
			Izgara[Y * Boy + X] = float(Alt + (Ham[K] | Ham[K + 1] << 8) * (Ust - Alt) / 65536.0);
		}
	}

	Nehir.Reset();
	Sur.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Noktalar = nullptr;
	if (Plan.TryGetArrayField(TEXT("dicle"), Noktalar))
	{
		for (const TSharedPtr<FJsonValue>& Deger : *Noktalar)
		{
			const TSharedPtr<FJsonObject>* N = nullptr;
			if (Deger->TryGetObject(N)) Nehir.Add(FVector2D((*N)->GetNumberField(TEXT("x")), (*N)->GetNumberField(TEXT("z"))));
		}
	}
	if (Plan.TryGetArrayField(TEXT("disSur"), Noktalar))
	{
		for (const TSharedPtr<FJsonValue>& Deger : *Noktalar)
		{
			const TArray<TSharedPtr<FJsonValue>>* Cift = nullptr;
			if (Deger->TryGetArray(Cift) && Cift->Num() == 2) Sur.Add(FVector2D((*Cift)[0]->AsNumber(), (*Cift)[1]->AsNumber()));
		}
	}
	return Nehir.Num() > 1 && Sur.Num() > 2;
}

double FBahceArazi::Yukseklik(const FVector2D& Metre) const
{
	const double GX = FMath::Clamp((Metre.X + Kenar) / Adim, 0.0, Boy - 1.001);
	const double GY = FMath::Clamp((Metre.Y + Kenar) / Adim, 0.0, Boy - 1.001);
	const int32 X = int32(GX), Y = int32(GY);
	const double U = GX - X, V = GY - Y;
	const double A = Izgara[Y * Boy + X], B = Izgara[Y * Boy + X + 1], C = Izgara[(Y + 1) * Boy + X], D = Izgara[(Y + 1) * Boy + X + 1];
	// Arazi her kareyi bu köşegenden iki üçgene böler
	return U > V ? A + (B - A) * U + (D - B) * V : A + (C - A) * V + (D - C) * U;
}

FVector FBahceArazi::Normal(const FVector2D& Metre) const
{
	const double X = Yukseklik(Metre + FVector2D(2, 0)) - Yukseklik(Metre - FVector2D(2, 0));
	const double Y = Yukseklik(Metre + FVector2D(0, 2)) - Yukseklik(Metre - FVector2D(0, 2));
	return FVector(-X, -Y, 4.0).GetSafeNormal();
}

double FBahceArazi::NehirX(double Z) const
{
	const int32 K = FMath::Clamp(Algo::LowerBoundBy(Nehir, Z, [](const FVector2D& N) { return N.Y; }), 1, Nehir.Num() - 1);
	const FVector2D& A = Nehir[K - 1];
	const FVector2D& B = Nehir[K];
	return A.X + (B.X - A.X) * FMath::Clamp((Z - A.Y) / FMath::Max(B.Y - A.Y, 0.01), 0.0, 1.0);
}

double FBahceArazi::Sura(const FVector2D& Metre) const
{
	double Uzak = TNumericLimits<double>::Max();
	bool bIcinde = false;
	for (int32 I = 0, J = Sur.Num() - 1; I < Sur.Num(); J = I++)
	{
		const FVector2D& A = Sur[I];
		const FVector2D& B = Sur[J];
		Uzak = FMath::Min(Uzak, FVector2D::Distance(Metre, FMath::ClosestPointOnSegment2D(Metre, A, B)));
		if ((A.Y > Metre.Y) != (B.Y > Metre.Y) && Metre.X < (B.X - A.X) * (Metre.Y - A.Y) / (B.Y - A.Y) + A.X) bIcinde = !bIcinde;
	}
	return bIcinde ? -Uzak : Uzak;
}
