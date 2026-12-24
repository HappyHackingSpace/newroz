#include "NewrozAyarlar.h"

#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/SlateRenderer.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
	// Sesler bu sınıflardan birini seçmeli; ayarlar menüsü bu karışım üzerinden seviyeleri değiştirir.
	const TCHAR* SesKarisimi = TEXT("/Game/Sesler/SM_Ayarlar.SM_Ayarlar");
	const TCHAR* OrtamSinifi = TEXT("/Game/Sesler/SC_Ortam.SC_Ortam");
	const TCHAR* EfektSinifi = TEXT("/Game/Sesler/SC_Efekt.SC_Efekt");
}

UNewrozAyarlar::UNewrozAyarlar()
{
	TuslariSifirla();
}

UNewrozAyarlar* UNewrozAyarlar::Get()
{
	return GEngine ? Cast<UNewrozAyarlar>(GEngine->GetGameUserSettings()) : nullptr;
}

FKey UNewrozAyarlar::VarsayilanTus(ETusEylemi Eylem)
{
	switch (Eylem)
	{
	case ETusEylemi::Ileri: return EKeys::W;
	case ETusEylemi::Geri: return EKeys::S;
	case ETusEylemi::Sol: return EKeys::A;
	case ETusEylemi::Sag: return EKeys::D;
	case ETusEylemi::Kos: return EKeys::LeftShift;
	case ETusEylemi::Zipla: return EKeys::SpaceBar;
	case ETusEylemi::Yuvarlan: return EKeys::Q;
	case ETusEylemi::Vur: return EKeys::LeftMouseButton;
	case ETusEylemi::Halay: return EKeys::H;
	case ETusEylemi::Etkilesim: return EKeys::E;
	default: return EKeys::Invalid;
	}
}

FText UNewrozAyarlar::EylemAdi(ETusEylemi Eylem)
{
	switch (Eylem)
	{
	case ETusEylemi::Ileri: return FText::FromString(TEXT("İleri"));
	case ETusEylemi::Geri: return FText::FromString(TEXT("Geri"));
	case ETusEylemi::Sol: return FText::FromString(TEXT("Sola"));
	case ETusEylemi::Sag: return FText::FromString(TEXT("Sağa"));
	case ETusEylemi::Kos: return FText::FromString(TEXT("Koş"));
	case ETusEylemi::Zipla: return FText::FromString(TEXT("Zıpla"));
	case ETusEylemi::Yuvarlan: return FText::FromString(TEXT("Yuvarlan"));
	case ETusEylemi::Vur: return FText::FromString(TEXT("Çekiçle vur"));
	case ETusEylemi::Halay: return FText::FromString(TEXT("Halay çek"));
	case ETusEylemi::Etkilesim: return FText::FromString(TEXT("Etkileşim"));
	default: return FText::GetEmpty();
	}
}

FText UNewrozAyarlar::TusAdi(const FKey& Tus)
{
	if (Tus == EKeys::SpaceBar) return FText::FromString(TEXT("Boşluk"));
	if (Tus == EKeys::LeftShift) return FText::FromString(TEXT("Shift"));
	if (Tus == EKeys::RightShift) return FText::FromString(TEXT("Sağ Shift"));
	if (Tus == EKeys::LeftMouseButton) return FText::FromString(TEXT("Sol tık"));
	if (Tus == EKeys::RightMouseButton) return FText::FromString(TEXT("Sağ tık"));
	if (Tus == EKeys::MiddleMouseButton) return FText::FromString(TEXT("Orta tık"));
	if (Tus == EKeys::ThumbMouseButton) return FText::FromString(TEXT("Fare 4"));
	if (Tus == EKeys::ThumbMouseButton2) return FText::FromString(TEXT("Fare 5"));
	if (Tus == EKeys::Enter) return FText::FromString(TEXT("Enter"));
	if (Tus == EKeys::BackSpace) return FText::FromString(TEXT("Geri sil"));
	if (!Tus.IsValid()) return FText::FromString(TEXT("-"));
	return Tus.GetDisplayName(false);
}

