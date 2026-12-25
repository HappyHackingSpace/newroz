#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

/** Haritaya elle dokunmadan bir şey koymak için boş, düz yer arama. Şehir değişince yer de kendisi değişir. */
namespace BosYer
{
	/** Noktanın altındaki zemin; eğimliyse, üstünde bir şey varsa boş döner. İnsanlar sayılmaz. */
	inline TOptional<FVector> Zemin(UWorld& Dunya, const FVector& Yer, float Yaricap)
	{
		FCollisionQueryParams Ayar;
		for (TActorIterator<APawn> It(&Dunya); It; ++It) Ayar.AddIgnoredActor(*It);
		FHitResult Alt;
		if (!Dunya.LineTraceSingleByChannel(Alt, Yer + FVector(0, 0, 8000), Yer - FVector(0, 0, 8000), ECC_WorldStatic, Ayar) || Alt.ImpactNormal.Z < 0.96) return {};
		const FVector Ust = Alt.ImpactPoint + FVector(0, 0, Yaricap + 45.f);
		if (Dunya.OverlapBlockingTestByChannel(Ust, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Yaricap), Ayar)) return {};
		// Kenarları da aynı yükseklikte olsun: bir çukurun ya da duvarın dibine denk gelmesin
		for (int32 Aci = 0; Aci < 360; Aci += 60)
		{
			const FVector Kenar = Alt.ImpactPoint + FRotator(0, Aci, 0).Vector() * Yaricap;
			FHitResult K;
			if (!Dunya.LineTraceSingleByChannel(K, Kenar + FVector(0, 0, 400), Kenar - FVector(0, 0, 400), ECC_WorldStatic, Ayar) || FMath::Abs(K.ImpactPoint.Z - Alt.ImpactPoint.Z) > 45.0) return {};
		}
		return Alt.ImpactPoint;
	}

	/** Ortadan dışa doğru ilk boş yer. */
	inline TOptional<FVector> Ara(UWorld& Dunya, const FVector& Orta, float Yaricap, double EnUzak, TFunctionRef<bool(const FVector&)> Uygun)
	{
		for (double Uzak = 0.0; Uzak <= EnUzak; Uzak += 250.0)
		{
			const int32 Yon = Uzak == 0.0 ? 1 : 12;
			for (int32 i = 0; i < Yon; ++i)
			{
				const FVector Yer = Orta + FRotator(0, 360.0 * i / Yon, 0).Vector() * Uzak;
				if (!Uygun(Yer)) continue;
				if (const TOptional<FVector> Z = Zemin(Dunya, Yer, Yaricap)) return Z;
			}
		}
		return {};
	}
}
