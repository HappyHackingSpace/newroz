#include "Yuz.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "PlanData.h"

namespace YuzIci
{
	struct FYuzKaydi
	{
		FString Ad;
		/** Sakal adı ve ağırlığı; boş ad sakalsız. */
		TArray<TPair<FString, float>> Sakallar;
	};

	struct FYasKaydi
	{
		float Pay = 0.f;
		FVector2f Boy = FVector2f(1.f, 1.f);
		FVector2f Kirli = FVector2f::ZeroVector;
		TArray<FLinearColor> Saclar;
		/** Sakal saçtan önce ağarır: sakalın rengi bunlardan; boşsa saçla aynı. */
		TArray<FLinearColor> Sakallar;
		// 0 erkek, 1 kadın
		TArray<FYuzKaydi> Yuzler[2];
	};

	struct FListe
	{
		FString Klasor;
		TArray<FLinearColor> Tenler;
		float TenGucu = 1.f;
		TArray<TPair<FLinearColor, float>> Irisler;
		FVector2f Yapi = FVector2f(1.f, 1.f);
		// Cocuk, Genc, Olgun, Yasli
		FYasKaydi Yaslar[4];
	};

	const TCHAR* const YasAdlari[] = { TEXT("cocuk"), TEXT("genc"), TEXT("olgun"), TEXT("yasli") };
	const TCHAR* const CinsAdlari[] = { TEXT("erkek"), TEXT("kadin") };

	// M_TenEl ten rengini kıyafetin renk takımından uzakta tutar (Araclar/yuz_aktar.py)
	constexpr int32 ElTeniYeri = 16;

	FVector2f Aralik(const FJsonObject& O, const TCHAR* Ad, const FVector2f& Yoksa)
	{
		const TArray<TSharedPtr<FJsonValue>>* D = nullptr;
		return O.TryGetArrayField(Ad, D) && D->Num() == 2 ? FVector2f(float((*D)[0]->AsNumber()), float((*D)[1]->AsNumber())) : Yoksa;
	}

	TArray<FLinearColor> Renkler(const FJsonObject& O, const TCHAR* Ad, float Guc = 1.f)
	{
		TArray<FString> Adlar;
		O.TryGetStringArrayField(Ad, Adlar);
		TArray<FLinearColor> R;
		for (const FString& A : Adlar) R.Add(FLinearColor(FColor::FromHex(A)) * Guc);
		return R;
	}

	FListe Oku()
	{
		FListe L;
		const TSharedPtr<FJsonObject> Veri = PlanData::Read(TEXT("yuzler.json"));
		const TSharedPtr<FJsonObject>* Yaslar = nullptr;
		if (!Veri || !Veri->TryGetObjectField(TEXT("yaslar"), Yaslar))
		{
			UE_LOG(LogTemp, Warning, TEXT("Veri/yuzler.json okunamadı: halk hazır yüzüyle kalır"));
			return L;
		}
		L.Klasor = Veri->GetStringField(TEXT("klasor"));
		Veri->TryGetNumberField(TEXT("tenGucu"), L.TenGucu);
		L.Tenler = Renkler(*Veri, TEXT("tenler"), L.TenGucu);
		L.Yapi = Aralik(*Veri, TEXT("yapi"), L.Yapi);
		const TSharedPtr<FJsonObject>* Irisler = nullptr;
		if (Veri->TryGetObjectField(TEXT("irisler"), Irisler))
		{
			for (const auto& I : (*Irisler)->Values) L.Irisler.Emplace(FLinearColor(FColor::FromHex(FString(*I.Key))), float(I.Value->AsNumber()));
		}
		for (int32 y = 0; y < 4; ++y)
		{
			const TSharedPtr<FJsonObject>* Kayit = nullptr;
			if (!(*Yaslar)->TryGetObjectField(YasAdlari[y], Kayit)) continue;
			FYasKaydi& K = L.Yaslar[y];
			double Pay = 0.0;
			(*Kayit)->TryGetNumberField(TEXT("pay"), Pay);
			K.Pay = float(Pay);
			K.Boy = Aralik(**Kayit, TEXT("boy"), K.Boy);
			K.Kirli = Aralik(**Kayit, TEXT("kirli"), K.Kirli);
			K.Saclar = Renkler(**Kayit, TEXT("saclar"));
			K.Sakallar = Renkler(**Kayit, TEXT("sakallar"));
			for (int32 c = 0; c < 2; ++c)
			{
				const TSharedPtr<FJsonObject>* Yuzler = nullptr;
				if (!(*Kayit)->TryGetObjectField(CinsAdlari[c], Yuzler)) continue;
				for (const auto& Y : (*Yuzler)->Values)
				{
					FYuzKaydi& Yeni = K.Yuzler[c].AddDefaulted_GetRef();
					Yeni.Ad = FString(*Y.Key);
					for (const auto& S : Y.Value->AsObject()->Values)
					{
						const FString Ad(*S.Key);
						Yeni.Sakallar.Emplace(Ad == TEXT("yok") ? FString() : Ad, float(S.Value->AsNumber()));
					}
				}
			}
		}
		return L;
	}

