#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialInstanceConstant.h"
#include "UObject/Object.h"

#include "UE5Tool2TexSettings.generated.h"

UCLASS(Config=EditorPerProjectUserSettings)
class UE5TOOL2TEXEDITOR_API UUE5Tool2TexSettings : public UObject
{
	GENERATED_BODY()

public:
	UUE5Tool2TexSettings();

	UPROPERTY(EditAnywhere, Config, Category="Folders")
	FString InputFolder;

	UPROPERTY(EditAnywhere, Config, Category="Folders")
	FString OutputFolder;

	UPROPERTY(EditAnywhere, Config, Category="Material", meta=(AllowedClasses="/Script/Engine.MaterialInstanceConstant"))
	TSoftObjectPtr<UMaterialInstanceConstant> ReferenceMaterialInstance;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
