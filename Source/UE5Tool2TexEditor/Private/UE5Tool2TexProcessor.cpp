#include "UE5Tool2TexProcessor.h"

#include "AssetExportTask.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "AssetViewUtils.h"
#include "AutomatedAssetImportData.h"
#include "Engine/Texture2D.h"
#include "Exporters/Exporter.h"
#include "Factories/TextureFactory.h"
#include "HAL/FileManager.h"
#include "MaterialEditingLibrary.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "Modules/ModuleManager.h"
#include "ObjectTools.h"
#include "UE5Tool2TexNameUtils.h"
#include "UE5Tool2TexSettings.h"

namespace UE5Tool2TexProcessor
{
	const FName T1ParameterName(TEXT("T1"));
	const FName T2ParameterName(TEXT("T2"));

	struct FCandidate
	{
		FAssetData AssetData;
		FString AssetName;
		FString CoreName;
		FString CoreKey;
		EUE5Tool2TexSemantic Semantic = EUE5Tool2TexSemantic::Unknown;
		EUE5Tool2TexPackedLayout PackedLayout = EUE5Tool2TexPackedLayout::Unknown;
		int32 MatchPriority = 0;
	};

	struct FGroup
	{
		FString CoreName;
		FString CoreKey;
		TArray<FCandidate> BaseColors;
		TArray<FCandidate> Normals;
		TArray<FCandidate> PackedMaps;
		TArray<FCandidate> EmissiveMaps;
		TArray<FCandidate> RoughnessMaps;
		TArray<FCandidate> MetallicMaps;
	};

	FString MakePackageName(const FString& FolderPath, const FString& AssetName)
	{
		return FolderPath.EndsWith(TEXT("/")) ? (FolderPath + AssetName) : (FolderPath + TEXT("/") + AssetName);
	}

	FString MakeObjectPath(const FString& PackageName)
	{
		const FString AssetName = FPackageName::GetLongPackageAssetName(PackageName);
		return PackageName + TEXT(".") + AssetName;
	}

	void SortCandidates(TArray<FCandidate>& Candidates)
	{
		Candidates.Sort([](const FCandidate& Left, const FCandidate& Right)
		{
			if (Left.MatchPriority != Right.MatchPriority)
			{
				return Left.MatchPriority > Right.MatchPriority;
			}
			return Left.AssetName < Right.AssetName;
		});
	}

	const FCandidate* GetPrimaryCandidate(TArray<FCandidate>& Candidates)
	{
		SortCandidates(Candidates);
		return Candidates.IsEmpty() ? nullptr : &Candidates[0];
	}

