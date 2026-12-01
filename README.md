<!-- kovati:header -->
<p align="center"><a href="https://kovati.dev/tools/terrainforge/"><img src="https://raw.githubusercontent.com/AutomationForgeHQ/.github/main/profile/assets/terrainforge.jpg" width="100%" alt="TerrainForge, part of Kovati" /></a></p>

<p align="center"><b>Agent toolset for TerrainForge</b> · Part of <a href="https://kovati.dev"><b>Kovati</b></a>, production tools for Unreal games · <a href="https://kovati.dev/worldbuilding/">Worldbuilding</a><br />
<a href="https://kovati.dev/tools/terrainforge/">Product page</a> · <a href="https://docs.kovati.dev">Documentation</a> · <a href="https://kovati.dev/download/">Install with the Kovati Hub</a> · <a href="https://kovati.dev/discord">Discord</a></p>
<!-- /kovati:header -->

# TerrainForge Material Toolset

<!-- forge:version -->**Version 0.0.1. Experimental.**<!-- /forge:version --> Free and open source, Apache-2.0.

TerrainForge Material as Model Context Protocol tools, through Unreal Engine 5.8's toolset registry. An MCP client can
do what a person does in the Landscape Material wizard: list a level's landscapes and their paint layers, find and
inspect surfaces, fill slots, apply and revert, and read the report.

## Requirements

- Unreal Engine 5.8, editor only.
- **TerrainForge Material** 0.0.1, and the engine's **ToolsetRegistry** plugin, which this plugin enables. To reach the
  tools from an MCP client, also enable the engine's **Model Context Protocol** plugin.
- No TerrainForge licence or plugin.

## The tools

<!-- forge:tools -->16 tools<!-- /forge:tools --> in toolset `TerrainForgeMaterialToolset.TerrainMaterialToolset`, and the agent skill
`TerrainMaterialSkill`. Every tool calls the same functions as the wizard.

| Area | Tool | What it does |
| --- | --- | --- |
| Discovery | `ListLandscapes` | The landscapes in the open level with their layers, proxies, Nanite state, material and setup. |
| | `ListLayers` | The paint layers of one landscape. |
| Surfaces | `FindSurfaces` | Tileable surfaces in the project, ranked for a surface type. |
| | `InspectSurface` | The report of a surface without assigning it. |
| Setup | `GetSetup` | The landscape's setup and report; creates it on first use. |
| | `GetSlot` / `SetSlotSurface` / `ClearSlot` | Read a slot, give it a surface, or empty it. |
| | `SetSlotParameters` | Tile size, tint, roughness trim, height-blend sharpness, displacement, flat colour. |
| | `GetOptions` / `SetOptions` | Displacement, anti-tiling, steep slope, output path. |
| | `ValidateSetup` | The full report. |
| | `OpenWizard` | Open the wizard window on a landscape. |
| | `SaveSetup` | Save the setup asset. |
| Apply | `Apply` / `Revert` | Generate and assign the material, or put back the previous one. |

There is deliberately no tool that deletes assets or edits the user's materials.
