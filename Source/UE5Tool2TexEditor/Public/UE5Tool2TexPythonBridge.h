#pragma once

#include "CoreMinimal.h"
#include "UE5Tool2TexTypes.h"

struct FUE5Tool2TexPythonRequest
{
	FString TempDirectory;
	FString BaseColorTextureFile;
	FString EmissiveTextureFile;
	FString NormalTextureFile;
	FString PackedTextureFile;
	FString RoughnessTextureFile;
	FString MetallicTextureFile;
	FString T1OutputTextureFile;
	FString T2OutputTextureFile;
	EUE5Tool2TexPackedLayout PackedLayout = EUE5Tool2TexPackedLayout::Unknown;
};

class UE5TOOL2TEXEDITOR_API FUE5Tool2TexPythonBridge
{
public:
	using FLogFunction = TFunction<void(EUE5Tool2TexLogSeverity, const FString&)>;

	bool BuildTextures(const FUE5Tool2TexPythonRequest& Request, const FLogFunction& LogFunction, FString& OutError) const;

private:
	static FString EscapePythonString(const FString& InString);
	static void LogPythonOutput(const TArray<struct FPythonLogOutputEntry>& LogOutput, const FLogFunction& LogFunction);
};
