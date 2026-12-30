#include "GunlukHayat.h"

#include "Algo/MinElement.h"
#include "Algo/Reverse.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Errands.h"
#include "EtkilesimliNesneler.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GunDongusu.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "HalkKarakteri.h"
#include "PhysicsEngine/BodySetup.h"
#include "PlanData.h"

DEFINE_LOG_CATEGORY_STATIC(LogHayat, Log, All);

// Adlı: dosyaya özel adlar, modül tek parça derlenince başka dosyadakilerle karışmasın
namespace HayatAyari
{
	/** Bundan yakındakiler kendi ayağıyla (CharacterMovement) yürür, uzaktakiler yol üstünde ilerletilir (cm). */
	constexpr double YayanUzaklik = 3500.0;
	/** Uzaktakiler bu aralıkla (sn) ilerler; görünen ama uzakta olan her karede. */
	constexpr float SeyrekAralik = 0.25f;
	/** Birinin kapıda belirip kaybolduğu bundan yakından görülmesin (cm). */
	constexpr double GorulmeUzakligi = 2500.0;
	constexpr double EsyaUzakligi = 9000.0;
	/** Yol aramaya bir karede ayrılan süre (sn). */
#if PLATFORM_ANDROID || PLATFORM_IOS
	constexpr double YolButcesi = 0.0003;
#else
	constexpr double YolButcesi = 0.0006;
#endif

	FLinearColor Renk(const FJsonObject& O, const TCHAR* Alan, const FLinearColor& Yoksa)
	{
		const TArray<TSharedPtr<FJsonValue>>* D = nullptr;
		if (!O.TryGetArrayField(Alan, D) || D->Num() < 3) return Yoksa;
		return FLinearColor((*D)[0]->AsNumber(), (*D)[1]->AsNumber(), (*D)[2]->AsNumber());
	}

	double Sayi(const FJsonObject& O, const TCHAR* Alan, double Yoksa = 0.0)
	{
		double S = Yoksa;
		O.TryGetNumberField(Alan, S);
		return S;
	}

	/** Bir noktaya göre öne ve sağa metre, derece dönüş. */
	FTransform Goreli(const FJsonObject& O, const FTransform& Neye)
	{
		return FTransform(FRotator(0, Sayi(O, TEXT("yon")), 0), FVector(Sayi(O, TEXT("on")), Sayi(O, TEXT("sag")), Sayi(O, TEXT("yukari"))) * 100.0) * Neye;
	}

	TAutoConsoleVariable<int32> Acik(TEXT("newroz.Hayat"), 1, TEXT("Halkın günlük hayatı: 0 kapatır, halk eskisi gibi bulunduğu yerde dolaşır (oyun açılırken okunur)"));

	/** Karakter modelinin ve eşyaların önü +Y, duruşun önü +X. */
	const FTransform ModelDonusu(FRotator(0, -90, 0));

	const FLinearColor Kiyafetler[] = { FLinearColor(1.f, 1.f, 1.f), FLinearColor(0.62f, 0.50f, 0.42f), FLinearColor(0.55f, 0.66f, 0.72f), FLinearColor(0.78f, 0.60f, 0.38f), FLinearColor(0.58f, 0.62f, 0.45f), FLinearColor(0.72f, 0.42f, 0.36f) };
	const FLinearColor Saclar[] = { FLinearColor(0.012f, 0.009f, 0.008f), FLinearColor(0.020f, 0.012f, 0.008f), FLinearColor(0.045f, 0.024f, 0.013f), FLinearColor(0.09f, 0.05f, 0.028f), FLinearColor(0.30f, 0.29f, 0.28f) };

	/** Aktarırken bazı kemiklerin adına özet eklenmiş (hand_r_5f0c...); alet doğru kemiğe bağlansın. */
	FName KemikAdi(const USkeletalMeshComponent& Govde, FName Kemik)
	{
		if (Govde.GetBoneIndex(Kemik) != INDEX_NONE) return Kemik;
		const FString Bas = Kemik.ToString() + TEXT("_");
		for (int32 i = 0; i < Govde.GetNumBones(); ++i)
		{
			const FString Ad = Govde.GetBoneName(i).ToString();
			if (Ad.StartsWith(Bas) && Ad.Len() == Bas.Len() + 32) return Govde.GetBoneName(i);
		}
		return Kemik;
	}

	double KapsulYarisi(const AHalkKarakteri& H) { return H.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }
}

// ---------------------------------------------------------------- Sahne eşyaları

AHayatSahnesi::AHayatSahnesi()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
}

UStaticMeshComponent* AHayatSahnesi::EsyaKoy(const FString& Ad, const FTransform& Durus)
{
	UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Hayat/%s.%s"), *Ad, *Ad), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Model)
	{
		UE_LOG(LogHayat, Warning, TEXT("Eşya yok: %s (Araclar/hayat_aktar.py çalıştırıldı mı?)"), *Ad);
		return nullptr;
	}
	UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
	P->SetupAttachment(RootComponent);
	P->SetStaticMesh(Model);
	P->SetWorldTransform(HayatAyari::ModelDonusu * Durus);
	// Yalnız içinden geçilemeyecek büyük eşyaların çarpışma kutusu var
	const bool bKati = Model->GetBodySetup() && Model->GetBodySetup()->AggGeom.GetElementCount() > 0;
	if (bKati)
	{
		P->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		P->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	else P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	P->SetCullDistance(HayatAyari::EsyaUzakligi);
	P->RegisterComponent();
	return P;
}

// ---------------------------------------------------------------- Kurulum

bool UGunlukHayat::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UGunlukHayat::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGunlukHayat, STATGROUP_Tickables);
}

void UGunlukHayat::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	bKuruldu = false;
	Gecen = 0.f;
}

void UGunlukHayat::Deinitialize()
{
	Kisiler.Reset();
	Duraklar.Reset();
	Isiklar.Reset();
	Ag.Reset();
	Super::Deinitialize();
}

UGunlukHayat::FAnlar UGunlukHayat::AnlariOku(const TArray<TSharedPtr<FJsonValue>>* Satirlar)
{
	FAnlar A;
	if (Satirlar)
	{
		for (const TSharedPtr<FJsonValue>& S : *Satirlar)
		{
			const TArray<TSharedPtr<FJsonValue>>& C = S->AsArray();
			if (C.Num() == 2) A.Add(FVector2f(C[0]->AsNumber(), C[1]->AsNumber()));
		}
	}
	return A;
}

bool UGunlukHayat::AnInda(const FAnlar& Anlar, float An)
{
	return Anlar.IsEmpty() || Anlar.ContainsByPredicate([An](const FVector2f& A) { return An >= A.X && An <= A.Y; });
}

UGunlukHayat::FProgram UGunlukHayat::ProgramOku(const TArray<TSharedPtr<FJsonValue>>& Satirlar)
{
	FProgram P;
	for (const TSharedPtr<FJsonValue>& S : Satirlar)
	{
		const TArray<TSharedPtr<FJsonValue>>& C = S->AsArray();
		if (C.Num() == 2) P.Add({ static_cast<float>(C[0]->AsNumber()), FName(*C[1]->AsString()) });
	}
	P.Sort([](const FSaat& A, const FSaat& B) { return A.Saat < B.Saat; });
	return P;
}

