#include "SUE5Tool2TexTab.h"

#include "ContentBrowserModule.h"
#include "IDetailsView.h"
#include "IContentBrowserSingleton.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "UE5Tool2TexSettings.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SUE5Tool2TexTab"

void SUE5Tool2TexTab::Construct(const FArguments& InArgs)
{
	Processor = MakeShared<FUE5Tool2TexProcessor>();
	Settings = GetMutableDefault<UUE5Tool2TexSettings>();

	FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs DetailsViewArgs;
	DetailsViewArgs.bAllowSearch = false;
	DetailsViewArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsViewArgs.bShowOptions = false;
	DetailsViewArgs.bUpdatesFromSelection = false;

	DetailsView = PropertyEditorModule.CreateDetailView(DetailsViewArgs);
	DetailsView->SetObject(Settings);

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.FillHeight(0.45f)
		.Padding(8.0f, 8.0f, 8.0f, 0.0f)
		[
			DetailsView.ToSharedRef()
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 8.0f, 8.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("ProcessButton", "Process"))
				.IsEnabled(this, &SUE5Tool2TexTab::CanProcess)
				.OnClicked(this, &SUE5Tool2TexTab::HandleProcessClicked)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("ClearLogButton", "Clear Log"))
				.OnClicked(this, &SUE5Tool2TexTab::HandleClearLogClicked)
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 6.0f, 8.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SUE5Tool2TexTab::GetSummaryText)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 8.0f, 8.0f, 4.0f)
		[
			SNew(SSeparator)
		]
		+ SVerticalBox::Slot()
		.FillHeight(0.55f)
		.Padding(8.0f, 0.0f, 8.0f, 8.0f)
		[
			SNew(SBorder)
			.Padding(4.0f)
			[
				SNew(SMultiLineEditableTextBox)
				.IsReadOnly(true)
				.Text(this, &SUE5Tool2TexTab::GetLogText)
			]
		]
	];
}

FReply SUE5Tool2TexTab::HandleProcessClicked()
{
	if (bIsProcessing || !Settings || !Processor.IsValid())
	{
		return FReply::Handled();
	}

	LogText.Empty();
	LastRunResult = FUE5Tool2TexRunResult();
	Settings->SaveConfig();
	bIsProcessing = true;

	AppendLog(EUE5Tool2TexLogSeverity::Info, TEXT("Starting UE5 Tool 2Tex run..."));

	LastRunResult = Processor->Run(*Settings,
		[this](const EUE5Tool2TexLogSeverity Severity, const FString& Message)
		{
			AppendLog(Severity, Message);
		});

	bIsProcessing = false;
	Settings->SaveConfig();

	if (LastRunResult.CreatedAssets.Num() > 0)
	{
		FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		ContentBrowserModule.Get().SyncBrowserToAssets(LastRunResult.CreatedAssets, false, true);
	}

	return FReply::Handled();
}

FReply SUE5Tool2TexTab::HandleClearLogClicked()
{
	LogText.Empty();
	LastRunResult = FUE5Tool2TexRunResult();
	return FReply::Handled();
}

bool SUE5Tool2TexTab::CanProcess() const
{
	return !bIsProcessing;
}

FText SUE5Tool2TexTab::GetLogText() const
{
	return FText::FromString(LogText);
}

FText SUE5Tool2TexTab::GetSummaryText() const
{
	if (LogText.IsEmpty())
	{
		return LOCTEXT("SummaryDefault", "Ready.");
	}

	return FText::FromString(FString::Printf(
		TEXT("Groups found: %d | processed: %d | skipped: %d | textures created: %d | material instances created: %d"),
		LastRunResult.GroupsFound,
		LastRunResult.GroupsProcessed,
		LastRunResult.GroupsSkipped,
		LastRunResult.TexturesCreated,
		LastRunResult.MaterialInstancesCreated));
}

void SUE5Tool2TexTab::AppendLog(const EUE5Tool2TexLogSeverity Severity, const FString& Message)
{
	const TCHAR* Prefix = TEXT("[Info]");
	if (Severity == EUE5Tool2TexLogSeverity::Warning)
	{
		Prefix = TEXT("[Warn]");
	}
	else if (Severity == EUE5Tool2TexLogSeverity::Error)
	{
		Prefix = TEXT("[Error]");
	}

	LogText += FString::Printf(TEXT("%s %s\n"), Prefix, *Message);
}

#undef LOCTEXT_NAMESPACE
