#include "Kiyafet.h"

#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EldekiEsya.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlanData.h"
#include "Yuz.h"

namespace KiyafetIci
{
	struct FParca
	{
		TArray<TStaticArray<FLinearColor, 3>> Renkler;
		FString RenkOrtagi;
		/** Bu parça giyilince (çizme) öbürünün yerine geçen: şalvar -> çizmeye giren şalvar. */
		TMap<FString, FString> YanIcin;
		float Uzak = 0.f;
		bool bSac = false;
		/** Yalnız bunlardan biriyle giyilen: küpe, kulağı açık bırakan başlıkla. Boşsa hepsiyle. */
		TArray<FString> Yalniz;
		bool bAksesuar = false;
		/** Giyilmez, elde taşınır. */
		bool bElde = false;
	};

	/** Bir yere konabilecekler ve ağırlıkları; "yok" yeri boş bırakır. */
	using FYer = TArray<TPair<FString, float>>;

	struct FTakim
	{
		float Pay = 1.f;
		TArray<FYer> Giyim;
	};

	struct FKilik
	{
		bool bKadin = false;
		TArray<FKiyafetSecimi> Takim;
		FYuzSecimi Yuz;
	};

	struct FKatalog
	{
		TMap<FString, FKilik> Kiliklar;
		FString Klasor;
		FString AksesuarKlasoru;
		TMap<FString, FParca> Parcalar;
		// 0 erkek, 1 kadın
		TArray<FTakim> Takimlar[2];
		TSet<FString> Kalan[2];
		TArray<FLinearColor> SacRenkleri;
	};

	FLinearColor Renk(const FString& Onaltilik)
	{
		return FLinearColor(FColor::FromHex(Onaltilik));
	}

	FKatalog Oku()
	{
		FKatalog K;
		const TSharedPtr<FJsonObject> Veri = PlanData::Read(TEXT("kiyafetler.json"));
		const TSharedPtr<FJsonObject>* Parcalar = nullptr;
		const TSharedPtr<FJsonObject>* Takimlar = nullptr;
		const TSharedPtr<FJsonObject>* Kalan = nullptr;
		if (!Veri || !Veri->TryGetObjectField(TEXT("parcalar"), Parcalar) || !Veri->TryGetObjectField(TEXT("takimlar"), Takimlar) ||
			!Veri->TryGetObjectField(TEXT("kalan"), Kalan))
		{
			UE_LOG(LogTemp, Warning, TEXT("Veri/kiyafetler.json okunamadı: halk hazır kıyafetiyle kalır"));
			return K;
		}
		K.Klasor = Veri->GetStringField(TEXT("klasor"));
		Veri->TryGetStringField(TEXT("aksesuarKlasoru"), K.AksesuarKlasoru);
		TArray<FString> Saclar;
		Veri->TryGetStringArrayField(TEXT("sacRenkleri"), Saclar);
		for (const FString& S : Saclar) K.SacRenkleri.Add(Renk(S));

		for (const auto& Cift : (*Parcalar)->Values)
		{
			const FJsonObject& O = *Cift.Value->AsObject();
			FParca& P = K.Parcalar.Add(FString(*Cift.Key));
			for (const TSharedPtr<FJsonValue>& Uclu : O.GetArrayField(TEXT("renkler")))
			{
				const TArray<TSharedPtr<FJsonValue>>& R = Uclu->AsArray();
				TStaticArray<FLinearColor, 3>& Yeni = P.Renkler.AddDefaulted_GetRef();
				for (int32 i = 0; i < 3 && i < R.Num(); ++i) Yeni[i] = Renk(R[i]->AsString());
			}
			O.TryGetStringField(TEXT("renkOrtagi"), P.RenkOrtagi);
			O.TryGetBoolField(TEXT("sac"), P.bSac);
			O.TryGetBoolField(TEXT("aksesuar"), P.bAksesuar);
			O.TryGetBoolField(TEXT("elde"), P.bElde);
			O.TryGetStringArrayField(TEXT("yalniz"), P.Yalniz);
			double Uzak = 0.0;
			if (O.TryGetNumberField(TEXT("uzak"), Uzak)) P.Uzak = float(Uzak * 100.0);
			const TSharedPtr<FJsonObject>* Yan = nullptr;
			if (O.TryGetObjectField(TEXT("yanIcin"), Yan))
			{
				for (const auto& Y : (*Yan)->Values) P.YanIcin.Add(FString(*Y.Key), Y.Value->AsString());
			}
		}
		const TSharedPtr<FJsonObject>* Kisiler = nullptr;
		if (Veri->TryGetObjectField(TEXT("kisiler"), Kisiler))
		{
			for (const auto& Cift : (*Kisiler)->Values)
			{
				const FJsonObject& O = *Cift.Value->AsObject();
				FKilik& Kilik = K.Kiliklar.Add(FString(*Cift.Key));
				O.TryGetBoolField(TEXT("kadin"), Kilik.bKadin);
				Kilik.Yuz = Yuz::Oku(*O.GetObjectField(TEXT("yuz")));
				for (const TSharedPtr<FJsonValue>& G : O.GetArrayField(TEXT("giyim")))
				{
					const TArray<TSharedPtr<FJsonValue>>& Ikili = G->AsArray();
					if (Ikili.Num() == 2) Kilik.Takim.Add({ Ikili[0]->AsString(), int32(Ikili[1]->AsNumber()) });
				}
			}
		}
		for (int32 c = 0; c < 2; ++c)
		{
			const TCHAR* Cins = c ? TEXT("kadin") : TEXT("erkek");
			TArray<FString> Adlar;
			(*Kalan)->TryGetStringArrayField(Cins, Adlar);
			K.Kalan[c].Append(Adlar);
			for (const TSharedPtr<FJsonValue>& T : (*Takimlar)->GetArrayField(Cins))
			{
				const TSharedPtr<FJsonObject> O = T->AsObject();
				FTakim& Takim = K.Takimlar[c].AddDefaulted_GetRef();
				Takim.Pay = float(O->GetNumberField(TEXT("pay")));
				for (const TSharedPtr<FJsonValue>& Y : O->GetArrayField(TEXT("giyim")))
				{
					FYer& Yer = Takim.Giyim.AddDefaulted_GetRef();
					for (const auto& Cift : Y->AsObject()->Values) Yer.Emplace(FString(*Cift.Key), float(Cift.Value->AsNumber()));
				}
			}
		}
		return K;
	}

