# NGS Conflict PVE

NGS Conflict PVE is an Enfusion addon scaffold for a server-authoritative PVE mode. Its scripts provide the FOB objective loop, capped entity spawning, cleanup, base registration, supply support, and restricted building zones. Map entities, prefab resources, AI routes, and server settings still need to be configured in Enfusion Workbench.

## Project files

### Project root

- `addon.gproj` — Enfusion Workbench project definition, including the addon identity used by the scripts to resolve bundled config resources.
- `resourceDatabase.rdb` — Workbench-managed resource database. It is generated/maintained by the tools; do not edit it by hand.
- `README.md` — This file.

### Configs

- `Configs/presets/default.json` — Default config paths and runtime ceilings. Its current player target is 64.
- `Configs/presets/low-spec.json` — Lower player and AI/vehicle/aircraft ceilings for a smaller server.
- `Configs/presets/pop-128.json` — Config ceilings intended for a server configured separately for up to 128 players.
- `Configs/gameplay/fob_loop.json` — Counterattack duration, delay before the next FOB, and the single-active-FOB setting.
- `Configs/gameplay/cleanup.json` — Enables cleanup and controls its interval, age threshold, and maximum entities processed per pass.
- `Configs/gameplay/ai_and_vehicles.json` — Hard-bounded AI, vehicle, aircraft, and helicopter counts, plus spawn batch size and interval.
- `Configs/modpacks/vanilla.json` — Resource ID lists for base, supply point, enemy FOB, AI, vehicle, helicopter, and aircraft prefabs. The lists are currently empty, so these entities will not spawn until valid resource IDs are added.

Preset `maxPlayers` is descriptive configuration; it does not change the server's connection limit. Set the server limit in its own server configuration.

### Scripts/Game/NGS_Adapter

- `Scripts/Game/NGS_Adapter/NGS_GameApiAdapter.c` — Centralizes guarded game, world, player, admin-role, entity lookup, and server-side prefab-spawn calls. It applies safe bounds and warns about failed operations.
- `Scripts/Game/NGS_Adapter/.gitkeep` — Keeps the directory in Git if it would otherwise be empty.

### Scripts/Game/NGS_Core

- `Scripts/Game/NGS_Core/NGS_ConfigLoader.c` — Loads the selected preset and its gameplay/modpack JSON files, validates versions and values, and supplies fallback defaults with warnings.
- `Scripts/Game/NGS_Core/NGS_FobStateMachine.c` — Tracks mapper-registered FOB slots and the lifecycle: one active FOB, capture and timed counterattack, cleanup after destruction or defense, then cooldown and another random slot.
- `Scripts/Game/NGS_Core/NGS_ConflictGameMode.c` — Main coordinator. Loads configuration, registers bases and spawn slots, handles FOB events and player inventory item drops, and advances the loop on the server.
- `Scripts/Game/NGS_Core/NGS_CappedSpawnManager.c` — Spawns configured AI and vehicles in bounded batches, tracks active entities, enforces caps (including AI-group member counts), and queues mission entities for cleanup.
- `Scripts/Game/NGS_Core/NGS_CleanupManager.c` — Maintains a capped cleanup queue and removes eligible entities in batches. Captured/destroyed mission entities are handled separately from age-gated corpse, wreck, and loose-item cleanup.
- `Scripts/Game/NGS_Core/.gitkeep` — Keeps the directory in Git if it would otherwise be empty.

### Scripts/Game/NGS_Components

