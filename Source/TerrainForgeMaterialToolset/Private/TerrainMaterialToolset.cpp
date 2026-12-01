#include "TerrainMaterialToolset.h"

#include "Interfaces/IPluginManager.h"

#include "TerrainMaterialLibrary.h"
#include "TerrainMaterialSetup.h"

#include "FileHelpers.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Landscape.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "ScopedTransaction.h"

FString UTerrainMaterialToolset::GetToolsetVersion() const
{
	// The descriptor is the version: no second copy to keep true. UE_PLUGIN_NAME is private to this module, so the
	// body stays here and not in the public header.
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT(UE_PLUGIN_NAME));
	return Plugin.IsValid() ? Plugin->GetDescriptor().VersionName : FString();
}

#define LOCTEXT_NAMESPACE "TerrainForgeMaterial"

namespace
{
	void Fail(const FString& Message)
	{
		UKismetSystemLibrary::RaiseScriptError(Message);
	}

	ALandscape* Resolve(const FString& Name)
	{
		FString Error;
		ALandscape* Landscape = TerrainMaterial::FindLandscape(TerrainMaterial::EditorWorld(), Name, Error);
		if (!Landscape)
		{
			Fail(Error);
		}
		return Landscape;
	}

	UTerrainMaterialSetup* SetupOf(const FString& Name, ALandscape*& OutLandscape, const FString& OutputPath = FString())
	{
		OutLandscape = Resolve(Name);
		if (!OutLandscape)
		{
			return nullptr;
		}
		FString Error;
		UTerrainMaterialSetup* Setup = TerrainMaterial::FindOrCreateSetup(OutLandscape, OutputPath, Error);
		if (!Setup)
		{
			Fail(Error);
		}
		return Setup;
	}

	FTerrainSetupState StateOf(UTerrainMaterialSetup* Setup, ALandscape* Landscape)
	{
		FTerrainSetupState State;
		if (!Setup)
		{
			return State;
		}
		State.SetupAsset = Setup->GetPathName();
		State.Landscape = Landscape ? Landscape->GetActorLabel() : FString();
		State.Slots = Setup->Slots;
		State.SteepSlot = Setup->SteepSlot;
		State.Options = Setup->Options;
		State.bApplied = Setup->bApplied;
		State.ParentMaterial = Setup->GeneratedParent ? Setup->GeneratedParent->GetPathName() : FString();
		State.MaterialInstance = Setup->GeneratedInstance ? Setup->GeneratedInstance->GetPathName() : FString();
		State.PreviousMaterial = Setup->PreviousLandscapeMaterial.ToString();
		State.Report = TerrainMaterial::ValidateSetup(Setup, Landscape);
		return State;
	}

	FTerrainSlotState SlotStateOf(UTerrainMaterialSetup* Setup, const FString& SlotName)
	{
		FTerrainSlotState State;
		const FTerrainMaterialSlot* Slot = Setup ? Setup->FindSlot(SlotName) : nullptr;
		if (!Slot)
		{
			TArray<FString> Names;
			if (Setup)
			{
				for (const FTerrainMaterialSlot& S : Setup->Slots)
				{
					Names.Add(S.LayerName.ToString());
				}
			}
			Names.Add(TerrainMaterial::SteepSlotName());
			Fail(FString::Printf(TEXT("No slot '%s'. The slots are: %s. Call GetSetup to see them."), *SlotName, *FString::Join(Names, TEXT(", "))));
			return State;
		}
		State.Slot = *Slot;
		State.Report = TerrainMaterial::ValidateSlot(*Slot, Setup->Options);
		return State;
	}
}

TArray<FTerrainLandscapeInfo> UTerrainMaterialToolset::ListLandscapes()
{
	TArray<FTerrainLandscapeInfo> Out;
	for (ALandscape* Landscape : TerrainMaterial::ListLandscapes(TerrainMaterial::EditorWorld()))
	{
		Out.Add(TerrainMaterial::DescribeLandscape(Landscape));
	}
	return Out;
}

TArray<FName> UTerrainMaterialToolset::ListLayers(const FString& Landscape)
{
	ALandscape* Found = Resolve(Landscape);
	return Found ? TerrainMaterial::DiscoverLayers(Found) : TArray<FName>();
}