	const FKatalog& Katalog()
	{
		static const FKatalog K = Oku();
		return K;
	}

	/** Ağırlığına göre birini seçer. */
	template <typename TDizi, typename TAgirlik>
	int32 Sec(const TDizi& Dizi, TAgirlik Agirlik, const FRandomStream& Rastgele)
	{
		float Toplam = 0.f;
		for (const auto& E : Dizi) Toplam += Agirlik(E);
		float Zar = Rastgele.FRand() * Toplam;
		for (int32 i = 0; i < Dizi.Num(); ++i)
		{
			Zar -= Agirlik(Dizi[i]);
			if (Zar < 0.f) return i;
		}
		return Dizi.Num() - 1;
	}

	void Boya(UPrimitiveComponent& Bilesen, const TStaticArray<FLinearColor, 3>& Renkler)
	{
		// M_Kiyafet'in Renk1-3 değerleri (Araclar/kiyafet_aktar.py)
		for (int32 i = 0; i < 3; ++i)
		{
			Bilesen.SetCustomPrimitiveDataVector4(i * 4, FVector4(Renkler[i].R, Renkler[i].G, Renkler[i].B, 1.0));
		}
	}

	/** Kaş, saç ve örgüler aynı renkte; hazır kitin saçı metal sayıldığından gökyüzünü yansıtıp ağarıyordu. */
	void SaciBoya(USkeletalMeshComponent& Bilesen, const FLinearColor& Sac)
	{
		for (int32 i = 0; i < Bilesen.GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = Bilesen.GetMaterial(i);
			if (!M) continue;
			const bool bKit = M->GetName().Contains(TEXT("Hair"));
			if (!bKit && M->GetName() != TEXT("MI_Sac")) continue;
			UMaterialInstanceDynamic* D = Bilesen.CreateDynamicMaterialInstance(i);
			if (!D) continue;
			D->SetVectorParameterValue(bKit ? TEXT("BaseColorFactor") : TEXT("SabitRenk"), Sac);
			if (bKit)
			{
				D->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f);
				D->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.7f);
			}
		}
	}
}

