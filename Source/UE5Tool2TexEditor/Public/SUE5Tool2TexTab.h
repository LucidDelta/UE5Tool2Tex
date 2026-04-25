#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "UE5Tool2TexProcessor.h"
#include "UE5Tool2TexTypes.h"
#include "Widgets/SCompoundWidget.h"

class IDetailsView;
class UUE5Tool2TexSettings;

class SUE5Tool2TexTab : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SUE5Tool2TexTab) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply HandleProcessClicked();
	FReply HandleClearLogClicked();
	bool CanProcess() const;
	FText GetLogText() const;
	FText GetSummaryText() const;
	void AppendLog(EUE5Tool2TexLogSeverity Severity, const FString& Message);

private:
	UUE5Tool2TexSettings* Settings = nullptr;
	TSharedPtr<IDetailsView> DetailsView;
	TSharedPtr<FUE5Tool2TexProcessor> Processor;
	FUE5Tool2TexRunResult LastRunResult;
	FString LogText;
	bool bIsProcessing = false;
};