void UGunlukHayat::Kur(UWorld& Dunya)
{
	if (HayatAyari::Acik.GetValueOnGameThread() == 0) return;
	const TSharedPtr<FJsonObject> Veri = PlanData::Read(TEXT("hayat.json"));
	const TSharedPtr<FJsonObject> Alet = PlanData::Read(TEXT("hayat_aletler.json"));
	const TSharedPtr<FJsonObject> Harita = PlanData::Read(TEXT("harita.json"));
	// Yalnız Sur İçi'nde: başka haritalarda bu yerler yok
	if (!Veri || !Harita || !Dunya.GetSubsystem<UGunDongusu>() || !Dunya.GetSubsystem<UGunDongusu>()->Etkin())
	{
		UE_LOG(LogHayat, Log, TEXT("Günlük hayat kapalı: hayat.json ya da güneş yok"));
		return;
	}
	Ag = MakeUnique<FSokakAgi>(Dunya);
	for (TActorIterator<AHanKapisi> It(&Dunya); It; ++It) Kapilar.Add(*It);

	const TSharedPtr<FJsonObject>* Anlar = nullptr;
	if (Veri->TryGetObjectField(TEXT("aletAnlari"), Anlar))
	{
		for (const auto& A : (*Anlar)->Values) AletAnlari.Add(FString(A.Key), AnlariOku(&A.Value->AsArray()));
	}
	if (Alet)
	{
		for (const auto& Klip : Alet->Values)
		{
			for (const auto& A : Klip.Value->AsObject()->Values)
			{
				const FJsonObject& O = *A.Value->AsObject();
				const TArray<TSharedPtr<FJsonValue>>& P = O.GetArrayField(TEXT("yer"));
				const TArray<TSharedPtr<FJsonValue>>& Q = O.GetArrayField(TEXT("q"));
				FAlet Yeni;
				Yeni.Model = FString(A.Key);
				Yeni.Kemik = FName(*O.GetStringField(TEXT("kemik")));
				Yeni.Yer = FTransform(FQuat(Q[0]->AsNumber(), Q[1]->AsNumber(), Q[2]->AsNumber(), Q[3]->AsNumber()).GetNormalized(), FVector(P[0]->AsNumber(), P[1]->AsNumber(), P[2]->AsNumber()));
				if (const FAnlar* Z = AletAnlari.Find(Yeni.Model)) Yeni.Anlar = *Z;
				Aletler.FindOrAdd(FString(Klip.Key)).Add(MoveTemp(Yeni));
			}
		}
	}

	auto Nokta = [&Dunya](const TArray<TSharedPtr<FJsonValue>>& C)
	{
		FVector P(C[0]->AsNumber() * 100.0, C[1]->AsNumber() * 100.0, C.Num() > 3 ? C[3]->AsNumber() * 100.0 : 0.0);
		FSokakAgi::ZeminBul(Dunya, P);
		return P;
	};
	const TSharedPtr<FJsonObject>* Alan = nullptr;
	if (Veri->TryGetObjectField(TEXT("mekanlar"), Alan))
	{
		for (const auto& M : (*Alan)->Values)
		{
			const FJsonObject& O = *M.Value->AsObject();
			FMekan Yeni;
			for (const TSharedPtr<FJsonValue>& A : O.GetArrayField(TEXT("alanlar")))
			{
				const TArray<TSharedPtr<FJsonValue>>& C = A->AsArray();
				Yeni.Alanlar.Add({ Nokta(C), static_cast<float>(C[2]->AsNumber() * 100.0) });
			}
			const TArray<TSharedPtr<FJsonValue>>* B = nullptr;
			if (O.TryGetArrayField(TEXT("bekleme"), B) && B->Num() == 2) Yeni.Bekleme = FVector2f((*B)[0]->AsNumber(), (*B)[1]->AsNumber());
			Yeni.Oturan = HayatAyari::Sayi(O, TEXT("oturan"));
			if (!Yeni.Alanlar.IsEmpty()) Mekanlar.Add(FName(*FString(M.Key)), MoveTemp(Yeni));
		}
	}
	if (Veri->TryGetObjectField(TEXT("programlar"), Alan))
	{
		for (const auto& P : (*Alan)->Values) Programlar.Add(FName(*FString(P.Key)), ProgramOku(P.Value->AsArray()));
	}
	for (const TSharedPtr<FJsonValue>& E : Veri->GetArrayField(TEXT("evler"))) Evler.Add(Nokta(E->AsArray()));

	SahneleriKur(Dunya, *Veri);
	KisileriKur(Dunya, *Veri);
	HalkiAl(Dunya, *Veri);
	HemenYerles();
	UE_LOG(LogHayat, Log, TEXT("%d kişi, %d sahne, %d durak, %d ev; saat %.1f, dışarıda %d kişi"), Kisiler.Num(), Sahneler.Num(), Duraklar.Num(), Evler.Num(), Saat(), DisardaKac());
}

void UGunlukHayat::SahneleriKur(UWorld& Dunya, const FJsonObject& Veri)
{
	using namespace HayatAyari;
	for (const TSharedPtr<FJsonValue>& V : Veri.GetArrayField(TEXT("sahneler")))
	{
		const FJsonObject& S = *V->AsObject();
		const FString Ad = S.GetStringField(TEXT("ad"));
		FVector Yer = PlanData::Point(S, Sayi(S, TEXT("y")));
		if (!FSokakAgi::ZeminBul(Dunya, Yer))
		{
			UE_LOG(LogHayat, Warning, TEXT("%s: zemin yok, sahne kurulmadı"), *Ad);
			continue;
		}
		const FTransform Kok(FRotator(0, Sayi(S, TEXT("yon")), 0), Yer);
		Sahneler.Add(FName(*Ad), Kok);
		FActorSpawnParameters P;
		P.ObjectFlags |= RF_Transient;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AHayatSahnesi* Sahne = Dunya.SpawnActor<AHayatSahnesi>(AHayatSahnesi::StaticClass(), FTransform(Yer), P);
		if (!Sahne) continue;

		const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
		if (S.TryGetArrayField(TEXT("esyalar"), Liste))
		{
			for (const TSharedPtr<FJsonValue>& E : *Liste) Sahne->EsyaKoy(E->AsObject()->GetStringField(TEXT("ad")), Goreli(*E->AsObject(), Kok));
		}
		if (S.TryGetArrayField(TEXT("isiklar"), Liste))
		{
			for (const TSharedPtr<FJsonValue>& I : *Liste)
			{
				const FJsonObject& O = *I->AsObject();
				UPointLightComponent* L = NewObject<UPointLightComponent>(Sahne);
				L->SetupAttachment(Sahne->GetRootComponent());
				L->SetWorldLocation(Goreli(O, Kok).GetLocation());
				L->SetIntensityUnits(ELightUnits::Candelas);
				L->SetIntensity(0.f);
				L->SetLightColor(Renk(O, TEXT("renk"), FLinearColor(1.f, 0.55f, 0.22f)));
				L->SetAttenuationRadius(Sayi(O, TEXT("yaricap"), 5.0) * 100.0);
				L->SetSourceRadius(4.f);
				L->SetCastShadows(false);
				L->MaxDrawDistance = 6000.f;
				L->MaxDistanceFadeRange = 1000.f;
				L->RegisterComponent();
				FIsik Yeni;
				Yeni.Isik = L;
				Yeni.Siddet = Sayi(O, TEXT("siddet"), 8.0);
				O.TryGetBoolField(TEXT("gece"), Yeni.bGece);
				Yeni.Evre = FMath::FRand() * 10.f;
				Isiklar.Add(Yeni);
			}
		}
		for (const TSharedPtr<FJsonValue>& DV : S.GetArrayField(TEXT("duraklar")))
		{
			const FJsonObject& O = *DV->AsObject();
			FDurak D;
			D.Ad = FName(*(Ad + TEXT(".") + O.GetStringField(TEXT("ad"))));
			D.Yer = Goreli(O, Kok);
			FVector Ayak = D.Yer.GetLocation();
			if (FSokakAgi::ZeminBul(Dunya, Ayak)) D.Yer.SetLocation(Ayak);
			D.Klip = O.GetStringField(TEXT("klip"));
			D.Evre = Sayi(O, TEXT("evre"));
			if (O.TryGetArrayField(TEXT("esyalar"), Liste))
			{
				for (const TSharedPtr<FJsonValue>& E : *Liste) Sahne->EsyaKoy(E->AsString(), D.Yer);
			}
			if (O.TryGetArrayField(TEXT("zamanli"), Liste))
			{
				for (const TSharedPtr<FJsonValue>& E : *Liste)
				{
					const FJsonObject& Z = *E->AsObject();
					FDurak::FZamanli Yeni;
					UStaticMeshComponent* Parca = Sahne->EsyaKoy(Z.GetStringField(TEXT("ad")), FTransform(FVector(Sayi(Z, TEXT("on")), Sayi(Z, TEXT("sag")), Sayi(Z, TEXT("yukari"))) * 100.0) * D.Yer);
					const TArray<TSharedPtr<FJsonValue>>* An = nullptr;
					Z.TryGetArrayField(TEXT("an"), An);
					Yeni.Anlar = AnlariOku(An);
					Yeni.Parca = Parca;
					if (Parca) Parca->SetVisibility(false);
					D.Zamanli.Add(Yeni);
				}
			}
			if (O.TryGetArrayField(TEXT("merdiven"), Liste))
			{
				for (const TSharedPtr<FJsonValue>& M : *Liste)
				{
					const TArray<TSharedPtr<FJsonValue>>& C = M->AsArray();
					D.Merdiven.Add(FVector(C[0]->AsNumber(), C[1]->AsNumber(), C[2]->AsNumber()) * 100.0);
				}
			}
			Duraklar.Add(MoveTemp(D));
		}
	}
	// Eşyalar yerine kondu: her durağa yürünerek nereden varılacağı şimdi aranabilir
	for (FDurak& D : Duraklar)
	{
		D.Yaklasma = D.Merdiven.IsEmpty() ? D.Yer.GetLocation() : D.Merdiven[0];
		if (!Ag->EnYakin(D.Yaklasma, 300.0, 400)) UE_LOG(LogHayat, Warning, TEXT("%s: yanında durulacak yer yok"), *D.Ad.ToString());
	}
}