static TArray<FKiyafetSecimi> TakimSec(bool bKadin, const FRandomStream& Rastgele)
{
	using namespace KiyafetIci;
	const FKatalog& K = Katalog();
	TArray<FKiyafetSecimi> Secim;
	const TArray<FTakim>& Takimlar = K.Takimlar[bKadin ? 1 : 0];
	if (Takimlar.IsEmpty()) return Secim;

	for (const FYer& Yer : Takimlar[Sec(Takimlar, [](const FTakim& T) { return T.Pay; }, Rastgele)].Giyim)
	{
		if (Yer.IsEmpty()) continue;
		const FString& Ad = Yer[Sec(Yer, [](const TPair<FString, float>& P) { return P.Value; }, Rastgele)].Key;
		const FParca* P = K.Parcalar.Find(Ad);
		if (!P || P->Renkler.IsEmpty()) continue;
		FKiyafetSecimi& S = Secim.AddDefaulted_GetRef();
		S.Parca = Ad;
		S.Renk = Rastgele.RandRange(0, P->Renkler.Num() - 1);
	}
	const TArray<FKiyafetSecimi> Hepsi = Secim;
	Secim.RemoveAll([&K, &Hepsi](const FKiyafetSecimi& S)
	{
		const TArray<FString>& Yalniz = K.Parcalar[S.Parca].Yalniz;
		return !Yalniz.IsEmpty() && !Hepsi.ContainsByPredicate([&Yalniz](const FKiyafetSecimi& O) { return Yalniz.Contains(O.Parca); });
	});
	for (const FKiyafetSecimi& S : TArray<FKiyafetSecimi>(Secim))
	{
		for (const TPair<FString, FString>& Yan : K.Parcalar[S.Parca].YanIcin)
		{
			for (FKiyafetSecimi& Oteki : Secim)
			{
				if (Oteki.Parca == Yan.Key) Oteki.Parca = Yan.Value;
			}
		}
	}
	return Secim;
}

TArray<FKiyafetSecimi> Kiyafet::RastgeleTakim(bool bKadin, const FRandomStream& Rastgele, EYas Yas)
{
	using namespace KiyafetIci;
	const FKatalog& K = Katalog();
	TArray<FKiyafetSecimi> Secim = TakimSec(bKadin, Rastgele);
	auto Var = [&Secim](const TCHAR* Parca) { return Secim.ContainsByPredicate([Parca](const FKiyafetSecimi& S) { return S.Parca == Parca; }); };
	if (Yas == EYas::Cocuk)
	{
		Secim.RemoveAll([&K](const FKiyafetSecimi& S) { const FParca* P = K.Parcalar.Find(S.Parca); return P && P->bAksesuar && S.Parca != TEXT("gumus_kemer"); });
		for (FKiyafetSecimi& S : Secim)
		{
			if (S.Parca == TEXT("gumus_kemer")) S.Parca = TEXT("kusak_kadin");
			else if (S.Parca == TEXT("fistan")) S.Parca = TEXT("fistan_cocuk");
		}
	}
	else if (Yas == EYas::Yasli && !bKadin)
	{
		// Yaşlı erkek çoğunlukla şal û şapik ve klaw giyer, yarıya yakını bastonludur
		for (int32 i = 0; i < 12 && !(Var(TEXT("sapik")) && Var(TEXT("klaw"))); ++i) Secim = TakimSec(bKadin, Rastgele);
		const bool bEliBos = !Secim.ContainsByPredicate([](const FKiyafetSecimi& S) { return Elde(S.Parca); });
		if (bEliBos && K.Parcalar.Contains(TEXT("baston")) && Rastgele.FRand() < 0.45f)
		{
			FKiyafetSecimi& Baston = Secim.AddDefaulted_GetRef();
			Baston.Parca = TEXT("baston");
			Baston.Renk = Rastgele.RandRange(0, RenkSayisi(Baston.Parca) - 1);
		}
	}
	return Secim;
}