- `Scripts/Game/NGS_Components/NGS_FOBSpawnPointComponent.c` — Registers and unregisters a mapper-placed enemy FOB spawn slot with the GameMode.
- `Scripts/Game/NGS_Components/NGS_EnemyFobObjectiveComponent.c` — Watches FOB damage and polls its faction every second on the server. Destruction starts cleanup; a faction change away from its initial enemy faction starts the counterattack.
- `Scripts/Game/NGS_Components/NGS_FriendlyBaseComponent.c` — Registers a static MOB or FOB and stores facility flags. The flags do not create the physical airfield, helipad, depot, or hospital.
- `Scripts/Game/NGS_Components/NGS_ZoneBuildRestrictionComponent.c` — Registers a mapper-placed restricted-radius zone and allows server-verified administrators to build inside it.
- `Scripts/Game/NGS_Components/NGS_RestrictedBuildingPlacingEditorComponent.c` — Applies the zone policy during server-side campaign building placement. It must replace/configure the placement component used by the actual building editor prefab.
- `Scripts/Game/NGS_Components/NGS_SupplyPointComponent.c` — Inherits the native magazine-resupply support station behavior. Configure the matching native resupply actions and any service-point presentation needed by the map.
- `Scripts/Game/NGS_Components/NGS_CleanupCandidateComponent.c` — Registers configured corpses or wrecks after their damage state becomes destroyed. Player-dropped items are tracked by the GameMode when loose-item cleanup is enabled.
- `Scripts/Game/NGS_Components/.gitkeep` — Keeps the directory in Git if it would otherwise be empty.

### Prefabs and Tools

- `Prefabs/Zones/.gitkeep` — Placeholder for mapper-authored MOB/FOB restriction-zone prefabs.
- `Prefabs/Spawners/.gitkeep` — Placeholder for mapper-authored spawn-point or spawner prefabs.
- `Tools/build-ngs-pve.ps1` — Validates a preset and its referenced JSON files, checks resource-list entries, and can copy the `Configs` directory to an explicit target.
- `Tools/.gitkeep` — Keeps the directory in Git if it would otherwise be empty.

## Runtime flow

1. The GameMode loads the preset selected in its `m_sPresetPath` attribute (default: `Configs/presets/default.json`).
2. Mapper-placed `NGS_FOBSpawnPointComponent` entities register candidate slots. The state machine selects one slot and the GameMode spawns one configured enemy FOB prefab.
3. The FOB objective component reports destruction or detects capture through its one-second faction poll. Capture starts the configured counterattack timer; destruction goes directly to cleanup.
4. The spawn manager uses the configured modpack IDs and applies preset and hard caps.
5. Cleanup runs in batches. After mission cleanup, the state machine waits for the configured delay and selects another slot.

## Workbench setup still required

- Add valid resource IDs to the modpack lists. The supplied `vanilla.json` intentionally contains no assumed prefab IDs.
- Place spawn-slot components in the world and configure an enemy FOB prefab with `NGS_EnemyFobObjectiveComponent`, a damage manager, and an initial enemy faction affiliation.
- Place static MOB/FOB prefabs with `NGS_FriendlyBaseComponent` and the physical facilities they are meant to represent.
- Add `NGS_ZoneBuildRestrictionComponent` to restricted base zones and assign `NGS_RestrictedBuildingPlacingEditorComponent` to the active campaign building-placement editor.
- Configure supply station actions and service-point presentation on supply prefabs.
- Configure AI group/vehicle prefabs with their own AI behavior and waypoint routes. The spawn manager creates and caps entities; it does not author patrol routes.
- Add `NGS_CleanupCandidateComponent` to the corpse/wreck prefab types that should self-register. Player-dropped items are queued only when cleanup and loose-item cleanup are enabled.
- Set the server's player limit independently; choosing `pop-128.json` alone does not set it.

## Config validation

Run these commands from the addon directory:

```powershell
.\Tools\build-ngs-pve.ps1 -Preset default
.\Tools\build-ngs-pve.ps1 -Preset low-spec
.\Tools\build-ngs-pve.ps1 -Preset pop-128
```

To copy configs to another directory (which will receive a `Configs` subdirectory):

```powershell
.\Tools\build-ngs-pve.ps1 -Preset default -SyncTo "C:\path\to\target"
```

The script validates JSON/config structure only; it does not compile Enforce Script or test the mode in-game.