	const FListe& Liste()
	{
		static const FListe L = Oku();
		return L;
	}

	template <typename T>
	const T& Biri(const TArray<TPair<T, float>>& Dizi, const FRandomStream& Rastgele)
	{
		float Toplam = 0.f;
		for (const auto& E : Dizi) Toplam += E.Value;
		float Zar = Rastgele.FRand() * Toplam;
		for (const auto& E : Dizi)
		{
			Zar -= E.Value;
			if (Zar < 0.f) return E.Key;
		}
		return Dizi.Last().Key;
	}

	float Arada(const FVector2f& A, const FRandomStream& Rastgele)
	{
		return Rastgele.FRandRange(A.X, A.Y);
	}

	void RenkYaz(UPrimitiveComponent& B, int32 Yer, const FLinearColor& R)
	{
		B.SetCustomPrimitiveDataVector3(Yer, FVector(R.R, R.G, R.B));
	}
}

EYas Yuz::RastgeleYas(const FRandomStream& Rastgele)
{
	TArray<TPair<int32, float>> Paylar;
	for (int32 y = 1; y < 4; ++y) Paylar.Emplace(y, YuzIci::Liste().Yaslar[y].Pay);
	return EYas(YuzIci::Biri(Paylar, Rastgele) + int32(EYas::Cocuk));
}

FYuzSecimi Yuz::Rastgele(bool bKadin, EYas Yas, const FRandomStream& Rastgele)
{
	using namespace YuzIci;
	const FListe& L = Liste();
	FYuzSecimi S;
	S.Yas = Yas == EYas::Rastgele ? RastgeleYas(Rastgele) : Yas;
	const FYasKaydi& K = L.Yaslar[int32(S.Yas) - int32(EYas::Cocuk)];
	const TArray<FYuzKaydi>& Yuzler = K.Yuzler[bKadin ? 1 : 0];
	if (Yuzler.IsEmpty() || K.Saclar.IsEmpty() || L.Tenler.IsEmpty() || L.Irisler.IsEmpty()) return S;

	const FYuzKaydi& Y = Yuzler[Rastgele.RandRange(0, Yuzler.Num() - 1)];
	S.Yuz = Y.Ad;
	if (!Y.Sakallar.IsEmpty()) S.Sakal = Biri(Y.Sakallar, Rastgele);
	S.Ten = L.Tenler[Rastgele.RandRange(0, L.Tenler.Num() - 1)];
	S.Sac = K.Saclar[Rastgele.RandRange(0, K.Saclar.Num() - 1)];
	S.SakalRengi = K.Sakallar.IsEmpty() ? S.Sac : K.Sakallar[Rastgele.RandRange(0, K.Sakallar.Num() - 1)];
	S.Iris = Biri(L.Irisler, Rastgele);
	// Sakallı kişinin yanağında tıraş gölgesi belirgindir
	S.Kirli = bKadin ? 0.f : S.Sakal.IsEmpty() || S.Sakal == TEXT("biyik") || S.Sakal == TEXT("pala") ? Arada(K.Kirli, Rastgele) : 1.f;
	S.Boy = Arada(K.Boy, Rastgele);
	S.Yapi = S.Yas == EYas::Cocuk ? 1.f : Arada(L.Yapi, Rastgele);
	return S;
}

