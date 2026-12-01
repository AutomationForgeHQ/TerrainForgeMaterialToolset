#pragma once

#include "CoreMinimal.h"
#include "TerrainMaterialTypes.h"
#include "ToolsetRegistry/ToolsetDefinition.h"
#include "TerrainMaterialToolset.generated.h"

/** A setup as an agent sees it: the slots, switches, generated assets and the validation report. */
USTRUCT(BlueprintType)
struct FTerrainSetupState
{
	GENERATED_BODY()

	/** The setup asset. It stays unsaved until Apply, Revert or SaveSetup. */
	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FString SetupAsset;

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FString Landscape;

	/** One slot per paint layer, in the landscape's layer order. */
	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	TArray<FTerrainMaterialSlot> Slots;

	/** The extra slot named (SteepSlope); used when Options.bSteepSlope is on. */
	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FTerrainMaterialSlot SteepSlot;

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FTerrainMaterialOptions Options;

	/** True while the generated instance is on the landscape. */
	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	bool bApplied = false;

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FString ParentMaterial;

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FString MaterialInstance;

	/** What Revert puts back on the landscape actor. Empty = the engine default. */
	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FString PreviousMaterial;

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FTerrainSetupReport Report;
};

/** One slot and its validation report. */
USTRUCT(BlueprintType)
struct FTerrainSlotState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FTerrainMaterialSlot Slot;

	UPROPERTY(BlueprintReadOnly, Category = "Terrain Material")
	FTerrainSlotReport Report;
};

/**
 * Agent tools for the landscape material tool. They mirror the wizard (Tools > Landscape Material...) and call the
 * same functions, so a person and an agent work on the same setup asset.
 *
 * There is deliberately no tool that deletes assets or edits the user's source materials: the tool reads surfaces and
 * writes only its own generated assets beside the level.
 */
UCLASS(BlueprintType)
class UTerrainMaterialToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	virtual FString GetToolsetVersion() const override;

	/**
	 * List the landscapes in the open level with their paint layers, proxies, Nanite state, current material and setup.
	 *
	 * @return One entry per landscape. Pass its Label as Landscape to every other tool.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Discovery")
	static TArray<FTerrainLandscapeInfo> ListLandscapes();

	/**
	 * The paint layers of one landscape, read from its target layers, layer infos and every loaded proxy. Each becomes a slot.
	 *
	 * @param Landscape Label, name, path or guid from ListLandscapes. Empty when the level has one landscape.
	 * @return Layer names in the landscape's order.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Discovery")
	static TArray<FName> ListLayers(const FString& Landscape);

	/**
	 * Find tileable surfaces in the project for a surface type (Megascans / Fab material instances and texture sets), ranked. Nothing is loaded.
	 *
	 * @param SurfaceType The kind of ground wanted. Custom lists every surface.
	 * @param SearchPath Content folder to search, e.g. /Game/Fab/Megascans/Surfaces.
	 * @param MaxResults At most this many, best first.
	 * @return Candidates; pass AssetPath to SetSlotSurface or InspectSurface.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Surfaces")
	static TArray<FTerrainSurfaceCandidate> FindSurfaces(ETerrainSurfaceType SurfaceType, const FString& SearchPath = TEXT("/Game"), int32 MaxResults = 20);

	/**
	 * The validation report of a surface without assigning it: which maps were found, their channels, packing, sRGB and compression flags and resolution.
	 *
	 * @param AssetPath A material, material instance, texture (its set is completed from the folder) or folder. Empty to use TexturePaths.
	 * @param TexturePaths Loose textures, when AssetPath is empty.
	 * @param bDisplacement Check as if displacement were on (flags a surface without height as flat).
	 * @return The report, as SetSlotSurface would give it.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Surfaces")
	static FTerrainSlotReport InspectSurface(const FString& AssetPath, const TArray<FString>& TexturePaths, bool bDisplacement = false);

	/**
	 * The landscape's setup: slots, picks, switches, generated assets and the validation report. Creates the setup (unsaved) on first use and syncs its slots to the current layers.
	 *
	 * @param Landscape Label from ListLandscapes. Empty when the level has one landscape.
	 * @param OutputPath Folder for a new setup and its generated assets. Empty = <LevelPath>_Material beside the level.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSetupState GetSetup(const FString& Landscape, const FString& OutputPath = TEXT(""));

	/**
	 * One slot and its report.
	 *
	 * @param Slot A paint layer name, or (SteepSlope) for the steep-slope slot.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSlotState GetSlot(const FString& Landscape, const FString& Slot);

	/**
	 * Assign a surface to a slot. The maps are extracted (by texture name, parameter name and what feeds each output); the source material is never used or edited. The height map's mean is measured.
	 *
	 * @param Slot A paint layer name, or (SteepSlope).
	 * @param AssetPath A material, material instance, texture or folder (from FindSurfaces). Empty to use TexturePaths.
	 * @param TexturePaths Loose textures (base colour plus any normal, roughness or ORM/ORD, AO, height), when AssetPath is empty.
	 * @return The slot and its report. Apply to see it on the landscape.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSlotState SetSlotSurface(const FString& Landscape, const FString& Slot, const FString& AssetPath, const TArray<FString>& TexturePaths);

	/**
	 * Remove a slot's surface; it renders its flat colour (valid).
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSlotState ClearSlot(const FString& Landscape, const FString& Slot);

	/**
	 * Set a slot's look: surface type hint, tile size in metres, tint, roughness trim, height-blend sharpness, displacement and flat colour.
	 *
	 * @param Parameters The whole parameter set; read it with GetSlot first and change what you need.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSlotState SetSlotParameters(const FString& Landscape, const FString& Slot, const FTerrainSlotParameters& Parameters);

	/** The setup's switches: displacement (experimental), anti-tiling, steep slope, output path. */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainMaterialOptions GetOptions(const FString& Landscape);

	/**
	 * Replace the setup's switches. Read them with GetOptions first.
	 *
	 * @return The setup with its new report (displacement adds the Nanite and tessellation checks).
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSetupState SetOptions(const FString& Landscape, const FTerrainMaterialOptions& Options);

	/** The validation report of every slot plus the landscape and project checks. Apply refuses while it has errors. */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSetupReport ValidateSetup(const FString& Landscape);

	/** Save the setup asset without applying. */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FTerrainSetupState SaveSetup(const FString& Landscape);

	/**
	 * Open the Landscape Material wizard window for the user on a landscape, showing the same setup these tools edit.
	 *
	 * @return The window's title.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Setup")
	static FString OpenWizard(const FString& Landscape);

	/**
	 * Generate the parent material for this layer set (rebuilt only when layers, maps or switches changed), fill its instance and assign it to the landscape and every loaded proxy. One undoable step; the previous material is kept for Revert.
	 *
	 * @param bSave Save the setup, material and instance. The level is never saved here: save it to keep the assignment.
	 * @param bWaitForCompile Wait for the shaders and return their errors (slow on a first build).
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Apply")
	static FTerrainApplyResult Apply(const FString& Landscape, bool bSave = true, bool bWaitForCompile = false);

	/**
	 * Put back the materials the landscape and its proxies had before the first Apply. Undoable.
	 */
	UFUNCTION(meta = (AICallable), Category = "TerrainMaterial|Apply")
	static FTerrainApplyResult Revert(const FString& Landscape, bool bSave = true);
};
