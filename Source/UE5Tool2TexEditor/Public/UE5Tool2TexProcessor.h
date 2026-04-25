#pragma once

#include "CoreMinimal.h"
#include "UE5Tool2TexPythonBridge.h"
#include "UE5Tool2TexTypes.h"

class UUE5Tool2TexSettings;

class UE5TOOL2TEXEDITOR_API FUE5Tool2TexProcessor
{
public:
	using FLogFunction = TFunction<void(EUE5Tool2TexLogSeverity, const FString&)>;

	FUE5Tool2TexRunResult Run(const UUE5Tool2TexSettings& Settings, const FLogFunction& LogFunction) const;
	void Log(const FLogFunction& LogFunction, EUE5Tool2TexLogSeverity Severity, const FString& Message) const;

private:
};