void UGunlukHayat::EviSec(FKisi& K)
{
	// Eşiğin ya da sekinin ardında kalan daracık yer seçilmesin, oradan sokağa yol çıkmıyor
	if (!Ag->EnYakin(K.Ev, 400.0, 400)) UE_LOG(LogHayat, Warning, TEXT("(%.1f, %.1f): evin önünde durulacak yer yok"), K.Ev.X / 100, K.Ev.Y / 100);
}

void UGunlukHayat::KisileriKur(UWorld& Dunya, const FJsonObject& Veri)
{
	using namespace HayatAyari;
	for (const TSharedPtr<FJsonValue>& V : Veri.GetArrayField(TEXT("kisiler")))
	{
		const FJsonObject& O = *V->AsObject();
		FKisi K;
		K.Program = ProgramOku(O.GetArrayField(TEXT("program")));
		const FString Kit = O.GetStringField(TEXT("kit"));
		const TArray<TSharedPtr<FJsonValue>>& Ev = O.GetArrayField(TEXT("ev"));
		K.Ev = FVector(Ev[0]->AsNumber() * 100.0, Ev[1]->AsNumber() * 100.0, 0.0);
		EviSec(K);
		const double Boy = Sayi(O, TEXT("boy"), 1.0);
		const FTransform Yer(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), K.Ev + FVector(0, 0, 92.0 * Boy), FVector(Boy));
		AHalkKarakteri* H = Dunya.SpawnActorDeferred<AHalkKarakteri>(AHalkKarakteri::StaticClass(), Yer, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!H) continue;
		const TCHAR* Klasor = Kit == TEXT("kawa") ? TEXT("Kawa") : Kit == TEXT("halk_kadin") ? TEXT("HalkKadin") : Kit == TEXT("halk_ranger") ? TEXT("HalkRanger") : TEXT("HalkErkek");
		H->Kit = FString::Printf(TEXT("/Game/Karakterler/%s/%s"), Klasor, *Kit);
		H->bKadin = Kit == TEXT("halk_kadin");
		O.TryGetStringField(TEXT("tarz"), H->Tarz);
		H->YurumeHizi = Sayi(O, TEXT("hiz"), 140.0);
		H->FinishSpawning(Yer);
		H->Boya(Renk(O, TEXT("kiyafet"), Kiyafetler[0]), Renk(O, TEXT("sac"), Saclar[0]));
		K.Halk = H;
		K.Kayma = FMath::FRandRange(-0.08f, 0.08f);
		Kisiler.Add(MoveTemp(K));
	}
}

void UGunlukHayat::HalkiAl(UWorld& Dunya, const FJsonObject& Veri)
{
	using namespace HayatAyari;
	if (Evler.IsEmpty()) return;
	TArray<FName> Cesitler;
	for (const TSharedPtr<FJsonValue>& C : Veri.GetArrayField(TEXT("halk"))) Cesitler.Add(FName(*C->AsString()));
	if (Cesitler.IsEmpty()) return;
	// Deri ustası, şenlikçiler gibi kendi işi olanlar bu düzene girmez
	int32 Sira = 0;
	TArray<int32> EvdeKac;
	EvdeKac.Init(0, Evler.Num());
	for (TActorIterator<AHalkKarakteri> It(&Dunya); It; ++It)
	{
		AHalkKarakteri* H = *It;
		if (H->GetClass() != AHalkKarakteri::StaticClass() || Kisiler.ContainsByPredicate([H](const FKisi& K) { return K.Halk == H; })) continue;
		FKisi K;
		K.Halk = H;
		if (const FProgram* P = Programlar.Find(Cesitler[Sira % Cesitler.Num()])) K.Program = *P;
		// Yakın evlerden az kalabalık olanı: herkes aynı avluya doluşmasın
		int32 EnIyi = 0;
		double Puan = TNumericLimits<double>::Max();
		for (int32 i = 0; i < Evler.Num(); ++i)
		{
			const double Yeni = FVector::Dist2D(Evler[i], H->GetActorLocation()) + EvdeKac[i] * 1500.0;
			if (Yeni < Puan) { Puan = Yeni; EnIyi = i; }
		}
		++EvdeKac[EnIyi];
		K.Ev = Evler[EnIyi] + FRotator(0, EvdeKac[EnIyi] * 137, 0).Vector() * 60.0;
		EviSec(K);
		K.Kayma = FMath::FRandRange(-0.45f, 0.45f);
		H->YurumeHizi = FMath::FRandRange(122.f, 152.f);
		H->GetCharacterMovement()->MaxWalkSpeed = H->YurumeHizi;
		H->Boya(Kiyafetler[(Sira * 5 + 2) % UE_ARRAY_COUNT(Kiyafetler)], Saclar[(Sira * 3 + 1) % UE_ARRAY_COUNT(Saclar)]);
		Kisiler.Add(MoveTemp(K));
		++Sira;
	}
	for (FKisi& K : Kisiler)
	{
		AHalkKarakteri* H = K.Halk.Get();
		if (!H) continue;
		H->RutineBasla();
		// Görünmeyenin kemikleri hesaplanmaz, uzaktakininki seyrek hesaplanır
		TArray<USkeletalMeshComponent*> Parcalar;
		H->GetComponents(Parcalar);
		for (USkeletalMeshComponent* P : Parcalar)
		{
			P->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
			P->bEnableUpdateRateOptimizations = true;
		}
	}
}

// ---------------------------------------------------------------- Program

float UGunlukHayat::Saat() const
{
	const UGunDongusu* G = GetWorld()->GetSubsystem<UGunDongusu>();
	return G ? G->Saat() : 10.f;
}

FName UGunlukHayat::ProgramdaNe(const FKisi& K, float S) const
{
	if (K.Program.IsEmpty()) return FName(TEXT("ev"));
	S = FMath::Fmod(S + K.Kayma + 24.f, 24.f);
	// Günün ilk satırından önce hâlâ dünün son satırı geçerli
	FName Ne = K.Program.Last().Hedef;
	for (const FSaat& P : K.Program)
	{
		if (P.Saat > S) break;
		Ne = P.Hedef;
	}
	return Ne;
}

int32 UGunlukHayat::DurakBul(FName Ad) const
{
	return Duraklar.IndexOfByPredicate([Ad](const FDurak& D) { return D.Ad == Ad; });
}

bool UGunlukHayat::SahneYeri(FName Ad, FTransform& Yer) const
{
	const FTransform* S = Sahneler.Find(Ad);
	if (S) Yer = *S;
	return S != nullptr;
}

