// Every tool called through the toolset registry with JSON arguments, as an MCP client calls it.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TerrainMaterialLibrary.h"
#include "TerrainMaterialSetup.h"
#include "TerrainMaterialTestUtils.h"
#include "TerrainMaterialToolset.h"

#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Landscape.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Runtime/Launch/Resources/Version.h"
#include "ToolsetRegistry/UToolsetRegistry.h"
// 5.9 moved the tool call result into the AsyncFunctionResult module; the fields read here are the same.
#if ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 9)
#include "AsyncFunctionResult/AsyncFunctionResultString.h"
using FTerrainMaterialToolResult = UAsyncFunctionResultString;
#else
#include "ToolsetRegistry/ToolCallAsyncResultString.h"
using FTerrainMaterialToolResult = UToolCallAsyncResultString;
#endif

namespace
{
	const TCHAR* ToolsetName = TEXT("TerrainForgeMaterialToolset.TerrainMaterialToolset");

	struct FCall
	{
		bool bOk = false;
		FString Error;
		FString Json;
		TSharedPtr<FJsonValue> Value;
	};

	FCall Run(const FString& Tool, const FString& Arguments)
	{
		FCall Call;
		FTerrainMaterialToolResult* Result = UToolsetRegistry::ExecuteTool(ToolsetName, Tool, Arguments);
		if (!Result)
		{
			Call.Error = TEXT("no result object");
			return Call;
		}
		Result->AddToRoot();
		const double Deadline = FPlatformTime::Seconds() + 60.0;
		while (!Result->bIsComplete && FPlatformTime::Seconds() < Deadline)
		{
			FTSTicker::GetCoreTicker().Tick(0.01f);
			FPlatformProcess::Sleep(0.005f);
		}
		Call.Error = Result->bIsComplete ? Result->Error : TEXT("timed out");
		Call.Json = Result->Value;
		Call.bOk = Result->bIsComplete && Result->Error.IsEmpty();
		Result->RemoveFromRoot();
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Call.Json);
		FJsonSerializer::Deserialize(Reader, Call.Value);
		return Call;
	}

	FString Quote(const FString& S)
	{
		return TEXT("\"") + S.ReplaceCharWithEscapedChar() + TEXT("\"");
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerrainMaterialToolsetTest, "TerrainMaterial.Toolset.RoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTerrainMaterialToolsetTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("toolset registered"), UToolsetRegistry::IsAvailable() && UToolsetRegistry::IsToolsetClassRegistered(UTerrainMaterialToolset::StaticClass())))
	{
		return false;
	}
	const FString Schema = UToolsetRegistry::GetToolsetJsonSchema(UTerrainMaterialToolset::StaticClass());
	for (const TCHAR* Tool : { TEXT("ListLandscapes"), TEXT("ListLayers"), TEXT("FindSurfaces"), TEXT("InspectSurface"), TEXT("GetSetup"), TEXT("GetSlot"), TEXT("SetSlotSurface"),
		TEXT("ClearSlot"), TEXT("SetSlotParameters"), TEXT("GetOptions"), TEXT("SetOptions"), TEXT("ValidateSetup"), TEXT("SaveSetup"), TEXT("Apply"), TEXT("Revert") })
	{
		TestTrue(FString::Printf(TEXT("schema has %s"), Tool), Schema.Contains(Tool));
	}
	TestTrue(TEXT("schema publishes struct fields, not a JSON string"), Schema.Contains(TEXT("TileSizeMeters")) && Schema.Contains(TEXT("bDisplacement")));

	const FString Folder = FString::Printf(TEXT("/Game/TerrainMaterialTests/Toolset_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8));
	TerrainMaterialTest::FLandscapeDesc Desc;
	Desc.Layers = { TEXT("Sand"), TEXT("DryGrass"), TEXT("Oasis") };
	Desc.AssetFolder = Folder;
	Desc.Label = FPackageName::GetShortName(Folder);
	FString Error;
	ALandscape* Landscape = TerrainMaterialTest::CreateLandscape(TerrainMaterial::EditorWorld(), Desc, Error);
	if (!TestNotNull(TEXT("landscape"), Landscape))
	{
		return false;
	}
	ON_SCOPE_EXIT{ TerrainMaterialTest::DestroyLandscape(Landscape); };
	const FString L = Quote(Desc.Label);

	// Surfaces to find and assign: a sand set with height.
	const FString SurfaceFolder = Folder / TEXT("Surfaces/Dune_Sand_tstsand");
	UTexture2D* Base = TerrainMaterialTest::CreateTexture(SurfaceFolder / TEXT("T_tstsand_2K_B"), 16, [](int32, int32) { return FColor(170, 150, 110, 255); }, true, TC_Default);
	TerrainMaterialTest::CreateTexture(SurfaceFolder / TEXT("T_tstsand_2K_N"), 16, [](int32, int32) { return FColor(128, 128, 255, 255); }, false, TC_Normalmap);
	TerrainMaterialTest::CreateTexture(SurfaceFolder / TEXT("T_tstsand_2K_ORM"), 16, [](int32, int32) { return FColor(255, 210, 0, 255); }, false, TC_Masks);
	TerrainMaterialTest::CreateTexture(SurfaceFolder / TEXT("T_tstsand_2K_H"), 16, [](int32 X, int32) { return FColor(X * 16, X * 16, X * 16, 255); }, false, TC_Grayscale);

	FCall C = Run(TEXT("ListLandscapes"), TEXT("{}"));
	TestTrue(FString::Printf(TEXT("ListLandscapes: %s"), *C.Error), C.bOk && C.Json.Contains(Desc.Label) && C.Json.Contains(TEXT("DryGrass")));

	C = Run(TEXT("ListLayers"), FString::Printf(TEXT("{\"Landscape\":%s}"), *L));
	TestTrue(FString::Printf(TEXT("ListLayers: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("Oasis")));

	C = Run(TEXT("ListLayers"), TEXT("{\"Landscape\":\"NoSuchLandscape\"}"));
	TestTrue(TEXT("unknown landscape is a tool error naming ListLandscapes"), !C.bOk && C.Error.Contains(TEXT("ListLandscapes")));

	C = Run(TEXT("GetSetup"), FString::Printf(TEXT("{\"Landscape\":%s,\"OutputPath\":%s}"), *L, *Quote(Folder / TEXT("Material"))));
	TestTrue(FString::Printf(TEXT("GetSetup: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("\"Slots\"")) && C.Json.Contains(TEXT("bCanApply")));

	C = Run(TEXT("FindSurfaces"), FString::Printf(TEXT("{\"SurfaceType\":\"Sand\",\"SearchPath\":%s,\"MaxResults\":5}"), *Quote(Folder)));
	TestTrue(FString::Printf(TEXT("FindSurfaces finds the sand set: %s %s"), *C.Error, *C.Json.Left(300)), C.bOk && C.Json.Contains(TEXT("tstsand")));

	C = Run(TEXT("InspectSurface"), FString::Printf(TEXT("{\"AssetPath\":%s,\"TexturePaths\":[],\"bDisplacement\":true}"), *Quote(Base->GetPathName())));
	TestTrue(FString::Printf(TEXT("InspectSurface: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("\"bDisplaced\": true")) || (C.bOk && C.Json.Contains(TEXT("\"bDisplaced\":true"))));

	C = Run(TEXT("SetSlotSurface"), FString::Printf(TEXT("{\"Landscape\":%s,\"Slot\":\"Sand\",\"AssetPath\":%s,\"TexturePaths\":[]}"), *L, *Quote(Base->GetPathName())));
	TestTrue(FString::Printf(TEXT("SetSlotSurface: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("T_tstsand_2K_ORM")));

	C = Run(TEXT("SetSlotSurface"), FString::Printf(TEXT("{\"Landscape\":%s,\"Slot\":\"Lava\",\"AssetPath\":%s,\"TexturePaths\":[]}"), *L, *Quote(Base->GetPathName())));
	TestTrue(TEXT("unknown slot is an error listing the slots"), !C.bOk && C.Error.Contains(TEXT("DryGrass")));

	C = Run(TEXT("GetSlot"), FString::Printf(TEXT("{\"Landscape\":%s,\"Slot\":\"Sand\"}"), *L));
	TestTrue(FString::Printf(TEXT("GetSlot: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("HeightMean")));

	C = Run(TEXT("SetSlotParameters"), FString::Printf(TEXT("{\"Landscape\":%s,\"Slot\":\"Sand\",\"Parameters\":{\"SurfaceType\":\"Sand\",\"TileSizeMeters\":5.5,\"Tint\":{\"R\":1,\"G\":0.95,\"B\":0.9,\"A\":1},")
		TEXT("\"RoughnessScale\":1.1,\"RoughnessOffset\":0,\"HeightBlendSharpness\":6,\"DisplacementCm\":4,\"FlatColor\":{\"R\":0.4,\"G\":0.35,\"B\":0.25,\"A\":1}}}"), *L));
	TestTrue(FString::Printf(TEXT("SetSlotParameters: %s"), *C.Error), C.bOk);
	UTerrainMaterialSetup* Setup = TerrainMaterial::FindSetup(Landscape);
	TestTrue(TEXT("parameters reached the setup"), Setup && Setup->FindSlot(TEXT("Sand")) && FMath::IsNearlyEqual(Setup->FindSlot(TEXT("Sand"))->Parameters.TileSizeMeters, 5.5f));

	C = Run(TEXT("GetOptions"), FString::Printf(TEXT("{\"Landscape\":%s}"), *L));
	TestTrue(FString::Printf(TEXT("GetOptions: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("bAntiTiling")));

	C = Run(TEXT("SetOptions"), FString::Printf(TEXT("{\"Landscape\":%s,\"Options\":{\"bDisplacement\":true,\"bAntiTiling\":true,\"AntiTilingCellSize\":2,\"bSteepSlope\":true,\"SteepAngleDegrees\":38,")
		TEXT("\"SteepSoftnessDegrees\":5,\"DisplacementFadeStartPixels\":4,\"DisplacementFadeEndPixels\":1,\"OutputPath\":%s}}"), *L, *Quote(Folder / TEXT("Material"))));
	TestTrue(FString::Printf(TEXT("SetOptions: %s"), *C.Error), C.bOk && Setup && Setup->Options.bDisplacement && Setup->Options.bSteepSlope);

	C = Run(TEXT("ValidateSetup"), FString::Printf(TEXT("{\"Landscape\":%s}"), *L));
	TestTrue(FString::Printf(TEXT("ValidateSetup: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("flat_no_displacement")) && C.Json.Contains(TEXT("landscape_not_nanite")));

	C = Run(TEXT("SaveSetup"), FString::Printf(TEXT("{\"Landscape\":%s}"), *L));
	TestTrue(FString::Printf(TEXT("SaveSetup: %s"), *C.Error), C.bOk && Setup && !Setup->GetPackage()->IsDirty());

	C = Run(TEXT("Apply"), FString::Printf(TEXT("{\"Landscape\":%s,\"bSave\":false,\"bWaitForCompile\":true}"), *L));
	TestTrue(FString::Printf(TEXT("Apply: %s"), *C.Error), C.bOk && C.Json.Contains(TEXT("\"bSucceeded\": true")) || (C.bOk && C.Json.Contains(TEXT("\"bSucceeded\":true"))));
	TestTrue(TEXT("Apply assigned the instance"), Setup && Setup->GeneratedInstance && Landscape->LandscapeMaterial.Get() == Setup->GeneratedInstance.Get());

	C = Run(TEXT("ClearSlot"), FString::Printf(TEXT("{\"Landscape\":%s,\"Slot\":\"Sand\"}"), *L));
	TestTrue(FString::Printf(TEXT("ClearSlot: %s"), *C.Error), C.bOk && Setup && !Setup->FindSlot(TEXT("Sand"))->IsAssigned());

	C = Run(TEXT("Revert"), FString::Printf(TEXT("{\"Landscape\":%s,\"bSave\":false}"), *L));
	TestTrue(FString::Printf(TEXT("Revert: %s"), *C.Error), C.bOk && Landscape->LandscapeMaterial.Get() == nullptr);

	C = Run(TEXT("Revert"), FString::Printf(TEXT("{\"Landscape\":%s,\"bSave\":false}"), *L));
	TestTrue(TEXT("second Revert is an error"), !C.bOk && C.Error.Contains(TEXT("not applied")));
	return true;
}

#endif
