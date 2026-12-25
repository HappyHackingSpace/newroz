#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SurPlan.h"

/** Reading the data files in Veri/ at runtime, for the things that are placed from the plan. */
namespace PlanData
{
	inline TSharedPtr<FJsonObject> Read(const TCHAR* File)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri") / File)) ||
			!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
		{
			return nullptr;
		}
		return Root;
	}

	/** A point of the plan, whose x and z are metres on the ground, at Height metres. */
	inline FVector Point(const FJsonObject& Point, double Height)
	{
		return FSurPlan::ToWorld(FVector2D(Point.GetNumberField(TEXT("x")), Point.GetNumberField(TEXT("z"))), Height);
	}
}