int32 Kiyafet::RenkSayisi(const FString& Parca)
{
	const KiyafetIci::FParca* P = KiyafetIci::Katalog().Parcalar.Find(Parca);
	return P ? P->Renkler.Num() : 0;
}

TArray<FString> Kiyafet::Parcalar()
{
	TArray<FString> Adlar;
	KiyafetIci::Katalog().Parcalar.GetKeys(Adlar);
	return Adlar;
}

FString Kiyafet::ModelYolu(const FString& Parca)
{
	const KiyafetIci::FKatalog& K = KiyafetIci::Katalog();
	const KiyafetIci::FParca* P = K.Parcalar.Find(Parca);
	// Tespih tek model değildir: tanesi ve imamesi ayrıdır
	const FString Model = Parca == TEXT("tespih") ? FString(TEXT("tespih_imame")) : Parca;
	return P ? FString::Printf(TEXT("%s/%s.%s"), *(P->bAksesuar ? K.AksesuarKlasoru : K.Klasor), *Model, *Model) : FString();
}

bool Kiyafet::Elde(const FString& Parca)
{
	const KiyafetIci::FParca* P = KiyafetIci::Katalog().Parcalar.Find(Parca);
	return P && P->bElde;
}

TArray<FString> Kiyafet::Kiliklar()
{
	TArray<FString> Adlar;
	KiyafetIci::Katalog().Kiliklar.GetKeys(Adlar);
	return Adlar;
}

TArray<FKiyafetSecimi> Kiyafet::KilikTakimi(const FString& Ad)
{
	const KiyafetIci::FKilik* Kilik = KiyafetIci::Katalog().Kiliklar.Find(Ad);
	return Kilik ? Kilik->Takim : TArray<FKiyafetSecimi>();
}

bool Kiyafet::KilikGiydir(AActor& Kisi, const FString& Ad)
{
	const KiyafetIci::FKilik* Kilik = KiyafetIci::Katalog().Kiliklar.Find(Ad);
	if (!Kilik || !Giydir(Kisi, Kilik->bKadin, Kilik->Takim, FRandomStream(0), &Kilik->Yuz)) return false;
	TArray<USkeletalMeshComponent*> Parcalar;
	Kisi.GetComponents(Parcalar);
	const UWorld* Dunya = Kisi.GetWorld();
	const bool bTelefon = Dunya && Dunya->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1;
	for (USkeletalMeshComponent* P : Parcalar)
	{
		// En ayrıntılı hâli telefonda yakından bile fazla: üçgen sayısı sınırı aşılır
		if (bTelefon) P->OverrideMinLOD(KilikTelefonLod);
		// Modelin sıfırı ayağının altıdır: büyüyünce yere basmayı sürdürür
		if (!P->LeaderPoseComponent.IsValid() && P->GetSkeletalMeshAsset()) P->SetRelativeScale3D(FVector(Kilik->Yuz.Boy));
	}
	return true;
}

