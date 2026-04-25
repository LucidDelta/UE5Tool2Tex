#include "UE5Tool2TexEditorModule.h"

#include "Framework/Docking/TabManager.h"
#include "LevelEditor.h"
#include "PropertyEditorModule.h"
#include "SUE5Tool2TexTab.h"
#include "Styling/AppStyle.h"
#include "UE5Tool2TexSettings.h"
#include "UE5Tool2TexSettingsCustomization.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "FUE5Tool2TexEditorModule"

static const FName UE5Tool2TexTabName(TEXT("UE5Tool2Tex"));

DEFINE_LOG_CATEGORY(LogUE5Tool2Tex);

void FUE5Tool2TexEditorModule::StartupModule()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		UE5Tool2TexTabName,
		FOnSpawnTab::CreateRaw(this, &FUE5Tool2TexEditorModule::SpawnPluginTab))
		.SetDisplayName(LOCTEXT("UE5Tool2TexTabTitle", "UE5 Tool 2Tex"))
		.SetTooltipText(LOCTEXT("UE5Tool2TexTooltip", "Open the UE5 Tool 2Tex window."))
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Settings"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	RegisterPropertyCustomizations();

	ToolMenusStartupHandle = UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FUE5Tool2TexEditorModule::RegisterMenus));
}

void FUE5Tool2TexEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	UnregisterPropertyCustomizations();

	if (FModuleManager::Get().IsModuleLoaded("LevelEditor"))
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(UE5Tool2TexTabName);
	}
}

void FUE5Tool2TexEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	if (UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools"))
	{
		FToolMenuSection& Section = Menu->FindOrAddSection("Tools");
		FToolMenuEntry Entry = FToolMenuEntry::InitMenuEntry(
			"OpenUE5Tool2Tex",
			LOCTEXT("OpenUE5Tool2Tex", "UE5 Tool 2Tex"),
			LOCTEXT("OpenUE5Tool2TexTooltip", "Open the UE5 Tool 2Tex dockable window."),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Settings"),
			FUIAction(FExecuteAction::CreateRaw(this, &FUE5Tool2TexEditorModule::OpenPluginWindow)));
		Entry.InsertPosition = FToolMenuInsert(NAME_None, EToolMenuInsertType::Last);
		Section.AddEntry(Entry);
	}
}

void FUE5Tool2TexEditorModule::RegisterPropertyCustomizations()
{
	FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertyEditorModule.RegisterCustomClassLayout(
		UUE5Tool2TexSettings::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FUE5Tool2TexSettingsCustomization::MakeInstance));
	PropertyEditorModule.NotifyCustomizationModuleChanged();
}

void FUE5Tool2TexEditorModule::UnregisterPropertyCustomizations()
{
	if (!FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
	{
		return;
	}

	FPropertyEditorModule& PropertyEditorModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertyEditorModule.UnregisterCustomClassLayout(UUE5Tool2TexSettings::StaticClass()->GetFName());
	PropertyEditorModule.NotifyCustomizationModuleChanged();
}

void FUE5Tool2TexEditorModule::OpenPluginWindow()
{
	FGlobalTabmanager::Get()->TryInvokeTab(UE5Tool2TexTabName);
}

TSharedRef<SDockTab> FUE5Tool2TexEditorModule::SpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		.Label(LOCTEXT("UE5Tool2TexWindowTitle", "UE5 Tool 2Tex"))
		[
			SNew(SUE5Tool2TexTab)
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUE5Tool2TexEditorModule, UE5Tool2TexEditor)