int32 UGunlukHayat::DisardaKac() const
{
	int32 N = 0;
	for (const FKisi& K : Kisiler) N += K.Halk.IsValid() && !K.Halk->Evde();
	return N;
}

float UGunlukHayat::YariBoy(const AHalkKarakteri& H)
{
	return HayatAyari::KapsulYarisi(H);
}

float UGunlukHayat::HareketSuresi(const FKisi& K, const FString& Klip) const
{
	AHalkKarakteri* H = K.Halk.Get();
	const UAnimSequence* A = H ? H->Anim(*Klip) : nullptr;
	return A ? A->GetPlayLength() : 0.f;
}

bool UGunlukHayat::Yakininda(const FKisi& K, const FVector& Yer, double Uzak)
{
	const AHalkKarakteri* H = K.Halk.Get();
	if (!H || H->Evde()) return false;
	// Yoldaki, bulunduğu yeri değil gideceği yeri tutar
	const bool bYolda = K.Faz == EFaz::Yuru || K.Faz == EFaz::YolBekle;
	return FVector::Dist2D(bYolda ? K.Nereye : H->GetActorLocation(), Yer) < Uzak;
}

bool UGunlukHayat::HedefNoktasi(FKisi& K, FName Hedef, FVector& Yer, bool bSohbetAra)
{
	if (const int32 D = DurakBul(Hedef); D != INDEX_NONE)
	{
		Yer = Duraklar[D].Yaklasma;
		return true;
	}
	const FMekan* M = Mekanlar.Find(Hedef);
	if (!M)
	{
		Yer = K.Ev;
		return true;
	}
	// Bazen tek başına duran birinin yanına gidip laflar
	if (bSohbetAra && FMath::FRand() < 0.45f)
	{
		for (const FKisi& O : Kisiler)
		{
			AHalkKarakteri* H = O.Halk.Get();
			if (&O == &K || !H || O.Faz != EFaz::Bekle || O.Es.IsValid() || !O.Klip.IsEmpty() || O.Hedef != Hedef || !H->Tarz.IsEmpty()) continue;
			// Aynı kişinin başına üç beş kişi birden toplanmasın
			const FVector Onun = H->GetActorLocation();
			if (Kisiler.ContainsByPredicate([&](const FKisi& B) { return &B != &K && &B != &O && Yakininda(B, Onun, 200.0); })) continue;
			FVector Aday = H->GetActorLocation() - FVector(0, 0, YariBoy(*H)) + FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * 115.0;
			if (Ag->Durulur(Aday))
			{
				Yer = Aday;
				return true;
			}
		}
	}
	for (int32 Deneme = 0; Deneme < 12; ++Deneme)
	{
		const FMekan::FAlan& A = M->Alanlar[FMath::RandRange(0, M->Alanlar.Num() - 1)];
		const FVector2D R = FMath::RandPointInCircle(A.Yaricap);
		FVector Aday = A.Yer + FVector(R.X, R.Y, 0);
		if (!Ag->Durulur(Aday)) continue;
		// Çalışanın dibine, önüne dikilmesin
		if (Duraklar.ContainsByPredicate([&Aday](const FDurak& D) { return FVector::Dist2D(D.Yer.GetLocation(), Aday) < 260.0; })) continue;
		// Kimsenin üstüne gidilmesin
		if (Kisiler.ContainsByPredicate([&](const FKisi& O) { return &O != &K && Yakininda(O, Aday, 130.0); })) continue;
		Yer = Aday;
		return true;
	}
	return false;
}

void UGunlukHayat::YereKoy(FKisi& K, const FTransform& Yer)
{
	AHalkKarakteri* H = K.Halk.Get();
	if (!H) return;
	H->SetActorLocationAndRotation(Yer.GetLocation() + FVector(0, 0, YariBoy(*H) + 1.5), Yer.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	// Yeni doğmuş ya da taşınmış kişi "düşüyor" sayılıp havada debelenmesin
	H->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	H->GetCharacterMovement()->Velocity = FVector::ZeroVector;
}

void UGunlukHayat::HemenYerles()
{
	for (FKisi& K : Kisiler) Ayrilis(K);
	for (FKisi& K : Kisiler)
	{
		AHalkKarakteri* H = K.Halk.Get();
		if (!H || !H->RutinSurer()) continue;
		H->bYerlesik = false;
		K.Hedef = ProgramdaNe(K, Saat());
		K.Durak = DurakBul(K.Hedef);
		K.bCikis = K.bMerdiven = false;
		K.Yol.Reset();
		K.Basarisiz = 0;
		++K.Istek;
		if (K.Durak != INDEX_NONE)
		{
			H->EveGir(false);
			Duraklar[K.Durak].Sahip = H;
			K.Klip = Duraklar[K.Durak].Klip;
			YereKoy(K, Duraklar[K.Durak].Yer);
			Otur(K, true);
			continue;
		}
		FVector Yer;
		if (Mekanlar.Contains(K.Hedef) && HedefNoktasi(K, K.Hedef, Yer, true))
		{
			H->EveGir(false);
			YereKoy(K, FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), Yer));
			Varildi(K);
			K.Sure *= FMath::FRand();
			continue;
		}
		YereKoy(K, FTransform(K.Ev));
		K.Faz = EFaz::Evde;
		H->EveGir(true);
	}
}

// ---------------------------------------------------------------- Yürüyüş

void UGunlukHayat::YolIste(FKisi& K, const FVector& Nereye)
{
	AHalkKarakteri* H = K.Halk.Get();
	K.Faz = EFaz::YolBekle;
	K.Nereye = Nereye;
	K.Yol.Reset();
	const int32 Istek = ++K.Istek;
	const TWeakObjectPtr<AHalkKarakteri> Kim = H;
	Ag->Iste(H->GetActorLocation() - FVector(0, 0, YariBoy(*H)), Nereye, [this, Kim, Istek](TArray<FVector>&& Yol)
	{
		FKisi* Bulunan = Kisiler.FindByPredicate([&Kim](const FKisi& O) { return O.Halk == Kim; });
		if (!Bulunan || Bulunan->Istek != Istek || Bulunan->Faz != EFaz::YolBekle) return;
		if (Yol.Num() < 2)
		{
			++Bulunan->Basarisiz;
			Bulunan->Faz = EFaz::Karar;
			Bulunan->Sure = 2.f;
			return;
		}
		Bulunan->Basarisiz = 0;
		Bulunan->Yol = MoveTemp(Yol);
		Bulunan->YolSira = 1;
		Bulunan->Takilma = Bulunan->Zorla = Bulunan->Sapma = 0.f;
		Bulunan->Faz = EFaz::Yuru;
	});
}

void UGunlukHayat::KararVer(FKisi& K)
{
	AHalkKarakteri* H = K.Halk.Get();
	K.Klip.Reset();
	K.bCikis = K.bMerdiven = false;
	const FName Ne = ProgramdaNe(K, Saat());
	// Yolu kesilip programı değişen, varamadığı durağı tutmasın
	if (K.Durak != INDEX_NONE && Duraklar[K.Durak].Sahip == H) Duraklar[K.Durak].Sahip.Reset();
	K.Hedef = Ne;
	K.Durak = DurakBul(Ne);
	if (K.Durak != INDEX_NONE && Duraklar[K.Durak].Sahip.IsValid() && Duraklar[K.Durak].Sahip != H) K.Durak = INDEX_NONE;
	FVector Yer;
	if (K.Durak == INDEX_NONE && Duraklar.ContainsByPredicate([Ne](const FDurak& D) { return D.Ad == Ne; }))
	{
		// Yeri dolu: boşalana dek beklesin
		K.Faz = EFaz::Karar;
		K.Sure = 5.f;
		return;
	}
	if (!HedefNoktasi(K, Ne, Yer, true))
	{
		K.Faz = EFaz::Karar;
		K.Sure = 3.f;
		return;
	}
	if (K.Durak != INDEX_NONE) Duraklar[K.Durak].Sahip = H;
	if (K.Basarisiz >= 4)
	{
		// Bulunduğu yerden yol çıkmıyor (kapalı bir avluya denk gelmiş): kimse bakmazken yerine geçer
		if (H->WasRecentlyRendered(0.5f)) { K.Sure = 3.f; return; }
		UE_LOG(LogHayat, Log, TEXT("%s için %s yolu yok, yerine kondu"), *H->Ad, *Ne.ToString());
		K.Basarisiz = 0;
		YereKoy(K, FTransform(Yer));
		Varildi(K);
		return;
	}
	YolIste(K, Yer);
}