TArray<FTerrainSurfaceCandidate> UTerrainMaterialToolset::FindSurfaces(ETerrainSurfaceType SurfaceType, const FString& SearchPath, int32 MaxResults)
{
	return TerrainMaterial::FindSurfaces(SurfaceType, SearchPath, MaxResults);
}

FTerrainSlotReport UTerrainMaterialToolset::InspectSurface(const FString& AssetPath, const TArray<FString>& TexturePaths, bool bDisplacement)
{
	FTerrainMaterialSlot Slot;
	Slot.LayerName = TEXT("Inspected");
	FString Error;
	if (!AssetPath.TrimStartAndEnd().IsEmpty())
	{
		UMaterialInterface* Material = nullptr;
		if (!TerrainMaterial::MapsFromAssetPath(AssetPath, Slot.Maps, Material, Error))
		{
			Fail(Error);
			return FTerrainSlotReport();
		}
		Slot.SourceMaterial = Material;
	}
	else if (!TexturePaths.IsEmpty())
	{
		TArray<UTexture2D*> Textures;
		for (const FString& Path : TexturePaths)
		{
			FString Object = Path.TrimStartAndEnd();
			if (!Object.Contains(TEXT(".")))
			{
				Object += TEXT(".") + FPackageName::GetShortName(Object);
			}
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Object, nullptr, LOAD_NoWarn);
			if (!Texture)
			{
				Fail(FString::Printf(TEXT("No texture at '%s'. Call FindSurfaces for paths that exist."), *Path));
				return FTerrainSlotReport();
			}
			Textures.Add(Texture);
		}
		Slot.Maps = TerrainMaterial::MapsFromTextures(Textures);
	}
	else
	{
		Fail(TEXT("Give AssetPath or TexturePaths. Call FindSurfaces for candidates."));
		return FTerrainSlotReport();
	}
	FTerrainMaterialOptions Options;
	Options.bDisplacement = bDisplacement;
	FTerrainSlotReport Report = TerrainMaterial::ValidateSlot(Slot, Options);
	Report.Slot = AssetPath.IsEmpty() ? FString(TEXT("(textures)")) : AssetPath;
	return Report;
}

FTerrainSetupState UTerrainMaterialToolset::GetSetup(const FString& Landscape, const FString& OutputPath)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found, OutputPath);
	return StateOf(Setup, Found);
}

FTerrainSlotState UTerrainMaterialToolset::GetSlot(const FString& Landscape, const FString& Slot)
{
	ALandscape* Found = nullptr;
	return SlotStateOf(SetupOf(Landscape, Found), Slot);
}

FTerrainSlotState UTerrainMaterialToolset::SetSlotSurface(const FString& Landscape, const FString& Slot, const FString& AssetPath, const TArray<FString>& TexturePaths)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	if (!Setup)
	{
		return FTerrainSlotState();
	}
	if (AssetPath.TrimStartAndEnd().IsEmpty() && TexturePaths.IsEmpty())
	{
		Fail(TEXT("Give AssetPath or TexturePaths. To empty a slot call ClearSlot."));
		return FTerrainSlotState();
	}
	FString Error;
	if (!TerrainMaterial::AssignSurface(Setup, Slot, AssetPath, TexturePaths, Error))
	{
		Fail(Error);
		return FTerrainSlotState();
	}
	return SlotStateOf(Setup, Slot);
}

FTerrainSlotState UTerrainMaterialToolset::ClearSlot(const FString& Landscape, const FString& Slot)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	if (!Setup)
	{
		return FTerrainSlotState();
	}
	FString Error;
	if (!TerrainMaterial::AssignMaps(Setup, Slot, FTerrainSurfaceMaps(), nullptr, Error))
	{
		Fail(Error);
		return FTerrainSlotState();
	}
	return SlotStateOf(Setup, Slot);
}