FYuzSecimi Yuz::Oku(const FJsonObject& Kayit)
{
	using namespace YuzIci;
	FYuzSecimi S;
	auto RenkOku = [&Kayit](const TCHAR* Alan, FLinearColor& R)
	{
		FString Onaltilik;
		if (Kayit.TryGetStringField(Alan, Onaltilik)) R = FLinearColor(FColor::FromHex(Onaltilik));
	};
	Kayit.TryGetStringField(TEXT("yuz"), S.Yuz);
	Kayit.TryGetStringField(TEXT("sakal"), S.Sakal);
	FString Yas;
	if (Kayit.TryGetStringField(TEXT("yas"), Yas))
	{
		for (int32 y = 0; y < 4; ++y)
		{
			if (Yas == YasAdlari[y]) S.Yas = EYas(y + int32(EYas::Cocuk));
		}
	}
	RenkOku(TEXT("ten"), S.Ten);
	S.Ten *= Liste().TenGucu;
	RenkOku(TEXT("sac"), S.Sac);
	S.SakalRengi = S.Sac;
	RenkOku(TEXT("sakalRengi"), S.SakalRengi);
	RenkOku(TEXT("iris"), S.Iris);
	Kayit.TryGetNumberField(TEXT("kirli"), S.Kirli);
	Kayit.TryGetNumberField(TEXT("boy"), S.Boy);
	Kayit.TryGetNumberField(TEXT("yapi"), S.Yapi);
	return S;
}

TArray<FString> Yuz::Modeller()
{
	TArray<FString> M;
	for (const YuzIci::FYasKaydi& K : YuzIci::Liste().Yaslar)
	{
		for (const TArray<YuzIci::FYuzKaydi>& Yuzler : K.Yuzler)
		{
			for (const YuzIci::FYuzKaydi& Y : Yuzler)
			{
				M.AddUnique(Y.Ad);
				for (const auto& S : Y.Sakallar)
				{
					if (!S.Key.IsEmpty()) M.AddUnique(FString::Printf(TEXT("sakal_%s_%s"), *Y.Ad.RightChop(6), *S.Key));
				}
			}
		}
	}
	return M;
}

FString Yuz::ModelYolu(const FString& Ad)
{
	return FString::Printf(TEXT("%s/%s.%s"), *YuzIci::Liste().Klasor, *Ad, *Ad);
}

bool Yuz::Parcasi(const FString& Model)
{
	return Model.StartsWith(TEXT("yuz_")) || Model.StartsWith(TEXT("sakal_"));
}

void Yuz::ElleriBoya(AActor& Kisi, bool bKadin)
{
	using namespace YuzIci;
	TArray<USkeletalMeshComponent*> Parcalar;
	Kisi.GetComponents(Parcalar);
	USkeletalMeshComponent* const* Yuzu = Parcalar.FindByPredicate([](const USkeletalMeshComponent* B) { return B->GetSkeletalMeshAsset() && B->GetSkeletalMeshAsset()->GetName().StartsWith(TEXT("yuz_")); });
	UMaterialInterface* ElTeni = Yuzu ? LoadObject<UMaterialInterface>(nullptr, *ModelYolu(FString::Printf(TEXT("MI_TenEl_%s"), CinsAdlari[bKadin ? 1 : 0]))) : nullptr;
	if (!ElTeni) return;
	const TArray<float>& Veri = (*Yuzu)->GetCustomPrimitiveData().Data;
	if (Veri.Num() < 3) return;
	for (USkeletalMeshComponent* B : Parcalar)
	{
		for (int32 i = 0; i < B->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = B->GetMaterial(i);
			if (!M || !(M->GetName().Contains(TEXT("Superhero")) || M->GetName().StartsWith(TEXT("MI_TenEl")))) continue;
			B->SetMaterial(i, ElTeni);
			RenkYaz(*B, ElTeniYeri, FLinearColor(Veri[0], Veri[1], Veri[2]));
		}
	}
}

