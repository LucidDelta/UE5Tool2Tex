#pragma once

#include "Modules/ModuleManager.h"

class FUE5Tool2TexEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	void RegisterPropertyCustomizations();
	void UnregisterPropertyCustomizations();
	void OpenPluginWindow();
	TSharedRef<class SDockTab> SpawnPluginTab(const class FSpawnTabArgs& SpawnTabArgs);

private:
	FDelegateHandle ToolMenusStartupHandle;
};