bool UGunlukHayat::Adimla(FKisi& K, float Dt, double Uzaklik)
{
	using namespace HayatAyari;
	AHalkKarakteri* H = K.Halk.Get();
	UCharacterMovementComponent* C = H->GetCharacterMovement();
	const FVector Ayak = H->GetActorLocation() - FVector(0, 0, YariBoy(*H));
	const float Hiz = C->MaxWalkSpeed;

	// Uzaktan yakına gelince kendi ayağına geçer; sınırda gidip gelmesin diye iki ayrı eşik
	const bool bYayan = K.Zorla <= 0.f && !K.bMerdiven && Uzaklik < (K.bYayan ? YayanUzaklik * 1.15 : YayanUzaklik);
	if (bYayan != K.bYayan || C->IsComponentTickEnabled() != bYayan)
	{
		K.bYayan = bYayan;
		C->SetComponentTickEnabled(bYayan);
		C->SetMovementMode(MOVE_Walking);
	}
	K.Zorla -= Dt;

	if (!bYayan)
	{
		// Yol zaten bir insanın sığdığı karelerden geçiyor: üstünde ilerletmek yeter
		double Kalan = Hiz * Dt;
		FVector P = Ayak;
		FVector Yon = H->GetActorForwardVector();
		while (Kalan > 0.0 && K.Yol.IsValidIndex(K.YolSira))
		{
			const FVector Fark = K.Yol[K.YolSira] - P;
			const double Uz = Fark.Size2D();
			if (Uz > 1.0) Yon = Fark.GetSafeNormal2D();
			if (Uz > Kalan) { P += Fark * (Kalan / Uz); break; }
			P = K.Yol[K.YolSira];
			Kalan -= Uz;
			++K.YolSira;
		}
		if (Uzaklik < YayanUzaklik * 1.5) FSokakAgi::ZeminBul(*GetWorld(), P);
		const FRotator Donus = FMath::RInterpConstantTo(H->GetActorRotation(), Yon.Rotation(), Dt, 300.f);
		H->SetActorLocationAndRotation(P + FVector(0, 0, YariBoy(*H) + 1.5), FRotator(0, Donus.Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		C->Velocity = K.Yol.IsValidIndex(K.YolSira) ? Yon * Hiz : FVector::ZeroVector;
		return !K.Yol.IsValidIndex(K.YolSira);
	}

	// Geçilen noktaları atla: yanından geçilen köşeye geri dönülmesin
	while (K.Yol.IsValidIndex(K.YolSira))
	{
		const FVector Fark = K.Yol[K.YolSira] - Ayak;
		const bool bSon = K.YolSira == K.Yol.Num() - 1;
		const FVector Parca = K.Yol[K.YolSira] - K.Yol[K.YolSira - 1];
		if (Fark.Size2D() < (bSon ? 14.0 : 24.0) || (Fark.Size2D() < 60.0 && FVector::DotProduct(Fark, Parca) <= 0.0)) ++K.YolSira;
		else break;
	}
	if (!K.Yol.IsValidIndex(K.YolSira)) return true;

	FVector Yon = (K.Yol[K.YolSira] - Ayak).GetSafeNormal2D();
	// Karşıdan gelenin sağından geç
	FVector Yana = FVector::ZeroVector;
	for (const FKisi& O : Kisiler)
	{
		const AHalkKarakteri* B = O.Halk.Get();
		if (!B || B == H || B->Evde()) continue;
		const FVector F = B->GetActorLocation() - H->GetActorLocation();
		const double Uz = F.Size2D();
		if (Uz > 190.0 || FMath::Abs(F.Z) > 150.0 || FVector::DotProduct(F, Yon) < 0.0) continue;
		Yana += FVector(-Yon.Y, Yon.X, 0) * (0.7 * (1.0 - Uz / 190.0));
	}
	Yon = (Yon + Yana.GetClampedToMaxSize(0.8)).GetSafeNormal2D();

	const bool bDurdu = C->Velocity.Size2D() < Hiz * 0.35f;
	K.Takilma = bDurdu ? K.Takilma + Dt : FMath::Max(0.f, K.Takilma - Dt);
	K.Sapma -= Dt;
	if (K.Takilma > 0.8f && K.Sapma <= 0.f)
	{
		K.Sapma = 0.6f;
		K.SapmaAcisi = K.Takilma > 1.8f ? -65.f : 65.f;
	}
	if (K.Takilma > 3.5f)
	{
		// Önü kapalı ve yana da geçemiyor: yolun üstünden sürdürür
		K.Takilma = 0.f;
		K.Zorla = 1.6f;
	}
	H->AddMovementInput(K.Sapma > 0.f ? Yon.RotateAngleAxis(K.SapmaAcisi, FVector::UpVector) : Yon);
	return false;
}

void UGunlukHayat::Varildi(FKisi& K)
{
	AHalkKarakteri* H = K.Halk.Get();
	UCharacterMovementComponent* C = H->GetCharacterMovement();
	C->StopMovementImmediately();
	K.Yol.Reset();
	if (K.Durak != INDEX_NONE && !K.bMerdiven && !Duraklar[K.Durak].Merdiven.IsEmpty())
	{
		K.Yol = { H->GetActorLocation() - FVector(0, 0, YariBoy(*H)) };
		K.Yol.Append(Duraklar[K.Durak].Merdiven);
		K.YolSira = 1;
		K.bMerdiven = true;
		K.Faz = EFaz::Yuru;
		return;
	}
	K.bMerdiven = false;
	if (K.Durak != INDEX_NONE)
	{
		K.Klip = Duraklar[K.Durak].Klip;
		K.Faz = EFaz::Yanas;
		K.Son = Duraklar[K.Durak].Yer;
		K.Bas = FTransform(H->GetActorRotation(), H->GetActorLocation() - FVector(0, 0, YariBoy(*H)));
		K.Sure = 0.f;
		return;
	}
	const FMekan* M = Mekanlar.Find(K.Hedef);
	if (!M)
	{
		K.Faz = EFaz::EvOnu;
		K.Sure = 0.f;
		return;
	}
	K.Faz = EFaz::Bekle;
	K.Sure = FMath::FRandRange(M->Bekleme.X, M->Bekleme.Y);
	K.Es.Reset();
	// Yanında tek başına duran varsa karşılıklı laflarlar
	for (FKisi& O : Kisiler)
	{
		AHalkKarakteri* B = O.Halk.Get();
		if (&O == &K || !B || O.Faz != EFaz::Bekle || O.Es.IsValid() || !O.Klip.IsEmpty() || FVector::Dist(B->GetActorLocation(), H->GetActorLocation()) > 170.0) continue;
		K.Es = B;
		O.Es = H;
		K.Sure = O.Sure = FMath::FRandRange(15.f, 40.f);
		K.SozSirasi = 0.f;
		O.SozSirasi = 0.f;
		return;
	}
	if (FMath::FRand() < M->Oturan)
	{
		K.Klip = FMath::RandBool() ? TEXT("BagdasDinle") : TEXT("BagdasKonus");
		K.Sure *= 4.f;
		// Ortaya dönük otururlar
		const FMekan::FAlan* A = Algo::MinElementBy(M->Alanlar, [H](const FMekan::FAlan& X) { return FVector::Dist2D(X.Yer, H->GetActorLocation()); });
		const FVector Orta = (A->Yer - H->GetActorLocation()).GetSafeNormal2D();
		if (!Orta.IsNearlyZero()) H->SetActorRotation(Orta.Rotation());
		Otur(K, false);
	}
}

// ---------------------------------------------------------------- İş, oturma, sohbet

void UGunlukHayat::Otur(FKisi& K, bool bHemen)
{
	AHalkKarakteri* H = K.Halk.Get();
	H->bYerlesik = true;
	H->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	H->GetCharacterMovement()->StopMovementImmediately();
	H->GetCharacterMovement()->SetComponentTickEnabled(false);
	K.bYayan = false;
	AletleriAl(K);
	if (bHemen)
	{
		H->Dongu(*K.Klip);
		const float Uz = HareketSuresi(K, K.Klip);
		const float Evre = K.Durak != INDEX_NONE ? Duraklar[K.Durak].Evre : FMath::FRand();
		if (Uz > 0.f) H->GetMesh()->SetPosition(FMath::Fmod(GetWorld()->GetTimeSeconds() + Evre * Uz, Uz), false);
		K.Faz = EFaz::Is;
		return;
	}
	const FString Gir = K.Klip + TEXT("Gir");
	H->TekSeferlik(*Gir);
	K.Faz = EFaz::Gir;
	K.Birikmis = 0.f;
	K.SozSirasi = HareketSuresi(K, Gir);
}

void UGunlukHayat::AletleriAl(FKisi& K)
{
	AletleriBirak(K);
	AHalkKarakteri* H = K.Halk.Get();
	const TArray<FAlet>* Var = Aletler.Find(H->Tarz + K.Klip);
	if (!Var) Var = Aletler.Find(K.Klip);
	if (!Var || K.Durak == INDEX_NONE) return;
	for (const FAlet& A : *Var)
	{
		UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Hayat/%s.%s"), *A.Model, *A.Model), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Model) continue;
		UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(H);
		P->SetupAttachment(H->GetMesh(), HayatAyari::KemikAdi(*H->GetMesh(), A.Kemik));
		P->SetStaticMesh(Model);
		P->SetRelativeTransform(A.Yer);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->SetCullDistance(5000.f);
		P->RegisterComponent();
		if (!A.Anlar.IsEmpty()) P->SetVisibility(false);
		K.Elde.Add({ P, A.Anlar });
	}
}

void UGunlukHayat::AletleriBirak(FKisi& K)
{
	for (const FKisi::FElde& E : K.Elde)
	{
		if (UStaticMeshComponent* P = E.Parca.Get()) P->DestroyComponent();
	}
	K.Elde.Reset();
}

void UGunlukHayat::Ayrilis(FKisi& K)
{
	AletleriBirak(K);
	AHalkKarakteri* H = K.Halk.Get();
	if (K.Durak != INDEX_NONE && Duraklar[K.Durak].Sahip == H)
	{
		Duraklar[K.Durak].Sahip.Reset();
		for (const FDurak::FZamanli& Z : Duraklar[K.Durak].Zamanli)
		{
			if (UStaticMeshComponent* P = Z.Parca.Get()) P->SetVisibility(false);
		}
	}
	K.Durak = INDEX_NONE;
	K.Klip.Reset();
	for (FKisi& O : Kisiler)
	{
		if (O.Es == H) { O.Es.Reset(); if (O.Halk.IsValid() && O.Halk->RutinSurer() && O.Faz == EFaz::Bekle) O.Halk->Dongu(TEXT("")); }
	}
	K.Es.Reset();
	if (H && H->RutinSurer()) H->Dongu(TEXT(""));
}

void UGunlukHayat::Sohbet(FKisi& K, float Dt)
{
	AHalkKarakteri* H = K.Halk.Get();
	AHalkKarakteri* B = K.Es.Get();
	if (!B) return;
	const FRotator Bak = (B->GetActorLocation() - H->GetActorLocation()).GetSafeNormal2D().Rotation();
	H->SetActorRotation(FMath::RInterpTo(H->GetActorRotation(), Bak, Dt, 4.f));
	// Söz sırası değişir: biri anlatırken öteki dinler
	const bool bBen = (static_cast<int32>(GetWorld()->GetTimeSeconds() / 5.f) + (H->GetUniqueID() > B->GetUniqueID() ? 1 : 0)) % 2 == 0;
	if (bBen != H->DonguVar()) H->Dongu(bBen ? TEXT("Idle_Talking_Loop") : TEXT(""));
}

void UGunlukHayat::Yurut(FKisi& K, float Dt, const FVector& Kamera, const FVector& Bakis)
{
	using namespace HayatAyari;
	AHalkKarakteri* H = K.Halk.Get();
	if (!H) return;
	// Bir şey sorulunca oturmayı ya da kalkmayı yarıda bırakmaz: önce hareketini bitirir
	if (!H->RutinSurer() && K.Faz != EFaz::Gir && K.Faz != EFaz::Kalk)
	{
		if (!K.bKesildi) K.KesikYer = H->GetActorLocation();
		K.bKesildi = true;
		return;
	}
	const UErrands* Isler = GetWorld()->GetSubsystem<UErrands>();
	if (Isler && Isler->Giver() == H && (K.Faz == EFaz::Bekle || K.Faz == EFaz::Karar || K.Faz == EFaz::YolBekle || K.Faz == EFaz::Yuru))
	{
		// Kawa'ya iş veren, dönene dek yerinde bekler
		if (!K.bKesildi) K.KesikYer = H->GetActorLocation();
		K.bKesildi = true;
		return;
	}
	const double Uzaklik = FVector::Dist(Kamera, H->GetActorLocation());
	const bool bGorulur = Uzaklik < GorulmeUzakligi && FVector::DotProduct((H->GetActorLocation() - Kamera).GetSafeNormal(), Bakis) > 0.4;
	if (K.bKesildi)
	{
		K.bKesildi = false;
		// Halay ya da ateş onu yerinden oynattıysa yolunu baştan sorar; oynatmadıysa kaldığı yerden sürdürür
		const bool bYolda = K.Faz == EFaz::Yuru || K.Faz == EFaz::YolBekle || K.Faz == EFaz::Yanas || K.Faz == EFaz::SiraBekle || K.Faz == EFaz::EvOnu;
		if (bYolda && FVector::Dist2D(K.KesikYer, H->GetActorLocation()) > 60.0)
		{
			K.bCikis = K.bMerdiven = false;
			K.Faz = EFaz::Karar;
			K.Sure = 0.f;
		}
	}

	// Eve girip çıkan, ancak kapının önü gerçekten görünüyorsa bekler
	const auto KapiGorunur = [&]
	{
		FCollisionQueryParams Ayar(SCENE_QUERY_STAT(HayatKapi), false, H);
		return bGorulur && !GetWorld()->LineTraceTestByChannel(Kamera, K.Ev + FVector(0, 0, 150.0), ECC_Visibility, Ayar);
	};

	// Uzaktakiler her karede değil, ara ara
	K.Birikmis += Dt;
	if (Uzaklik > YayanUzaklik * 1.15 && K.Birikmis < (H->WasRecentlyRendered(0.3f) && Uzaklik < YayanUzaklik * 2.5 ? 0.f : SeyrekAralik)) return;
	Dt = K.Birikmis;
	K.Birikmis = 0.f;

	const FName Ne = ProgramdaNe(K, Saat());
	const bool bDegisti = Ne != K.Hedef;
	switch (K.Faz)
	{
	case EFaz::Karar:
		K.Sure -= Dt;
		if (K.Sure <= 0.f) KararVer(K);
		break;
	case EFaz::YolBekle:
		break;
	case EFaz::Yuru:
		// Merdivenin ortasında vazgeçilmez: önce inilir ya da çıkılır
		if (bDegisti && !K.bMerdiven && !K.bCikis)
		{
			Ayrilis(K);
			K.Faz = EFaz::Karar;
			K.Sure = 0.f;
			break;
		}
		if (!Adimla(K, Dt, Uzaklik)) break;
		if (!K.bCikis) Varildi(K);
		else
		{
			K.bCikis = K.bMerdiven = false;
			K.Faz = EFaz::Karar;
			K.Sure = 0.f;
		}
		break;
	case EFaz::Yanas:
	{
		// Son adım: eşyaların arasına girip yerini alır
		const double Yolu = FVector::Dist2D(K.Bas.GetLocation(), K.Son.GetLocation());
		const float Suresi = FMath::Max(0.45f, static_cast<float>(Yolu / 95.0));
		K.Sure += Dt;
		const float U = FMath::Clamp(K.Sure / Suresi, 0.f, 1.f);
		H->GetCharacterMovement()->SetComponentTickEnabled(false);
		K.bYayan = false;
		const FVector P = FMath::Lerp(K.Bas.GetLocation(), K.Son.GetLocation(), U);
		const FQuat Yuru = Yolu > 30.0 ? (K.Son.GetLocation() - K.Bas.GetLocation()).GetSafeNormal2D().ToOrientationQuat() : K.Bas.GetRotation();
		const FQuat Q = U < 0.6f ? FQuat::Slerp(K.Bas.GetRotation(), Yuru, FMath::Min(1.f, U / 0.25f)) : FQuat::Slerp(Yuru, K.Son.GetRotation(), (U - 0.6f) / 0.4f);
		H->SetActorLocationAndRotation(P + FVector(0, 0, YariBoy(*H) + 1.5), Q, false, nullptr, ETeleportType::TeleportPhysics);
		H->GetCharacterMovement()->Velocity = U < 1.f && Yolu > 30.0 ? Yuru.GetForwardVector() * 95.0 : FVector::ZeroVector;
		if (U >= 1.f)
		{
			K.Faz = EFaz::SiraBekle;
			// Karşısındakiyle aynı tempoda oynasın diye hareketin başına denk gelene dek bekler
			const float Uz = HareketSuresi(K, K.Klip);
			const float An = FMath::Fmod(GetWorld()->GetTimeSeconds() + Duraklar[K.Durak].Evre * Uz + HareketSuresi(K, K.Klip + TEXT("Gir")), FMath::Max(Uz, 0.1f));
			K.Sure = Uz - An;
		}
		break;
	}
	case EFaz::SiraBekle:
		K.Sure -= Dt;
		if (K.Sure <= 0.f) Otur(K, false);
		break;
	case EFaz::Gir:
		K.SozSirasi -= Dt;
		if (K.SozSirasi <= 0.f)
		{
			K.Faz = EFaz::Is;
			H->Dongu(*K.Klip);
		}
		break;
	case EFaz::Is:
	{
		const float An = H->HareketAni();
		for (const FKisi::FElde& E : K.Elde)
		{
			if (UStaticMeshComponent* P = E.Parca.Get(); P && !E.Anlar.IsEmpty()) P->SetVisibility(AnInda(E.Anlar, An));
		}
		if (K.Durak != INDEX_NONE)
		{
			for (const FDurak::FZamanli& Z : Duraklar[K.Durak].Zamanli)
			{
				if (UStaticMeshComponent* P = Z.Parca.Get()) P->SetVisibility(AnInda(Z.Anlar, An));
			}
		}
		else K.Sure -= Dt;
		if (bDegisti || (K.Durak == INDEX_NONE && K.Sure <= 0.f))
		{
			// Girişin tersi: doğrulur
			const FString Gir = K.Klip + TEXT("Gir");
			H->TekSeferlik(*Gir, 1.f);
			const float Uz = HareketSuresi(K, Gir);
			H->GetMesh()->SetPosition(Uz, false);
			H->GetMesh()->SetPlayRate(-1.f);
			K.Faz = EFaz::Kalk;
			K.SozSirasi = Uz;
			for (const FKisi::FElde& E : K.Elde)
			{
				if (UStaticMeshComponent* P = E.Parca.Get(); P && !E.Anlar.IsEmpty()) P->SetVisibility(false);
			}
		}
		break;
	}
	case EFaz::Kalk:
		K.SozSirasi -= Dt;
		if (K.SozSirasi <= 0.f)
		{
			H->bYerlesik = false;
			const bool bDuraktan = K.Durak != INDEX_NONE;
			TArray<FVector> Cikis;
			if (bDuraktan)
			{
				Cikis = Duraklar[K.Durak].Merdiven;
				Algo::Reverse(Cikis);
				Cikis.Add(Duraklar[K.Durak].Yaklasma);
			}
			Ayrilis(K);
			// Eşyaların arasından yine geldiği yerden çıkar
			if (bDuraktan)
			{
				const FVector Ayak = H->GetActorLocation() - FVector(0, 0, YariBoy(*H));
				K.bMerdiven = Cikis.Num() > 1;
				K.Zorla = K.bMerdiven ? 0.f : FVector::Dist2D(Ayak, Cikis[0]) / 100.f;
				K.Yol = { Ayak };
				K.Yol.Append(Cikis);
				K.Nereye = K.Yol.Last();
				K.YolSira = 1;
				K.Hedef = Ne;
				K.bCikis = true;
				K.Faz = EFaz::Yuru;
			}
			else
			{
				K.Faz = EFaz::Karar;
				K.Sure = 0.f;
			}
		}
		break;
	case EFaz::Bekle:
		K.Sure -= Dt;
		Sohbet(K, Dt);
		if (bDegisti || K.Sure <= 0.f)
		{
			Ayrilis(K);
			K.Faz = EFaz::Karar;
			K.Sure = 0.f;
		}
		break;
	case EFaz::EvOnu:
		// Avlusunda; kimse bakmazken içeri girmiş olur
		K.Sure += Dt;
		if (bDegisti) { K.Faz = EFaz::Karar; K.Sure = 0.f; }
		else if (K.Sure > 30.f || !KapiGorunur())
		{
			H->EveGir(true);
			K.Faz = EFaz::Evde;
		}
		break;
	case EFaz::Evde:
		if (bDegisti && !KapiGorunur())
		{
			YereKoy(K, FTransform(FRotator(0, FMath::FRandRange(0.f, 360.f), 0), K.Ev));
			H->EveGir(false);
			K.Faz = EFaz::Karar;
			K.Sure = FMath::FRandRange(0.f, 3.f);
		}
		break;
	}
}

void UGunlukHayat::KapilariAc()
{
	for (const TWeakObjectPtr<AHanKapisi>& Zayif : Kapilar)
	{
		AHanKapisi* Kapi = Zayif.Get();
		if (!Kapi || Kapi->Acik()) continue;
		for (const FKisi& K : Kisiler)
		{
			if (K.Faz != EFaz::Yuru || !K.Halk.IsValid()) continue;
			const FVector Yer = K.Halk->GetActorLocation();
			if (FVector::Dist2D(Yer, Kapi->GetActorLocation()) > 450.0) continue;
			// Yalnız önünden geçen açmaz: yolu kapıdan geçiyor olmalı
			const FTransform T = Kapi->GetActorTransform();
			const double Bu = T.InverseTransformPosition(Yer).X;
			for (int32 i = K.YolSira; i < K.Yol.Num(); ++i)
			{
				const FVector P = T.InverseTransformPosition(K.Yol[i]);
				if (P.X * Bu >= 0.0) continue;
				if (FVector::Dist2D(K.Yol[i], Kapi->GetActorLocation()) < 1300.0) Kapi->Ac(Yer);
				break;
			}
			if (Kapi->Acik()) break;
		}
	}
}

void UGunlukHayat::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* Dunya = GetWorld();
	if (!bKuruldu)
	{
		// Haritadaki halk ve öteki sistemlerin eşyaları yerine konsun
		Gecen += DeltaTime;
		// Açılışta tek kare yarım saniyeyi bulabiliyor: surların çarpışması oturmadan bakılırsa duvarın içi boş sanılıyor
		if (Gecen < 0.5f || ++BeklenenKare < 12) return;
		bKuruldu = true;
		Kur(*Dunya);
		return;
	}
	if (!Ag || DeltaTime <= 0.f) return;
	const double Baslangic = FPlatformTime::Seconds();
	Ag->Ilerlet(HayatAyari::YolButcesi);

	const APlayerController* Oyuncu = Dunya->GetFirstPlayerController();
	const APlayerCameraManager* Kam = Oyuncu ? Oyuncu->PlayerCameraManager : nullptr;
	const FVector Kamera = Kam ? Kam->GetCameraLocation() : FVector::ZeroVector;
	const FVector Bakis = Kam ? Kam->GetCameraRotation().Vector() : FVector::ForwardVector;
	for (int32 i = 0; i < Kisiler.Num(); ++i) Yurut(Kisiler[i], DeltaTime, Kamera, Bakis);

	KapilariAc();

	const UGunDongusu* Gun = Dunya->GetSubsystem<UGunDongusu>();
	const float Gece = Gun ? Gun->Gece() : 0.f;
	const float T = Dunya->GetTimeSeconds();
	for (const FIsik& I : Isiklar)
	{
		UPointLightComponent* L = I.Isik.Get();
		if (!L) continue;
		const float Titre = 0.88f + 0.08f * FMath::Sin((T + I.Evre) * 7.3f) + 0.04f * FMath::Sin((T + I.Evre) * 17.9f);
		const float Guc = I.bGece ? Gece : FMath::Lerp(0.35f, 1.f, Gece);
		L->SetIntensity(I.Siddet * Guc * Titre);
		L->SetVisibility(Guc > 0.01f);
	}

	if (bIzle)
	{
		IzlenenSure += FPlatformTime::Seconds() - Baslangic;
		++IzlenenKare;
	}
	if (bIzle && (IzlemeSayaci += DeltaTime) > 0.25f)
	{
		IzlemeSayaci = 0.f;
		for (const FKisi& K : Kisiler)
		{
			const AHalkKarakteri* H = K.Halk.Get();
			// Merdivene tırmanan duvara yaslanır, o sayılmaz
			if (!H || H->Evde() || K.Faz != EFaz::Yuru || K.Zorla > 0.f || K.bMerdiven) continue;
			++IzlenenAdim;
			const FVector Ayak = H->GetActorLocation() - FVector(0, 0, YariBoy(*H));
			if (FSokakAgi::Carpiyor(*Dunya, Ayak, 24.f))
			{
				++IzlenenCarpma;
				UE_LOG(LogHayat, Warning, TEXT("İzleme: %s duvara değiyor (%.1f, %.1f, %.1f) %s"), *H->Ad, Ayak.X / 100, Ayak.Y / 100, Ayak.Z / 100, *K.Hedef.ToString());
			}
		}
	}
}

// ---------------------------------------------------------------- Denetim

void UGunlukHayat::IzlemeyiAc(bool bAc)
{
	if (bIzle && !bAc) UE_LOG(LogHayat, Display, TEXT("İzleme: %d yürüyüş örneği, %d çakışma, dışarıda %d kişi, karede ortalama %.3f ms"), IzlenenAdim, IzlenenCarpma, DisardaKac(), IzlenenSure * 1000.0 / FMath::Max(1, IzlenenKare));
	bIzle = bAc;
	if (bAc)
	{
		IzlenenAdim = IzlenenCarpma = IzlenenKare = 0;
		IzlenenSure = 0.0;
	}
}

void UGunlukHayat::RotalariDenetle()
{
	if (!Ag) return;
	const UWorld& Dunya = *GetWorld();
	int32 Rota = 0, Yolsuz = 0, Ornek = 0, Dar = 0, Carpma = 0, Basamak = 0;
	double Metre = 0.0;
	for (FKisi& K : Kisiler)
	{
		if (!K.Halk.IsValid()) continue;
		FVector Neredeyim = K.Ev;
		FName Once = ProgramdaNe(K, 3.f);
		for (float S = 4.f; S < 27.9f; S += 0.25f)
		{
			const FName Ne = ProgramdaNe(K, FMath::Fmod(S, 24.f));
			// Çarşıda yer değiştirmeler de sayılsın: saat başı yeni bir nokta
			const bool bGez = Mekanlar.Contains(Ne) && FMath::IsNearlyZero(FMath::Frac(S));
			if (Ne == Once && !bGez) continue;
			Once = Ne;
			FVector Nereye;
			if (!HedefNoktasi(K, Ne, Nereye, false)) continue;
			TArray<FVector> Yol;
			bool bGeldi = false;
			Ag->Iste(Neredeyim, Nereye, [&Yol, &bGeldi](TArray<FVector>&& Y) { Yol = MoveTemp(Y); bGeldi = true; });
			while (!bGeldi) Ag->Ilerlet(1.0);
			++Rota;
			if (Yol.Num() < 2)
			{
				if (FVector::Dist2D(Neredeyim, Nereye) > 200.0)
				{
					++Yolsuz;
					UE_LOG(LogHayat, Warning, TEXT("Rota yok: %s saat %.2f %s (%.1f, %.1f) -> (%.1f, %.1f)"), *K.Halk->Ad, S, *Ne.ToString(), Neredeyim.X / 100, Neredeyim.Y / 100, Nereye.X / 100, Nereye.Y / 100);
				}
				continue;
			}
			double Z = Yol[0].Z;
			for (int32 i = 1; i < Yol.Num(); ++i)
			{
				const double Uz = FVector::Dist2D(Yol[i - 1], Yol[i]);
				Metre += Uz / 100.0;
				const int32 N = FMath::Max(1, FMath::CeilToInt32(Uz / 20.0));
				for (int32 j = 1; j <= N; ++j)
				{
					FVector P = FMath::Lerp(Yol[i - 1], Yol[i], static_cast<double>(j) / N);
					P.Z = Z;
					++Ornek;
					if (!FSokakAgi::ZeminBul(Dunya, P) || FMath::Abs(P.Z - Z) > 46.0) { ++Basamak; continue; }
					Z = P.Z;
					if (FSokakAgi::Carpiyor(Dunya, P, 30.f))
					{
						// Kapsül kapı pervazına sürtebilir; görünen gövde (25 cm) duvara girmemeli
						++Dar;
						FString Neye;
						if (!FSokakAgi::Carpiyor(Dunya, P, 25.f, &Neye)) continue;
						++Carpma;
						UE_LOG(LogHayat, Warning, TEXT("Rota çakışması (%.2f, %.2f, %.2f) %s"), P.X / 100, P.Y / 100, P.Z / 100, *Neye);
					}
				}
			}
			Neredeyim = Nereye;
		}
	}
	UE_LOG(LogHayat, Display, TEXT("Rota denetimi: %d rota, %.0f m, %d örnek, %d çakışma, %d sıkışık geçiş, %d aşılamayan basamak, %d yolsuz; ağda %d kare"), Rota, Metre, Ornek, Carpma, Dar, Basamak, Yolsuz, Ag->YoklananKare());
}

#if !UE_BUILD_SHIPPING
namespace HayatKomutlari
{
	UGunlukHayat* Hayat(UWorld* Dunya) { return Dunya ? Dunya->GetSubsystem<UGunlukHayat>() : nullptr; }

	FAutoConsoleCommandWithWorld Yerles(TEXT("newroz.HayatYerles"), TEXT("Halkı beklemeden günün saatindeki yerine koyar"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UGunlukHayat* H = Hayat(Dunya)) H->HemenYerles(); }));
	FAutoConsoleCommandWithWorld Rota(TEXT("newroz.HayatRota"), TEXT("Günün bütün rotalarını bulur, duvara değen örnekleri sayar"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UGunlukHayat* H = Hayat(Dunya)) H->RotalariDenetle(); }));
	FAutoConsoleCommandWithWorldAndArgs Izle(TEXT("newroz.HayatIzle"), TEXT("Yürüyenlerin duvara değip değmediğini sayar (1 başlatır, 0 bitirip yazar)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya) { if (UGunlukHayat* H = Hayat(Dunya)) H->IzlemeyiAc(Arg.Num() && FCString::Atoi(*Arg[0]) != 0); }));
}
#endif
