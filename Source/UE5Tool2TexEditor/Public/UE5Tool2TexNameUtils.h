#pragma once

#include "CoreMinimal.h"
#include "UE5Tool2TexTypes.h"

struct FUE5Tool2TexNameInfo
{
	FString CoreName;
	FString CoreKey;
	EUE5Tool2TexSemantic Semantic = EUE5Tool2TexSemantic::Unknown;
	EUE5Tool2TexPackedLayout PackedLayout = EUE5Tool2TexPackedLayout::Unknown;
	int32 MatchPriority = 0;
};

class UE5TOOL2TEXEDITOR_API FUE5Tool2TexNameUtils
{
public:
	static FUE5Tool2TexNameInfo AnalyzeAssetName(const FString& AssetName);
	static FString NormalizeContentPath(const FString& InPath);
	static FString MakeIndexedPrefix(const FString& CoreName, int32 UniqueIndex);

private:
	static void TokenizeName(const FString& AssetName, TArray<FString>& OutOriginalTokens, TArray<FString>& OutNormalizedTokens);
	static bool IsKnownPrefix(const FString& NormalizedToken);
	static bool IsGenericTrailingToken(const FString& NormalizedToken);
	static bool TryConsumeSemanticSuffix(
		TArray<FString>& InOutOriginalTokens,
		TArray<FString>& InOutNormalizedTokens,
		EUE5Tool2TexSemantic& OutSemantic,
		EUE5Tool2TexPackedLayout& OutPackedLayout,
		int32& OutPriority);
	static FString BuildCoreName(const TArray<FString>& Tokens);
	static FString SanitizeAssetToken(const FString& InToken);
};