bool Kiyafet::Giydir(AActor& Kisi, bool bKadin, const TArray<FKiyafetSecimi>& Takim, const FRandomStream& Rastgele, const FYuzSecimi* Yuzu)
{
	using namespace KiyafetIci;
	const FKatalog& K = Katalog();
	const TArray<FKiyafetSecimi> Secim = Takim.FilterByPredicate([](const FKiyafetSecimi& S) { return !Elde(S.Parca); });

	// Önce hepsi yüklensin: bir model eksikse yarı giyinik kalmasın
	TArray<USkeletalMesh*> Modeller;
	bool bSac = false;
	for (const FKiyafetSecimi& S : Secim)
	{
		const FParca* P = K.Parcalar.Find(S.Parca);
		USkeletalMesh* Model = P ? LoadObject<USkeletalMesh>(nullptr, *ModelYolu(S.Parca)) : nullptr;
		if (!Model || !P->Renkler.IsValidIndex(S.Renk)) return false;
		Modeller.Add(Model);
		bSac |= P->bSac;
	}
	TArray<USkeletalMeshComponent*> Bilesenler;
	Kisi.GetComponents(Bilesenler);
	USkeletalMeshComponent* Ana = nullptr;
	for (USkeletalMeshComponent* B : Bilesenler)
	{
		if (!B->LeaderPoseComponent.IsValid() && B->GetSkeletalMeshAsset()) Ana = Ana ? Ana : B;
	}
	if (!Ana || Modeller.IsEmpty()) return false;

	const FLinearColor Sac = Yuzu && !Yuzu->Yuz.IsEmpty() ? Yuzu->Sac : K.SacRenkleri.IsEmpty() ? FLinearColor(0.01f, 0.007f, 0.005f) : K.SacRenkleri[Rastgele.RandRange(0, K.SacRenkleri.Num() - 1)];
	TArray<USkeletalMeshComponent*> Bos;
	for (USkeletalMeshComponent* B : Bilesenler)
	{
		if (B == Ana || B->LeaderPoseComponent.Get() != Ana || !B->GetSkeletalMeshAsset()) continue;
		const FString Ad = B->GetSkeletalMeshAsset()->GetName();
		if (K.Kalan[bKadin ? 1 : 0].Contains(Ad) || Yuz::Parcasi(Ad) || (bSac && Ad.StartsWith(TEXT("Hair"))))
		{
			B->bUseAttachParentBound = true;
			SaciBoya(*B, Sac);
			// Göz ve kaş uzaktan seçilmez
			if (Ad == TEXT("Eyes") || Ad == TEXT("Brows"))
			{
				B->SetCullDistance(2500.f);
				B->SetCastShadow(false);
			}
		}
		else
		{
			Bos.Add(B);
		}
	}

	for (int32 i = 0; i < Secim.Num(); ++i)
	{
		const FParca& P = K.Parcalar[Secim[i].Parca];
		USkeletalMeshComponent* B = Ana;
		if (i > 0)
		{
			// Çıkarılan kıyafetin bileşenleri yeni parçaları taşır
			const bool bVar = !Bos.IsEmpty();
			B = bVar ? Bos.Pop() : NewObject<USkeletalMeshComponent>(&Kisi, NAME_None, RF_Transient);
			if (!bVar)
			{
				B->SetupAttachment(Ana);
				B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		B->EmptyOverrideMaterials();
		B->SetSkeletalMesh(Modeller[i]);
		if (P.Uzak > 0.f) B->SetCullDistance(P.Uzak);
		if (!B->IsRegistered()) B->RegisterComponent();
		if (B != Ana)
		{
			B->SetLeaderPoseComponent(Ana);
			// Kendi kutusu duruş pozundan kalır; baş eğilince göz ve başlık yanlışlıkla elenir
			B->bUseAttachParentBound = true;
		}

		// Aynı kumaştan dikilenler ortağının renginde
		int32 Renk = Secim[i].Renk;
		const FParca* Kumas = &P;
		if (const FKiyafetSecimi* Ortak = Secim.FindByPredicate([&P](const FKiyafetSecimi& S) { return S.Parca == P.RenkOrtagi; }))
		{
			Kumas = &K.Parcalar[Ortak->Parca];
			Renk = Ortak->Renk;
		}
		Boya(*B, Kumas->Renkler[Renk]);
		SaciBoya(*B, Sac);
	}
	for (USkeletalMeshComponent* B : Bos) B->SetSkeletalMesh(nullptr);
	if (Yuzu) Yuz::Tak(Kisi, *Ana, bKadin, *Yuzu);
	else Yuz::ElleriBoya(Kisi, bKadin);

	// Yeniden giyinen, elindekini de değiştirir
	TArray<UEldekiEsya*> Eskiler;
	Kisi.GetComponents(Eskiler);
	for (UEldekiEsya* E : Eskiler) E->DestroyComponent();
	for (const FKiyafetSecimi& S : Takim)
	{
		const FParca* P = K.Parcalar.Find(S.Parca);
		if (P && P->bElde && P->Renkler.IsValidIndex(S.Renk)) UEldekiEsya::Ver(Kisi, *Ana, S.Parca, K.AksesuarKlasoru, P->Renkler[S.Renk]);
	}
	return true;
}
