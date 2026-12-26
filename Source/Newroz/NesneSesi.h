#pragma once

#include "CoreMinimal.h"

class AActor;

/** Etkileşimli nesnelerin kısa sesleri. Ses dosyası yok, dalga oyun sırasında hesaplanır. */
enum class ENesneSesi : uint8
{
	Bakir,
	Kapi,
	Cikrik,
	Su,
	Fisilti
};

namespace NesneSesi
{
	/** Sesi aktörün yerinden çalar. Perde 1'den büyükse ses incelir (küçük kap), küçükse kalınlaşır. */
	NEWROZ_API void Cal(const AActor* Nerede, ENesneSesi Tur, float Perde = 1.f);

	/** Sesin örnekleri (tek kanal, -1..1, saniyede OrnekHizi tane). */
	NEWROZ_API TArray<float> Uret(ENesneSesi Tur, float Perde);

	constexpr int32 OrnekHizi = 22050;
}
