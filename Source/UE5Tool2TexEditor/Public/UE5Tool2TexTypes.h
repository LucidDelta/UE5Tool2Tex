#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUE5Tool2Tex, Log, All);

enum class EUE5Tool2TexLogSeverity : uint8
{
	Info,
	Warning,
	Error
};

enum class EUE5Tool2TexSemantic : uint8
{
	Unknown,
	BaseColor,
	Normal,
	Packed,
	Emissive,
	Roughness,
	Metallic,
	AmbientOcclusion
};

enum class EUE5Tool2TexPackedLayout : uint8
{
	Unknown,
	OrmLike,
	RmaLike,
	MraLike
};

struct FUE5Tool2TexLogMessage
{
	EUE5Tool2TexLogSeverity Severity = EUE5Tool2TexLogSeverity::Info;
	FString Message;
};

struct FUE5Tool2TexRunResult
{
	bool bValidationFailed = false;
	int32 GroupsFound = 0;
	int32 GroupsProcessed = 0;
	int32 GroupsSkipped = 0;
	int32 TexturesCreated = 0;
	int32 MaterialInstancesCreated = 0;
	TArray<FAssetData> CreatedAssets;
};