	void CollectWarningsForDuplicates(
		FUE5Tool2TexProcessor const* Processor,
		const FUE5Tool2TexProcessor::FLogFunction& LogFunction,
		const FString& CoreName,
		const TCHAR* Label,
		TArray<FCandidate>& Candidates)
	{
		if (Candidates.Num() <= 1)
		{
			return;
		}

		SortCandidates(Candidates);
		TArray<FString> Names;
		for (const FCandidate& Candidate : Candidates)
		{
			Names.Add(Candidate.AssetName);
		}

		Processor->Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, FString::Printf(
			TEXT("Group '%s' has multiple %s textures. Using '%s'. Candidates: %s"),
			*CoreName,
			Label,
			*Candidates[0].AssetName,
			*FString::Join(Names, TEXT(", "))));
	}

	bool DoesPackageExist(const FAssetRegistryModule& AssetRegistryModule, const FString& PackageName, const TSet<FString>& ReservedPackageNames)
	{
		if (ReservedPackageNames.Contains(PackageName))
		{
			return true;
		}

		return AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(MakeObjectPath(PackageName))).IsValid();
	}

	int32 FindAvailableIndex(
		const FAssetRegistryModule& AssetRegistryModule,
		const FString& OutputFolder,
		const FString& CoreName,
		const TSet<FString>& ReservedPackageNames)
	{
		for (int32 Index = 1; Index < 10000; ++Index)
		{
			const FString Prefix = FUE5Tool2TexNameUtils::MakeIndexedPrefix(CoreName, Index);
			const FString T1Package = MakePackageName(OutputFolder, Prefix + TEXT("_T1"));
			const FString T2Package = MakePackageName(OutputFolder, Prefix + TEXT("_T2"));
			const FString InstPackage = MakePackageName(OutputFolder, Prefix + TEXT("_Inst"));

			if (!DoesPackageExist(AssetRegistryModule, T1Package, ReservedPackageNames)
				&& !DoesPackageExist(AssetRegistryModule, T2Package, ReservedPackageNames)
				&& !DoesPackageExist(AssetRegistryModule, InstPackage, ReservedPackageNames))
			{
				return Index;
			}
		}

		return INDEX_NONE;
	}

	bool ExportTextureToPng(UTexture2D* Texture, const FString& TargetFilename)
	{
		if (!Texture)
		{
			return false;
		}

		UAssetExportTask* ExportTask = NewObject<UAssetExportTask>();
		ExportTask->Object = Texture;
		ExportTask->Filename = TargetFilename;
		ExportTask->bAutomated = true;
		ExportTask->bPrompt = false;
		ExportTask->bReplaceIdentical = true;
		ExportTask->Exporter = UExporter::FindExporter(Texture, TEXT("PNG"));
		if (!ExportTask->Exporter)
		{
			return false;
		}
		return UExporter::RunAssetExportTask(ExportTask);
	}

	UTexture2D* ImportTexture(const FString& SourceFilename, const FString& DestinationPath)
	{
		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");

		UAutomatedAssetImportData* ImportData = NewObject<UAutomatedAssetImportData>();
		ImportData->GroupName = TEXT("UE5Tool2TexImport");
		ImportData->DestinationPath = DestinationPath;
		ImportData->bReplaceExisting = true;
		ImportData->Filenames.Add(SourceFilename);
		ImportData->Factory = NewObject<UTextureFactory>(ImportData);
		ImportData->Initialize(nullptr);

		const TArray<UObject*> ImportedAssets = AssetToolsModule.Get().ImportAssetsAutomated(ImportData);
		return ImportedAssets.IsEmpty() ? nullptr : Cast<UTexture2D>(ImportedAssets[0]);
	}

	void ConfigurePackedTexture(UTexture2D* Texture)
	{
		if (!Texture)
		{
			return;
		}

		Texture->Modify();
		Texture->SRGB = false;
		Texture->CompressionSettings = TC_Default;
		Texture->PostEditChange();
		Texture->MarkPackageDirty();
	}

	void DeleteCreatedAssets(const TArray<UObject*>& CreatedAssets)
	{
		if (CreatedAssets.Num() > 0)
		{
			ObjectTools::ForceDeleteObjects(CreatedAssets, false);
		}
	}

	void DeleteTempDirectory(const FString& TempDirectory)
	{
		IFileManager::Get().DeleteDirectory(*TempDirectory, false, true);
	}
}