bool UNewrozAyarlar::Atanamaz(const FKey& Tus)
{
	if (!Tus.IsValid() || Tus.IsGamepadKey() || Tus.IsTouch() || Tus.IsAxis1D() || Tus.IsAxis2D() || Tus.IsAxis3D())
	{
		return true;
	}
	// Ctrl ve Alt tarayıcı/sistem kısayollarına (Alt+F4, Ctrl+W...) karışır; Esc menüyü açar, ok tuşları hep yürür.
	// P fotoğraf modunu açar; o bağlam önceliklidir, P'ye atanan eylem hiç çalışmazdı. J görev listesini açar.
	static const FKey Yasak[] = {
		EKeys::Escape, EKeys::P, EKeys::J, EKeys::LeftControl, EKeys::RightControl, EKeys::LeftAlt, EKeys::RightAlt,
		EKeys::LeftCommand, EKeys::RightCommand, EKeys::CapsLock, EKeys::NumLock, EKeys::ScrollLock,
		EKeys::Pause, EKeys::Tab, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right,
		EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::MouseWheelAxis,
		EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F6,
		EKeys::F7, EKeys::F8, EKeys::F9, EKeys::F10, EKeys::F11, EKeys::F12,
	};
	for (const FKey& Y : Yasak)
	{
		if (Tus == Y) return true;
	}
	// Konsol tuşu (~) geliştirici konsolunu açar.
	return Tus == EKeys::Tilde;
}

FKey UNewrozAyarlar::Tus(ETusEylemi Eylem) const
{
	const int32 Sira = static_cast<int32>(Eylem);
	return Tuslar.IsValidIndex(Sira) ? Tuslar[Sira] : VarsayilanTus(Eylem);
}

bool UNewrozAyarlar::TusAta(ETusEylemi Eylem, const FKey& Tus, FText& Mesaj)
{
	if (Atanamaz(Tus))
	{
		Mesaj = FText::Format(FText::FromString(TEXT("{0} atanamaz. Başka bir tuş dene.")), TusAdi(Tus));
		return false;
	}
	const int32 Sira = static_cast<int32>(Eylem);
	const FKey Eski = Tuslar[Sira];
	Mesaj = FText::GetEmpty();
	for (int32 i = 0; i < TusEylemiSayisi; ++i)
	{
		if (i != Sira && Tuslar[i] == Tus)
		{
			// Çakışma: iki eylem tuşlarını değiştirir, böylece hiçbir eylem tuşsuz kalmaz.
			Tuslar[i] = Eski;
			Mesaj = FText::Format(FText::FromString(TEXT("{0}, \"{1}\" için kullanılıyordu; \"{1}\" artık {2}.")),
				TusAdi(Tus), EylemAdi(static_cast<ETusEylemi>(i)), TusAdi(Eski));
			break;
		}
	}
	Tuslar[Sira] = Tus;
	return true;
}

void UNewrozAyarlar::TuslariSifirla()
{
	Tuslar.SetNum(TusEylemiSayisi);
	for (int32 i = 0; i < TusEylemiSayisi; ++i)
	{
		Tuslar[i] = VarsayilanTus(static_cast<ETusEylemi>(i));
	}
}

void UNewrozAyarlar::OyunAyarlariniSifirla()
{
	OrtamSesi = 0.8f;
	EfektSesi = 0.8f;
	FareHassasiyeti = 1.f;
	bTersY = false;
	AltyaziBoyutu = 0;
	bKameraSarsintisi = true;
	RenkDuzeltmesi = 0;
	TuslariSifirla();
}

void UNewrozAyarlar::KaliteyiDegistir(int32 Seviye)
{
	SetOverallScalabilityLevel(FMath::Clamp(Seviye, 0, 3));
	ApplyNonResolutionSettings();
}

FText UNewrozAyarlar::KaliteAdi(int32 Seviye)
{
	switch (Seviye)
	{
	case 0: return FText::FromString(TEXT("Düşük"));
	case 1: return FText::FromString(TEXT("Orta"));
	case 2: return FText::FromString(TEXT("Yüksek"));
	case 3: return FText::FromString(TEXT("Çok yüksek"));
	default: return FText::FromString(TEXT("Özel"));
	}
}