bool Yuz::Tak(AActor& Kisi, USkeletalMeshComponent& Govde, bool bKadin, const FYuzSecimi& Secim)
{
	using namespace YuzIci;
	if (Secim.Yuz.IsEmpty()) return false;
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *ModelYolu(Secim.Yuz));
	// Model adı: yuz_e_olgun1 -> sakal_olgun1_kisa
	USkeletalMesh* Sakal = Secim.Sakal.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *ModelYolu(FString::Printf(TEXT("sakal_%s_%s"), *Secim.Yuz.RightChop(6), *Secim.Sakal)));
	if (!Model || (!Sakal && !Secim.Sakal.IsEmpty())) return false;

	TArray<USkeletalMeshComponent*> Parcalar;
	Kisi.GetComponents(Parcalar);
	USkeletalMeshComponent* Yuzu = nullptr;
	TArray<USkeletalMeshComponent*> Bos;
	for (USkeletalMeshComponent* B : Parcalar)
	{
		const USkeletalMesh* M = B->GetSkeletalMeshAsset();
		if (!M || (B != &Govde && B->LeaderPoseComponent.Get() != &Govde)) continue;
		const FString Ad = M->GetName();
		if (Ad == TEXT("Skin") || Ad.StartsWith(TEXT("yuz_"))) Yuzu = B;
		else if (Ad == TEXT("Eyes") || Ad == TEXT("Brows") || Ad.StartsWith(TEXT("sakal_")) || (!bKadin && Ad.StartsWith(TEXT("Hair")))) Bos.Add(B);
	}
	if (!Yuzu) return false;

	auto Koy = [&Govde, &Secim](USkeletalMeshComponent& B, USkeletalMesh* M, const FLinearColor& Kil)
	{
		B.EmptyOverrideMaterials();
		B.SetSkeletalMesh(M);
		B.SetLeaderPoseComponent(&Govde);
		B.bUseAttachParentBound = true;
		B.SetCullDistance(0.f);
		RenkYaz(B, 0, Secim.Ten);
		B.SetCustomPrimitiveDataFloat(3, Secim.Kirli);
		RenkYaz(B, 4, Kil);
		RenkYaz(B, 8, Secim.SakalRengi);
		RenkYaz(B, 12, Secim.Iris);
	};
	Koy(*Yuzu, Model, Secim.Sac);
	if (Sakal)
	{
		if (Bos.IsEmpty())
		{
			USkeletalMeshComponent* B = NewObject<USkeletalMeshComponent>(&Kisi, NAME_None, RF_Transient);
			B->SetupAttachment(&Govde);
			B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			B->RegisterComponent();
			Bos.Add(B);
		}
		USkeletalMeshComponent* B = Bos.Pop();
		Koy(*B, Sakal, Secim.SakalRengi);
		B->SetCastShadow(Secim.Sakal == TEXT("uzun") || Secim.Sakal == TEXT("gur"));
	}
	for (USkeletalMeshComponent* B : Bos) B->SetSkeletalMesh(nullptr);

	ElleriBoya(Kisi, bKadin);
	UBeden::Ver(Kisi, Govde, Secim.Yas, Secim.Yapi);
	return true;
}

int32 UBeden::Kemik(const FReferenceSkeleton& Iskelet, const TCHAR* Ad)
{
	for (int32 i = 0; i < Iskelet.GetNum(); ++i)
	{
		const FString Adi = Iskelet.GetBoneName(i).ToString();
		if (Adi == Ad || Adi.StartsWith(FString(Ad) + TEXT("_"))) return i;
	}
	return INDEX_NONE;
}

UBeden* UBeden::Ver(AActor& Kisi, USkeletalMeshComponent& Govde, EYas Yas, float Yapi)
{
	if (UBeden* Eski = Kisi.FindComponentByClass<UBeden>()) Eski->DestroyComponent();
	const USkeletalMesh* Model = Govde.GetSkeletalMeshAsset();
	if (!Model) return nullptr;
	const FReferenceSkeleton& Iskelet = Model->GetRefSkeleton();
	const int32 Sirti = Kemik(Iskelet, TEXT("spine_02")), Boynu = Kemik(Iskelet, TEXT("neck_01")), Basi = Kemik(Iskelet, TEXT("Head"));
	const int32 Kollar[] = { Kemik(Iskelet, TEXT("upperarm_l")), Kemik(Iskelet, TEXT("upperarm_r")) };
	if (Sirti == INDEX_NONE || Boynu == INDEX_NONE || Basi == INDEX_NONE || Kollar[0] == INDEX_NONE || Kollar[1] == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: yaşın duruşu için gereken kemikler yok"), *Model->GetName());
		return nullptr;
	}

	UBeden* B = NewObject<UBeden>(&Kisi, NAME_None, RF_Transient);
	B->Mesh = &Govde;
	B->Sirt = Sirti;
	B->Boyun = Boynu;
	B->Bas = Basi;
	B->GovdeEni = Yapi;
	if (Yas == EYas::Cocuk)
	{
		B->BasBoyu = 1.22f;
		B->GovdeEni = 0.90f;
		B->Omuz = 3.2f;
		B->KisaBoyun = 3.5f;
	}
	else if (Yas == EYas::Yasli)
	{
		B->Kambur = 9.f;
	}

	auto Altinda = [&Iskelet](int32 Kemik, int32 Ust) { return Kemik == Ust || Iskelet.BoneIsChildOf(Kemik, Ust); };
	B->Rol.SetNum(Iskelet.GetNum());
	for (int32 i = 0; i < Iskelet.GetNum(); ++i)
	{
		FKemik& K = B->Rol[i];
		const FString Ad = Iskelet.GetBoneName(i).ToString();
		// Modelin sağı -X'tir
		K.Kol = Altinda(i, Kollar[0]) ? 1 : Altinda(i, Kollar[1]) ? -1 : 0;
		K.bGovde = Ad == TEXT("pelvis") || Ad.StartsWith(TEXT("spine"));
		K.bSirt = Altinda(i, B->Sirt);
		K.bBas = Altinda(i, B->Bas);
	}
	B->RegisterComponent();
	B->Bag = Govde.RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(B, &UBeden::HareketBitti));
	return B;
}

