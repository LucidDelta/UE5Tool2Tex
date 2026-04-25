#include "UE5Tool2TexPythonBridge.h"

#include "Dom/JsonObject.h"
#include "Interfaces/IPluginManager.h"
#include "IPythonScriptPlugin.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PythonScriptTypes.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

bool FUE5Tool2TexPythonBridge::BuildTextures(const FUE5Tool2TexPythonRequest& Request, const FLogFunction& LogFunction, FString& OutError) const
{
	IPythonScriptPlugin* PythonScriptPlugin = IPythonScriptPlugin::Get();
	if (!PythonScriptPlugin || !PythonScriptPlugin->IsPythonAvailable())
	{
		OutError = TEXT("Python support is unavailable. Enable the Python Editor Script Plugin.");
		return false;
	}

	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("UE5Tool2Tex"));
	if (!Plugin.IsValid())
	{
		OutError = TEXT("Unable to locate the UE5Tool2Tex plugin directory.");
		return false;
	}

	const FString ScriptDirectory = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Scripts"));
	const FString SitePackagesDirectory = FPaths::Combine(Plugin->GetBaseDir(), TEXT("ThirdParty"), TEXT("PythonLibs"), TEXT("site-packages"));
	const FString ManifestFile = FPaths::Combine(Request.TempDirectory, TEXT("ue5_tool_2tex_manifest.json"));

	TSharedRef<FJsonObject> ManifestObject = MakeShared<FJsonObject>();
	ManifestObject->SetStringField(TEXT("basecolor_path"), Request.BaseColorTextureFile);
	ManifestObject->SetStringField(TEXT("emissive_path"), Request.EmissiveTextureFile);
	ManifestObject->SetStringField(TEXT("normal_path"), Request.NormalTextureFile);
	ManifestObject->SetStringField(TEXT("packed_path"), Request.PackedTextureFile);
	ManifestObject->SetStringField(TEXT("roughness_path"), Request.RoughnessTextureFile);
	ManifestObject->SetStringField(TEXT("metallic_path"), Request.MetallicTextureFile);
	ManifestObject->SetStringField(TEXT("t1_output_path"), Request.T1OutputTextureFile);
	ManifestObject->SetStringField(TEXT("t2_output_path"), Request.T2OutputTextureFile);

	FString PackedLayoutString = TEXT("orm");
	if (Request.PackedLayout == EUE5Tool2TexPackedLayout::RmaLike)
	{
		PackedLayoutString = TEXT("rma");
	}
	else if (Request.PackedLayout == EUE5Tool2TexPackedLayout::MraLike)
	{
		PackedLayoutString = TEXT("mra");
	}
	ManifestObject->SetStringField(TEXT("packed_layout"), PackedLayoutString);

	FString ManifestContents;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ManifestContents);
	if (!FJsonSerializer::Serialize(ManifestObject, Writer) || !FFileHelper::SaveStringToFile(ManifestContents, *ManifestFile))
	{
		OutError = TEXT("Failed to write the Python manifest file.");
		return false;
	}

	FPythonCommandEx PythonCommand;
	PythonCommand.Flags = EPythonCommandFlags::Unattended;
	PythonCommand.ExecutionMode = EPythonCommandExecutionMode::ExecuteFile;
	PythonCommand.FileExecutionScope = EPythonFileExecutionScope::Private;
	PythonCommand.Command = FString::Printf(
		TEXT("import sys\n")
		TEXT("sys.path.insert(0, '%s')\n")
		TEXT("sys.path.insert(0, '%s')\n")
		TEXT("from ue5_tool_2tex import run_from_manifest\n")
		TEXT("run_from_manifest('%s')\n"),
		*EscapePythonString(ScriptDirectory),
		*EscapePythonString(SitePackagesDirectory),
		*EscapePythonString(ManifestFile));

	const bool bSuccess = PythonScriptPlugin->ExecPythonCommandEx(PythonCommand);
	LogPythonOutput(PythonCommand.LogOutput, LogFunction);

	if (!bSuccess)
	{
		OutError = PythonCommand.CommandResult.IsEmpty() ? TEXT("Python texture processing failed.") : PythonCommand.CommandResult;
		return false;
	}

	if (!Request.T1OutputTextureFile.IsEmpty() && !FPaths::FileExists(Request.T1OutputTextureFile))
	{
		OutError = TEXT("Python finished without producing the T1 output image.");
		return false;
	}

	if (!FPaths::FileExists(Request.T2OutputTextureFile))
	{
		OutError = TEXT("Python finished without producing the T2 output image.");
		return false;
	}

	return true;
}

FString FUE5Tool2TexPythonBridge::EscapePythonString(const FString& InString)
{
	FString Escaped = InString;
	Escaped.ReplaceInline(TEXT("\\"), TEXT("\\\\"));
	Escaped.ReplaceInline(TEXT("'"), TEXT("\\'"));
	return Escaped;
}

void FUE5Tool2TexPythonBridge::LogPythonOutput(const TArray<FPythonLogOutputEntry>& LogOutput, const FLogFunction& LogFunction)
{
	if (!LogFunction)
	{
		return;
	}

	for (const FPythonLogOutputEntry& Entry : LogOutput)
	{
		EUE5Tool2TexLogSeverity Severity = EUE5Tool2TexLogSeverity::Info;
		if (Entry.Type == EPythonLogOutputType::Warning)
		{
			Severity = EUE5Tool2TexLogSeverity::Warning;
		}
		else if (Entry.Type == EPythonLogOutputType::Error)
		{
			Severity = EUE5Tool2TexLogSeverity::Error;
		}

		LogFunction(Severity, FString::Printf(TEXT("[Python] %s"), *Entry.Output));
	}
}
