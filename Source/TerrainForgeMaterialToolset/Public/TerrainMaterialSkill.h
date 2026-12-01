#pragma once

#include "ToolsetRegistry/AgentSkill.h"
#include "TerrainMaterialSkill.generated.h"

UCLASS()
class UTerrainMaterialSkill : public UAgentSkill
{
	GENERATED_BODY()

public:
	UTerrainMaterialSkill()
	{
		Description = TEXT("Load before giving a landscape a material with the terrain material tools: picking surfaces per paint layer, reading the report, displacement and apply.");
		Instructions = TEXT(
			"Start from the landscape, not from a material: its paint layers are the slots, whatever they are called, and the "
			"generated parent material bakes those names in, so a landscape with a different layer set gets its own parent. "
			"Get the setup first, then fill slots; a slot left empty is fine and shows a flat colour from its surface type, which is "
			"a good first pass to check the paint before choosing surfaces. "
			"Prefer a surface's material instance over loose textures when both exist: Megascans and Fab imports pack AO, roughness "
			"and metallic into one ORM texture and the instance names it; the textures are read from it and the instance itself is "
			"never used. Some imports come as a 2K set without height next to a 4K set with height; the height is taken from the "
			"sibling set when the picked one has none, and the report says so. "
			"Read every status line before applying. Only a missing base colour stops Apply; everything else falls back to a "
			"constant. A slot without a height map blends by paint weight only, and with displacement on it stays flat. Never "
			"feed ambient occlusion as height, even when a surface has no height map: its crevices tessellate into shards. "
			"Wrong sRGB flags are only warnings, but they are the usual reason a surface looks washed out or too glossy, so fix "
			"the texture rather than tinting around it. "
			"Tile size is metres on the ground, independent of the landscape's quad size: 2 to 6 m suits most ground scans. "
			"Displacement is experimental and off by default. It needs a Nanite landscape and Nanite tessellation in the project; "
			"turning on Nanite builds every loaded proxy's mesh at once, which is heavy on a large landscape, so leave that to the "
			"user on big maps. Keep displacement a few centimetres for soft ground and around ten for rock. "
			"Apply saves the generated assets but not the level: tell the user to save the level to keep the assignment. Revert "
			"puts back what the landscape had before the first Apply, however many times it was applied since.");
	}
};