FUE5Tool2TexRunResult FUE5Tool2TexProcessor::Run(const UUE5Tool2TexSettings& Settings, const FLogFunction& LogFunction) const
{
	using namespace UE5Tool2TexProcessor;

	FUE5Tool2TexRunResult Result;

	const FString InputFolder = FUE5Tool2TexNameUtils::NormalizeContentPath(Settings.InputFolder);
	const FString OutputFolder = FUE5Tool2TexNameUtils::NormalizeContentPath(Settings.OutputFolder);

	FText ValidationError;
	if (!FPackageName::IsValidLongPackageName(InputFolder, false, &ValidationError))
	{
		Result.bValidationFailed = true;
		Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Input folder is not a valid content path: %s"), *ValidationError.ToString()));
		return Result;
	}

	if (!AssetViewUtils::DoesFolderExist(InputFolder))
	{
		Result.bValidationFailed = true;
		Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Input folder '%s' does not exist."), *InputFolder));
		return Result;
	}

	if (!FPackageName::IsValidLongPackageName(OutputFolder, false, &ValidationError))
	{
		Result.bValidationFailed = true;
		Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Output folder is not a valid content path: %s"), *ValidationError.ToString()));
		return Result;
	}

	if (!AssetViewUtils::DoesFolderExist(OutputFolder))
	{
		Log(LogFunction, EUE5Tool2TexLogSeverity::Info, FString::Printf(TEXT("Output folder '%s' does not exist yet and will be created when assets are saved."), *OutputFolder));
	}

	UMaterialInstanceConstant* ReferenceMaterialInstance = Settings.ReferenceMaterialInstance.LoadSynchronous();
	if (!ReferenceMaterialInstance)
	{
		Result.bValidationFailed = true;
		Log(LogFunction, EUE5Tool2TexLogSeverity::Error, TEXT("Reference material instance is not set or failed to load."));
		return Result;
	}

	TArray<FName> TextureParameterNames;
	UMaterialEditingLibrary::GetTextureParameterNames(ReferenceMaterialInstance, TextureParameterNames);
	if (!TextureParameterNames.Contains(T1ParameterName))
	{
		Result.bValidationFailed = true;
		Log(LogFunction, EUE5Tool2TexLogSeverity::Error, TEXT("Reference material instance is missing texture parameter 'T1'."));
		return Result;
	}

	if (!TextureParameterNames.Contains(T2ParameterName))
	{
		Result.bValidationFailed = true;
		Log(LogFunction, EUE5Tool2TexLogSeverity::Error, TEXT("Reference material instance is missing texture parameter 'T2'."));
		return Result;
	}

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.bRecursiveClasses = true;
	Filter.PackagePaths.Add(*InputFolder);
	Filter.ClassPaths.Add(UTexture2D::StaticClass()->GetClassPathName());

	TArray<FAssetData> SourceAssets;
	AssetRegistryModule.Get().GetAssets(Filter, SourceAssets);
	if (SourceAssets.IsEmpty())
	{
		Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, FString::Printf(TEXT("No Texture2D assets were found in '%s'."), *InputFolder));
		return Result;
	}

	TMap<FString, FGroup> GroupsByKey;
	for (const FAssetData& AssetData : SourceAssets)
	{
		const FString AssetName = AssetData.AssetName.ToString();
		const FUE5Tool2TexNameInfo NameInfo = FUE5Tool2TexNameUtils::AnalyzeAssetName(AssetName);
		if (NameInfo.Semantic == EUE5Tool2TexSemantic::Unknown)
		{
			continue;
		}

		FCandidate Candidate;
		Candidate.AssetData = AssetData;
		Candidate.AssetName = AssetName;
		Candidate.CoreName = NameInfo.CoreName;
		Candidate.CoreKey = NameInfo.CoreKey;
		Candidate.Semantic = NameInfo.Semantic;
		Candidate.PackedLayout = NameInfo.PackedLayout;
		Candidate.MatchPriority = NameInfo.MatchPriority;

		FGroup& Group = GroupsByKey.FindOrAdd(Candidate.CoreKey);
		Group.CoreName = Candidate.CoreName;
		Group.CoreKey = Candidate.CoreKey;

		switch (Candidate.Semantic)
		{
		case EUE5Tool2TexSemantic::BaseColor:
			Group.BaseColors.Add(Candidate);
			break;
		case EUE5Tool2TexSemantic::Normal:
			Group.Normals.Add(Candidate);
			break;
		case EUE5Tool2TexSemantic::Packed:
			Group.PackedMaps.Add(Candidate);
			break;
		case EUE5Tool2TexSemantic::Emissive:
			Group.EmissiveMaps.Add(Candidate);
			break;
		case EUE5Tool2TexSemantic::Roughness:
			Group.RoughnessMaps.Add(Candidate);
			break;
		case EUE5Tool2TexSemantic::Metallic:
			Group.MetallicMaps.Add(Candidate);
			break;
		default:
			break;
		}
	}

	TArray<FString> SortedGroupKeys;
	GroupsByKey.GetKeys(SortedGroupKeys);
	SortedGroupKeys.Sort();
	Result.GroupsFound = SortedGroupKeys.Num();

	if (SortedGroupKeys.IsEmpty())
	{
		Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, TEXT("No recognizable texture groups were found after name normalization."));
		return Result;
	}

	FUE5Tool2TexPythonBridge PythonBridge;
	FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	TSet<FString> ReservedPackageNames;
	TArray<UPackage*> PackagesToSave;
	FScopedSlowTask SlowTask(static_cast<float>(SortedGroupKeys.Num()), NSLOCTEXT("UE5Tool2TexProcessor", "ProcessingGroups", "Processing texture groups..."));
	SlowTask.MakeDialog(true);

	for (const FString& GroupKey : SortedGroupKeys)
	{
		if (SlowTask.ShouldCancel())
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, TEXT("Processing was cancelled."));
			break;
		}

		FGroup& Group = GroupsByKey.FindChecked(GroupKey);
		SlowTask.EnterProgressFrame(1.0f, FText::FromString(FString::Printf(TEXT("Processing %s"), *Group.CoreName)));

		CollectWarningsForDuplicates(this, LogFunction, Group.CoreName, TEXT("base color"), Group.BaseColors);
		CollectWarningsForDuplicates(this, LogFunction, Group.CoreName, TEXT("normal"), Group.Normals);
		CollectWarningsForDuplicates(this, LogFunction, Group.CoreName, TEXT("packed"), Group.PackedMaps);
		CollectWarningsForDuplicates(this, LogFunction, Group.CoreName, TEXT("emissive"), Group.EmissiveMaps);
		CollectWarningsForDuplicates(this, LogFunction, Group.CoreName, TEXT("roughness"), Group.RoughnessMaps);
		CollectWarningsForDuplicates(this, LogFunction, Group.CoreName, TEXT("metallic"), Group.MetallicMaps);

		const FCandidate* BaseColorCandidate = GetPrimaryCandidate(Group.BaseColors);
		const FCandidate* NormalCandidate = GetPrimaryCandidate(Group.Normals);
		const FCandidate* PackedCandidate = GetPrimaryCandidate(Group.PackedMaps);
		const FCandidate* EmissiveCandidate = GetPrimaryCandidate(Group.EmissiveMaps);
		const FCandidate* RoughnessCandidate = GetPrimaryCandidate(Group.RoughnessMaps);
		const FCandidate* MetallicCandidate = GetPrimaryCandidate(Group.MetallicMaps);

		bool bShouldSkip = false;
		if (!BaseColorCandidate)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, FString::Printf(TEXT("Skipping group '%s': missing base color texture."), *Group.CoreName));
			bShouldSkip = true;
		}
		if (!NormalCandidate)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, FString::Printf(TEXT("Skipping group '%s': missing normal texture."), *Group.CoreName));
			bShouldSkip = true;
		}
		if (!PackedCandidate && !RoughnessCandidate)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, FString::Printf(TEXT("Skipping group '%s': missing packed ORM/RMA/MRA or separate roughness texture."), *Group.CoreName));
			bShouldSkip = true;
		}

		if (bShouldSkip)
		{
			++Result.GroupsSkipped;
			continue;
		}

		if (!PackedCandidate && !MetallicCandidate)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, FString::Printf(TEXT("Group '%s' has no metallic source. T2 green channel will default to black."), *Group.CoreName));
		}

		if (EmissiveCandidate)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Info, FString::Printf(TEXT("Group '%s' will use emissive '%s' to drive T1 alpha from its red channel."), *Group.CoreName, *EmissiveCandidate->AssetName));
		}

		const int32 UniqueIndex = FindAvailableIndex(AssetRegistryModule, OutputFolder, Group.CoreName, ReservedPackageNames);
		if (UniqueIndex == INDEX_NONE)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Skipping group '%s': unable to reserve a unique output index."), *Group.CoreName));
			++Result.GroupsSkipped;
			continue;
		}

		const FString Prefix = FUE5Tool2TexNameUtils::MakeIndexedPrefix(Group.CoreName, UniqueIndex);
		const FString T1AssetName = Prefix + TEXT("_T1");
		const FString T2AssetName = Prefix + TEXT("_T2");
		const FString MaterialInstanceName = Prefix + TEXT("_Inst");

		TArray<UObject*> CreatedAssetsForGroup;
		TArray<FString> ReservedForGroup;
		const FString TempDirectory = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UE5Tool2TexTemp"), Prefix);
		IFileManager::Get().MakeDirectory(*TempDirectory, true);

		UTexture2D* BaseTexture = Cast<UTexture2D>(BaseColorCandidate->AssetData.GetAsset());
		UTexture2D* NormalTexture = Cast<UTexture2D>(NormalCandidate->AssetData.GetAsset());
		UTexture2D* PackedTexture = PackedCandidate ? Cast<UTexture2D>(PackedCandidate->AssetData.GetAsset()) : nullptr;
		UTexture2D* EmissiveTexture = EmissiveCandidate ? Cast<UTexture2D>(EmissiveCandidate->AssetData.GetAsset()) : nullptr;
		UTexture2D* RoughnessTexture = RoughnessCandidate ? Cast<UTexture2D>(RoughnessCandidate->AssetData.GetAsset()) : nullptr;
		UTexture2D* MetallicTexture = MetallicCandidate ? Cast<UTexture2D>(MetallicCandidate->AssetData.GetAsset()) : nullptr;

		if (!BaseTexture || !NormalTexture || (PackedCandidate && !PackedTexture) || (EmissiveCandidate && !EmissiveTexture) || (RoughnessCandidate && !RoughnessTexture) || (MetallicCandidate && !MetallicTexture))
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Skipping group '%s': one or more source textures failed to load."), *Group.CoreName));
			DeleteTempDirectory(TempDirectory);
			++Result.GroupsSkipped;
			continue;
		}

		const FString T1PackageName = MakePackageName(OutputFolder, T1AssetName);

		const FString NormalFile = FPaths::Combine(TempDirectory, TEXT("normal.png"));
		if (!ExportTextureToPng(NormalTexture, NormalFile))
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to export normal texture '%s'."), *NormalCandidate->AssetName));
			DeleteCreatedAssets(CreatedAssetsForGroup);
			DeleteTempDirectory(TempDirectory);
			++Result.GroupsSkipped;
			continue;
		}
		FString PackedFile;
		if (PackedTexture)
		{
			PackedFile = FPaths::Combine(TempDirectory, TEXT("packed.png"));
			if (!ExportTextureToPng(PackedTexture, PackedFile))
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to export packed texture '%s'."), *PackedCandidate->AssetName));
				DeleteCreatedAssets(CreatedAssetsForGroup);
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}
		}

		FString RoughnessFile;
		if (RoughnessTexture)
		{
			RoughnessFile = FPaths::Combine(TempDirectory, TEXT("roughness.png"));
			if (!ExportTextureToPng(RoughnessTexture, RoughnessFile))
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to export roughness texture '%s'."), *RoughnessCandidate->AssetName));
				DeleteCreatedAssets(CreatedAssetsForGroup);
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}
		}

		FString MetallicFile;
		if (MetallicTexture)
		{
			MetallicFile = FPaths::Combine(TempDirectory, TEXT("metallic.png"));
			if (!ExportTextureToPng(MetallicTexture, MetallicFile))
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to export metallic texture '%s'."), *MetallicCandidate->AssetName));
				DeleteCreatedAssets(CreatedAssetsForGroup);
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}
		}

		FString BaseColorFile;
		FString EmissiveFile;
		if (EmissiveTexture)
		{
			BaseColorFile = FPaths::Combine(TempDirectory, TEXT("basecolor.png"));
			if (!ExportTextureToPng(BaseTexture, BaseColorFile))
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to export base color texture '%s' for emissive alpha packing."), *BaseColorCandidate->AssetName));
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}

			EmissiveFile = FPaths::Combine(TempDirectory, TEXT("emissive.png"));
			if (!ExportTextureToPng(EmissiveTexture, EmissiveFile))
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to export emissive texture '%s'."), *EmissiveCandidate->AssetName));
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}
		}

		UTexture2D* T1Texture = nullptr;
		const FString T1File = EmissiveTexture ? FPaths::Combine(TempDirectory, T1AssetName + TEXT(".png")) : FString();
		const FString T2File = FPaths::Combine(TempDirectory, T2AssetName + TEXT(".png"));
		FUE5Tool2TexPythonRequest PythonRequest;
		PythonRequest.TempDirectory = TempDirectory;
		PythonRequest.BaseColorTextureFile = BaseColorFile;
		PythonRequest.EmissiveTextureFile = EmissiveFile;
		PythonRequest.NormalTextureFile = NormalFile;
		PythonRequest.PackedTextureFile = PackedFile;
		PythonRequest.RoughnessTextureFile = RoughnessFile;
		PythonRequest.MetallicTextureFile = MetallicFile;
		PythonRequest.T1OutputTextureFile = T1File;
		PythonRequest.T2OutputTextureFile = T2File;
		PythonRequest.PackedLayout = PackedCandidate ? PackedCandidate->PackedLayout : EUE5Tool2TexPackedLayout::Unknown;

		FString PythonError;
		if (!PythonBridge.BuildTextures(PythonRequest, LogFunction, PythonError))
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to build textures for group '%s': %s"), *Group.CoreName, *PythonError));
			DeleteTempDirectory(TempDirectory);
			++Result.GroupsSkipped;
			continue;
		}

		if (EmissiveTexture)
		{
			T1Texture = ImportTexture(T1File, OutputFolder);
			if (!T1Texture)
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to import T1 texture with emissive alpha for group '%s'."), *Group.CoreName));
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}
		}
		else
		{
			UObject* T1Object = AssetToolsModule.Get().DuplicateAsset(T1AssetName, OutputFolder, BaseTexture);
			T1Texture = Cast<UTexture2D>(T1Object);
			if (!T1Texture)
			{
				Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to duplicate base color texture for group '%s'."), *Group.CoreName));
				DeleteTempDirectory(TempDirectory);
				++Result.GroupsSkipped;
				continue;
			}
		}

		CreatedAssetsForGroup.Add(T1Texture);
		ReservedForGroup.Add(T1PackageName);

		UTexture2D* T2Texture = ImportTexture(T2File, OutputFolder);
		if (!T2Texture)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to import packed T2 texture for group '%s'."), *Group.CoreName));
			DeleteCreatedAssets(CreatedAssetsForGroup);
			DeleteTempDirectory(TempDirectory);
			++Result.GroupsSkipped;
			continue;
		}

		ConfigurePackedTexture(T2Texture);
		CreatedAssetsForGroup.Add(T2Texture);
		ReservedForGroup.Add(MakePackageName(OutputFolder, T2AssetName));

		UObject* MaterialObject = AssetToolsModule.Get().DuplicateAsset(MaterialInstanceName, OutputFolder, ReferenceMaterialInstance);
		UMaterialInstanceConstant* DuplicatedMaterialInstance = Cast<UMaterialInstanceConstant>(MaterialObject);
		if (!DuplicatedMaterialInstance)
		{
			Log(LogFunction, EUE5Tool2TexLogSeverity::Error, FString::Printf(TEXT("Failed to duplicate reference material instance for group '%s'."), *Group.CoreName));
			DeleteCreatedAssets(CreatedAssetsForGroup);
			DeleteTempDirectory(TempDirectory);
			++Result.GroupsSkipped;
			continue;
		}

		CreatedAssetsForGroup.Add(DuplicatedMaterialInstance);
		ReservedForGroup.Add(MakePackageName(OutputFolder, MaterialInstanceName));

		DuplicatedMaterialInstance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(T1ParameterName), T1Texture);
		DuplicatedMaterialInstance->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(T2ParameterName), T2Texture);

		UMaterialEditingLibrary::UpdateMaterialInstance(DuplicatedMaterialInstance);
		DuplicatedMaterialInstance->MarkPackageDirty();

		for (UObject* CreatedAsset : CreatedAssetsForGroup)
		{
			if (CreatedAsset && CreatedAsset->GetOutermost())
			{
				PackagesToSave.AddUnique(CreatedAsset->GetOutermost());
				Result.CreatedAssets.Add(FAssetData(CreatedAsset));
			}
		}

		for (const FString& ReservedPackageName : ReservedForGroup)
		{
			ReservedPackageNames.Add(ReservedPackageName);
		}

		Result.GroupsProcessed++;
		Result.TexturesCreated += 2;
		Result.MaterialInstancesCreated += 1;

		Log(LogFunction, EUE5Tool2TexLogSeverity::Info, FString::Printf(
			TEXT("Processed '%s' -> %s, %s, %s"),
			*Group.CoreName,
			*T1AssetName,
			*T2AssetName,
			*MaterialInstanceName));

		DeleteTempDirectory(TempDirectory);
	}

	if (PackagesToSave.Num() > 0 && !AssetViewUtils::SavePackages(PackagesToSave))
	{
		Log(LogFunction, EUE5Tool2TexLogSeverity::Warning, TEXT("Some generated packages could not be saved automatically."));
	}

	Log(LogFunction, EUE5Tool2TexLogSeverity::Info, FString::Printf(
		TEXT("Run complete. Groups found: %d, processed: %d, skipped: %d, textures created: %d, material instances created: %d."),
		Result.GroupsFound,
		Result.GroupsProcessed,
		Result.GroupsSkipped,
		Result.TexturesCreated,
		Result.MaterialInstancesCreated));

	return Result;
}

void FUE5Tool2TexProcessor::Log(const FLogFunction& LogFunction, const EUE5Tool2TexLogSeverity Severity, const FString& Message) const
{
	if (Severity == EUE5Tool2TexLogSeverity::Error)
	{
		UE_LOG(LogUE5Tool2Tex, Error, TEXT("%s"), *Message);
	}
	else if (Severity == EUE5Tool2TexLogSeverity::Warning)
	{
		UE_LOG(LogUE5Tool2Tex, Warning, TEXT("%s"), *Message);
	}
	else
	{
		UE_LOG(LogUE5Tool2Tex, Display, TEXT("%s"), *Message);
	}

	if (LogFunction)
	{
		LogFunction(Severity, Message);
	}
}