FTerrainSlotState UTerrainMaterialToolset::SetSlotParameters(const FString& Landscape, const FString& Slot, const FTerrainSlotParameters& Parameters)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	FTerrainMaterialSlot* Target = Setup ? Setup->FindSlot(Slot) : nullptr;
	if (!Target)
	{
		return SlotStateOf(Setup, Slot); // raises the error with the slot names
	}
	if (Parameters.TileSizeMeters < 0.1f || Parameters.TileSizeMeters > 200.f)
	{
		Fail(FString::Printf(TEXT("TileSizeMeters %.3f is outside 0.1..200 m."), Parameters.TileSizeMeters));
		return FTerrainSlotState();
	}
	const FScopedTransaction Transaction(LOCTEXT("SetSlotParameters", "Terrain Slot Parameters"));
	Setup->Modify();
	Target->Parameters = Parameters;
	Target->Parameters.HeightBlendSharpness = FMath::Clamp(Parameters.HeightBlendSharpness, 0.f, 32.f);
	Target->Parameters.DisplacementCm = FMath::Clamp(Parameters.DisplacementCm, 0.f, 100.f);
	Setup->MarkPackageDirty();
	return SlotStateOf(Setup, Slot);
}

FTerrainMaterialOptions UTerrainMaterialToolset::GetOptions(const FString& Landscape)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	return Setup ? Setup->Options : FTerrainMaterialOptions();
}

FTerrainSetupState UTerrainMaterialToolset::SetOptions(const FString& Landscape, const FTerrainMaterialOptions& Options)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	if (!Setup)
	{
		return FTerrainSetupState();
	}
	if (!Options.OutputPath.IsEmpty() && !FPackageName::IsValidLongPackageName(Options.OutputPath))
	{
		Fail(FString::Printf(TEXT("OutputPath '%s' is not a content folder such as /Game/Maps/MyLevel_Material. Leave it empty for the default."), *Options.OutputPath));
		return FTerrainSetupState();
	}
	const FScopedTransaction Transaction(LOCTEXT("SetOptions", "Terrain Material Options"));
	Setup->Modify();
	Setup->Options = Options;
	Setup->MarkPackageDirty();
	return StateOf(Setup, Found);
}

FTerrainSetupReport UTerrainMaterialToolset::ValidateSetup(const FString& Landscape)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	return Setup ? TerrainMaterial::ValidateSetup(Setup, Found) : FTerrainSetupReport();
}

FTerrainSetupState UTerrainMaterialToolset::SaveSetup(const FString& Landscape)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	if (!Setup)
	{
		return FTerrainSetupState();
	}
	if (!UEditorLoadingAndSavingUtils::SavePackages({ Setup->GetPackage() }, false))
	{
		Fail(FString::Printf(TEXT("%s did not save. Is the folder writable, or is the file checked out elsewhere?"), *Setup->GetPathName()));
	}
	return StateOf(Setup, Found);
}

FString UTerrainMaterialToolset::OpenWizard(const FString& Landscape)
{
	ALandscape* Found = Resolve(Landscape);
	if (!Found)
	{
		return FString();
	}
	if (!TerrainMaterial::OpenWizard(Found))
	{
		Fail(TEXT("The editor has no UI (it runs headless), so the wizard cannot open. Use the other tools instead."));
		return FString();
	}
	return TEXT("Landscape Material");
}

FTerrainApplyResult UTerrainMaterialToolset::Apply(const FString& Landscape, bool bSave, bool bWaitForCompile)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	if (!Setup)
	{
		return FTerrainApplyResult();
	}
	TerrainMaterial::FApplyOptions Options;
	Options.bSaveAssets = bSave;
	Options.bWaitForCompile = bWaitForCompile;
	FTerrainApplyResult Result = TerrainMaterial::Apply(Setup, Found, Options);
	if (!Result.bSucceeded)
	{
		Fail(Result.Message + TEXT(" Call ValidateSetup for the full report."));
	}
	return Result;
}

FTerrainApplyResult UTerrainMaterialToolset::Revert(const FString& Landscape, bool bSave)
{
	ALandscape* Found = nullptr;
	UTerrainMaterialSetup* Setup = SetupOf(Landscape, Found);
	if (!Setup)
	{
		return FTerrainApplyResult();
	}
	FTerrainApplyResult Result = TerrainMaterial::Revert(Setup, Found, bSave);
	if (!Result.bSucceeded)
	{
		Fail(Result.Message + TEXT(" Call GetSetup: bApplied says whether there is anything to revert."));
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