void UNewrozAyarlar::SesleriUygula(const UObject* Dunya, bool bKarisimiEtkinlestir) const
{
	USoundMix* Karisim = LoadObject<USoundMix>(nullptr, SesKarisimi);
	if (!Dunya || !Karisim) return;
	if (USoundClass* Ortam = LoadObject<USoundClass>(nullptr, OrtamSinifi))
	{
		UGameplayStatics::SetSoundMixClassOverride(Dunya, Karisim, Ortam, OrtamSesi, 1.f, 0.f, true);
	}
	if (USoundClass* Efekt = LoadObject<USoundClass>(nullptr, EfektSinifi))
	{
		UGameplayStatics::SetSoundMixClassOverride(Dunya, Karisim, Efekt, EfektSesi, 1.f, 0.f, true);
	}
	if (bKarisimiEtkinlestir)
	{
		UGameplayStatics::PushSoundMixModifier(Dunya, Karisim);
	}
}

float UNewrozAyarlar::AltyaziOlcegi()
{
	const UNewrozAyarlar* A = Get();
	switch (A ? A->AltyaziBoyutu : 0)
	{
	case 1: return 1.3f;
	case 2: return 1.6f;
	default: return 1.f;
	}
}

FText UNewrozAyarlar::AltyaziAdi(int32 Boyut)
{
	switch (Boyut)
	{
	case 1: return FText::FromString(TEXT("Büyük"));
	case 2: return FText::FromString(TEXT("Daha büyük"));
	default: return FText::FromString(TEXT("Normal"));
	}
}

FText UNewrozAyarlar::RenkDuzeltmesiAdi(int32 Tur)
{
	switch (Tur)
	{
	case 1: return FText::FromString(TEXT("Kırmızı (protanopi)"));
	case 2: return FText::FromString(TEXT("Yeşil (döteranopi)"));
	case 3: return FText::FromString(TEXT("Mavi (tritanopi)"));
	default: return FText::FromString(TEXT("Kapalı"));
	}
}

void UNewrozAyarlar::RenkleriUygula() const
{
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer()) return;
	static constexpr EColorVisionDeficiency Turler[] = {
		EColorVisionDeficiency::NormalVision, EColorVisionDeficiency::Protanope, EColorVisionDeficiency::Deuteranope, EColorVisionDeficiency::Tritanope };
	const int32 Tur = FMath::Clamp(RenkDuzeltmesi, 0, 3);
	FSlateApplication::Get().GetRenderer()->SetColorVisionDeficiencyType(Turler[Tur], Tur == 0 ? 0 : 10, Tur != 0, false);
}

void UNewrozAyarlar::SetToDefaults()
{
	Super::SetToDefaults();
	OyunAyarlariniSifirla();
}

void UNewrozAyarlar::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	Duzelt();
}

void UNewrozAyarlar::Duzelt()
{
	auto Sinirla = [](float Deger, float En, float EnCok, float Varsayilan)
	{
		return FMath::IsFinite(Deger) ? FMath::Clamp(Deger, En, EnCok) : Varsayilan;
	};
	OrtamSesi = Sinirla(OrtamSesi, 0.f, 1.f, 0.8f);
	EfektSesi = Sinirla(EfektSesi, 0.f, 1.f, 0.8f);
	FareHassasiyeti = Sinirla(FareHassasiyeti, 0.25f, 2.f, 1.f);
	AltyaziBoyutu = FMath::Clamp(AltyaziBoyutu, 0, 2);
	RenkDuzeltmesi = FMath::Clamp(RenkDuzeltmesi, 0, 3);

	// Eksik, atanamaz ya da iki kez kullanılan tuş varsa kayıt bozuktur: tuşları baştan kur.
	bool bBozuk = Tuslar.Num() != TusEylemiSayisi;
	TSet<FKey> Gorulen;
	for (int32 i = 0; !bBozuk && i < TusEylemiSayisi; ++i)
	{
		bool bTekrar = false;
		Gorulen.Add(Tuslar[i], &bTekrar);
		bBozuk = bTekrar || Atanamaz(Tuslar[i]);
	}
	if (bBozuk)
	{
		TuslariSifirla();
	}
}
