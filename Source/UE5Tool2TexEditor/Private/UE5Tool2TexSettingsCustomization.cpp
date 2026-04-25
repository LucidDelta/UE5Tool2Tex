#include "UE5Tool2TexSettingsCustomization.h"

#include "ContentBrowserModule.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IContentBrowserSingleton.h"
#include "Misc/MessageDialog.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyHandle.h"
#include "UE5Tool2TexNameUtils.h"
#include "UE5Tool2TexSettings.h"
#include "Widgets/SBoxPanel.h"

#define LOCTEXT_NAMESPACE "UE5Tool2TexSettingsCustomization"

TSharedRef<IDetailCustomization> FUE5Tool2TexSettingsCustomization::MakeInstance()
{
	return MakeShared<FUE5Tool2TexSettingsCustomization>();
}

void FUE5Tool2TexSettingsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	InputFolderHandle = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UUE5Tool2TexSettings, InputFolder));
	OutputFolderHandle = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UUE5Tool2TexSettings, OutputFolder));

	DetailBuilder.HideProperty(InputFolderHandle);
	DetailBuilder.HideProperty(OutputFolderHandle);

	IDetailCategoryBuilder& FolderCategory = DetailBuilder.EditCategory("Folders");
	CustomizeFolderProperty(FolderCategory, InputFolderHandle);
	CustomizeFolderProperty(FolderCategory, OutputFolderHandle);
}

void FUE5Tool2TexSettingsCustomization::CustomizeFolderProperty(
	IDetailCategoryBuilder& CategoryBuilder,
	const TSharedPtr<IPropertyHandle>& PropertyHandle) const
{
	FDetailWidgetRow& Row = CategoryBuilder.AddCustomRow(PropertyHandle->GetPropertyDisplayName());
	Row.NameContent()
	[
		PropertyHandle->CreatePropertyNameWidget()
	]
	.ValueContent()
	.MinDesiredWidth(450.0f)
	.MaxDesiredWidth(900.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.Padding(0.0f, 0.0f, 4.0f, 0.0f)
		[
			PropertyHandle->CreatePropertyValueWidget()
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(0.0f, 0.0f, 2.0f, 0.0f)
		.VAlign(VAlign_Center)
		[
			PropertyCustomizationHelpers::MakeUseSelectedButton(
				FSimpleDelegate::CreateSP(this, &FUE5Tool2TexSettingsCustomization::OnUseCurrentFolder, PropertyHandle),
				LOCTEXT("UseCurrentFolderTooltip", "Use the currently selected Content Browser folder."))
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			PropertyCustomizationHelpers::MakeBrowseButton(
				FSimpleDelegate::CreateSP(this, &FUE5Tool2TexSettingsCustomization::OnOpenFolder, PropertyHandle),
				LOCTEXT("OpenFolderTooltip", "Sync the Content Browser to this folder."))
		]
	];
}

void FUE5Tool2TexSettingsCustomization::OnUseCurrentFolder(TSharedPtr<IPropertyHandle> PropertyHandle) const
{
	const FString CurrentFolder = GetCurrentContentBrowserFolder();
	if (CurrentFolder.IsEmpty())
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("NoCurrentFolder", "Select a folder in the Content Browser first."));
		return;
	}

	PropertyHandle->SetValue(FUE5Tool2TexNameUtils::NormalizeContentPath(CurrentFolder));
}

void FUE5Tool2TexSettingsCustomization::OnOpenFolder(TSharedPtr<IPropertyHandle> PropertyHandle) const
{
	FString CurrentValue;
	PropertyHandle->GetValue(CurrentValue);

	const FString NormalizedPath = FUE5Tool2TexNameUtils::NormalizeContentPath(CurrentValue);
	if (NormalizedPath.IsEmpty())
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("NoFolderToOpen", "Enter a valid folder path first."));
		return;
	}

	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
	TArray<FString> FoldersToSync;
	FoldersToSync.Add(NormalizedPath);
	ContentBrowserModule.Get().SyncBrowserToFolders(FoldersToSync, false, true);
}

FString FUE5Tool2TexSettingsCustomization::GetCurrentContentBrowserFolder()
{
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
	IContentBrowserSingleton& ContentBrowser = ContentBrowserModule.Get();

	TArray<FString> SelectedFolders;
	ContentBrowser.GetSelectedPathViewFolders(SelectedFolders);
	if (SelectedFolders.IsEmpty())
	{
		ContentBrowser.GetSelectedFolders(SelectedFolders);
	}

	return SelectedFolders.IsEmpty() ? FString() : SelectedFolders[0];
}

#undef LOCTEXT_NAMESPACE
