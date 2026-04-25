#include "UE5Tool2TexSettings.h"

UUE5Tool2TexSettings::UUE5Tool2TexSettings()
{
	InputFolder = TEXT("/Game");
	OutputFolder = TEXT("/Game/UE5Tool2TexOutput");
	ReferenceMaterialInstance = TSoftObjectPtr<UMaterialInstanceConstant>(
		FSoftObjectPath(TEXT("/UE5Tool2Tex/2Tex_Opaque_MasterInst.2Tex_Opaque_MasterInst")));
}

#if WITH_EDITOR
void UUE5Tool2TexSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	SaveConfig();
}
#endif
