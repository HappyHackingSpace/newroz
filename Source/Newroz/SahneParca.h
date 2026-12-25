#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

/** Basit şekillerden kurulan sahne eşyaları (tezgâh, kapı, sunak...) için ortak parçalar. */
namespace SahneParca
{
	/** Verilen renge boyanmış malzeme. */
	inline UMaterialInstanceDynamic* Boyali(UObject* Sahip, UMaterialInterface* Boya, const FLinearColor& Renk, const TCHAR* Ad = TEXT("Renk"))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Boya, Sahip);
		if (M) M->SetVectorParameterValue(Ad, Renk);
		return M;
	}

	/** Aktöre oyun sırasında bir parça ekler. */
	inline UStaticMeshComponent* Parca(AActor& Sahip, USceneComponent* Ust, UStaticMesh* Sekil, UMaterialInterface* M, const FTransform& Yer, bool bKati, FName Kemik = NAME_None)
	{
		UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(&Sahip);
		P->SetupAttachment(Ust, Kemik);
		P->SetStaticMesh(Sekil);
		P->SetMaterial(0, M);
		P->SetRelativeTransform(Yer);
		if (bKati)
		{
			P->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			P->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
		else P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->RegisterComponent();
		return P;
	}
}