void UBeden::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	if (Mesh && Bag.IsValid()) Mesh->UnregisterOnBoneTransformsFinalizedDelegate(Bag);
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UBeden::HareketBitti()
{
	if (!Mesh) return;
	// Az önce hesaplanan duruş yerinde değişir (UEldekiEsya ile aynı yol): kıyafet ve yüz bu tamponu okur
	Uygula(const_cast<TArray<FTransform>&>(Mesh->GetComponentSpaceTransforms()));
	Ardindan.ExecuteIfBound();
}

void UBeden::Uygula(TArray<FTransform>& Kemikler) const
{
	if (Kemikler.Num() != Rol.Num()) return;
	// Model +Y'ye bakar: öne eğilmek X çevresinde eksi dönüştür
	const FQuat Egim(FVector::XAxisVector, FMath::DegreesToRadians(-Kambur));
	const FQuat Kalkis(FVector::XAxisVector, FMath::DegreesToRadians(Kambur * 0.8f));
	if (Kambur != 0.f)
	{
		const FVector Merkez = Kemikler[Sirt].GetLocation();
		for (int32 i = 0; i < Rol.Num(); ++i)
		{
			if (!Rol[i].bSirt) continue;
			Kemikler[i].SetLocation(Merkez + Egim.RotateVector(Kemikler[i].GetLocation() - Merkez));
			Kemikler[i].SetRotation(Egim * Kemikler[i].GetRotation());
		}
		// Kollar sırtla öne savrulmaz, başı yine karşıya bakar
		for (int32 Yan : { 1, -1 })
		{
			const int32 Omuzu = Rol.IndexOfByPredicate([Yan](const FKemik& K) { return K.Kol == Yan; });
			const FVector O = Kemikler[Omuzu].GetLocation();
			for (int32 i = 0; i < Rol.Num(); ++i)
			{
				if (Rol[i].Kol != Yan) continue;
				Kemikler[i].SetLocation(O + Egim.Inverse().RotateVector(Kemikler[i].GetLocation() - O));
				Kemikler[i].SetRotation(Egim.Inverse() * Kemikler[i].GetRotation());
			}
		}
		const FVector B = Kemikler[Bas].GetLocation();
		for (int32 i = 0; i < Rol.Num(); ++i)
		{
			if (!Rol[i].bBas) continue;
			Kemikler[i].SetLocation(B + Kalkis.RotateVector(Kemikler[i].GetLocation() - B));
			Kemikler[i].SetRotation(Kalkis * Kemikler[i].GetRotation());
		}
	}
	if (Omuz != 0.f)
	{
		// Omuz başlarını birleştiren doğru boyunca içeri
		const int32 Sol = Rol.IndexOfByPredicate([](const FKemik& K) { return K.Kol == 1; });
		const int32 Sag = Rol.IndexOfByPredicate([](const FKemik& K) { return K.Kol == -1; });
		const FVector Yon = (Kemikler[Sag].GetLocation() - Kemikler[Sol].GetLocation()).GetSafeNormal();
		for (int32 i = 0; i < Rol.Num(); ++i)
		{
			if (Rol[i].Kol != 0) Kemikler[i].AddToTranslation(Yon * (Omuz * Rol[i].Kol));
		}
	}
	if (KisaBoyun != 0.f)
	{
		const FVector Asagi = (Kemikler[Boyun].GetLocation() - Kemikler[Bas].GetLocation()).GetSafeNormal() * KisaBoyun;
		for (int32 i = 0; i < Rol.Num(); ++i)
		{
			if (Rol[i].bBas) Kemikler[i].AddToTranslation(Asagi);
		}
	}
	const FVector BasYeri = Kemikler[Bas].GetLocation();
	for (int32 i = 0; i < Rol.Num(); ++i)
	{
		if (Rol[i].bGovde && GovdeEni != 1.f) Kemikler[i].MultiplyScale3D(FVector(GovdeEni));
		if (Rol[i].bBas && BasBoyu != 1.f)
		{
			Kemikler[i].SetLocation(BasYeri + (Kemikler[i].GetLocation() - BasYeri) * BasBoyu);
			Kemikler[i].MultiplyScale3D(FVector(BasBoyu));
		}
	}
}
