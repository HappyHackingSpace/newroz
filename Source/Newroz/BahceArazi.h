#pragma once

#include "CoreMinimal.h"

class FJsonObject;

/**
 * Bahçelerin üstüne kurulduğu zemin: arazinin yüksekliği, Dicle'nin yatağı ve surlar, Veri klasöründeki dosyalardan.
 * Yükseklik haritadaki arazinin kendi köşelerinden okunur; on binlerce noktaya ışın atmaya gerek kalmaz.
 */
class FBahceArazi
{
public:
	bool Yukle(const FJsonObject& Plan);

	/** Arazinin o noktadaki yüksekliği, metre. */
	double Yukseklik(const FVector2D& Metre) const;
	/** Yukarı bakan birim normal. */
	FVector Normal(const FVector2D& Metre) const;
	/** Nehrin ortasının o enlemdeki x'i. */
	double NehirX(double Z) const;
	/** Sur çizgisine uzaklık; surun içinde eksi. */
	double Sura(const FVector2D& Metre) const;
	/** Arazinin ortasından kenarına. */
	double Yari() const { return Kenar; }

private:
	/** Arazinin iki köşesi arası, metre. */
	static constexpr double Adim = 4.0;
	TArray<float> Izgara;
	int32 Boy = 0;
	double Kenar = 0.0;
	TArray<FVector2D> Nehir;
	TArray<FVector2D> Sur;
};
