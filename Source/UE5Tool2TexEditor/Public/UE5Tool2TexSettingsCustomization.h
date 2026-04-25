#pragma once

#include "IDetailCustomization.h"

class IPropertyHandle;

class FUE5Tool2TexSettingsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

private:
	void CustomizeFolderProperty(class IDetailCategoryBuilder& CategoryBuilder, const TSharedPtr<IPropertyHandle>& PropertyHandle) const;
	void OnUseCurrentFolder(TSharedPtr<IPropertyHandle> PropertyHandle) const;
	void OnOpenFolder(TSharedPtr<IPropertyHandle> PropertyHandle) const;
	static FString GetCurrentContentBrowserFolder();

private:
	TSharedPtr<IPropertyHandle> InputFolderHandle;
	TSharedPtr<IPropertyHandle> OutputFolderHandle;
};
