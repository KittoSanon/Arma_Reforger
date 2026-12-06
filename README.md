# NGS Conflict PVE

NGS Conflict PVE is an Enfusion addon scaffold for a server-authoritative PVE mode. Its scripts provide the FOB objective loop, capped entity spawning, cleanup, base registration, supply support, and restricted building zones. Map entities, prefab resources, AI routes, and server settings still need to be configured in Enfusion Workbench.

## Start here: setting up the mode in Workbench

This is a **setup guide**, not a finished playable mission. Script validation previously passed in Workbench, but spawning, capturing, building restrictions, supply actions, and server performance have not yet been verified in a running mission.

The paths below are relative to the repository folder `Arma_Reforger`. For example, the addon project is `Arma_Reforger\NGS_ConflictPVE\addon.gproj`. The actual README is `Arma_Reforger\README.md`.

**Useful words:**
- **World**: the map you edit in World Editor.
- **Prefab**: a reusable object template, such as a vehicle or base.
- **Component**: a piece of behavior added to an entity or prefab in Workbench.
- **Resource ID**: the full Workbench reference to a resource, including its GUID and path. Copy the real reference from Workbench; do not make up a GUID.
- **GameMode**: the entity that coordinates the mission.

Workbench labels and prefab setup can change with game updates. The component names below are from this project's scripts; the exact editor buttons and the GameMode integration for your world still need to be confirmed in your installed Workbench version.

### 1. Open and validate the addon

1. Open Arma Reforger Tools and load `Arma_Reforger\NGS_ConflictPVE\addon.gproj` in Workbench.
2. Open **Script Editor** and select **Build > Validate Scripts**.
3. Check the **Errors** and **Output** panels. Validation succeeded when the Game scripts report success and there are no script errors.

**Check:** This only checks compilation. It does not create a mission or prove that gameplay works.

### 2. Prepare a world and GameMode

1. Open or create the world you intend to use in **World Editor**. Save your changes in the NGS addon rather than modifying a base-game asset.
2. Configure the world's game mode to use `NGS_ConflictGameMode`. It is a scripted GameMode class, not a component to add to every object.
3. Find its preset path attribute. Use `Configs/presets/default.json` initially. To try the larger preset later, use `Configs/presets/pop-128.json`.

**Important:** The exact steps to create or assign a GameMode prefab to this world have not been verified. Do not assume a base-game Conflict GameMode automatically runs `NGS_ConflictGameMode`. If you cannot select this class or find its preset attribute, stop here and check the GameMode prefab and world configuration in Workbench.

**Check:** After starting a test mission, check the server log for `[NGS][WARN]` messages about a missing GameMode or configuration. The preset's `maxPlayers` value does **not** configure the server player limit.

### 3. Place friendly MOB and FOB bases

1. In World Editor, place or build your friendly bases. For the MOB, include the physical airfield you want. For a FOB, include a helipad, supply depot, and field hospital.
2. Add `NGS_FriendlyBaseComponent` to an appropriate base entity or an addon-owned prefab, then place that entity in the world.
3. Set **Friendly base role** to `NGS_BASE_MOB` or `NGS_BASE_FOB`. Set the airfield, helipad, supply depot, and field hospital checkboxes to match the facilities you actually placed.

**Check:** These checkboxes register information; they do not create buildings or make services work. The server log warns if a MOB is not marked as having an airfield or a FOB is missing facility flags. Test the actual facilities separately.

### 4. Place enemy FOB slots and prepare an objective prefab

1. Place an entity at each allowed enemy FOB location. Add `NGS_FOBSpawnPointComponent` to each slot entity or its prefab. These are candidate positions; they are not the FOB itself.
2. Prepare an enemy FOB prefab in your addon. Add `NGS_EnemyFobObjectiveComponent`, a compatible `SCR_DamageManagerComponent`, and a faction affiliation with an initial enemy faction.
3. Configure the prefab and capture mechanics so the faction affiliation actually changes on capture. The component polls the affiliation once per second; a change away from its initial faction reports capture, while the destroyed damage state reports destruction. The capture mechanism and prefab wiring still need in-game verification.
4. Copy the prefab's full resource ID from Workbench. Open `Arma_Reforger\NGS_ConflictPVE\Configs\modpacks\vanilla.json` and put it in the `enemyFob` array. Keep the quotes and valid JSON syntax. For example, the shape is `"enemyFob": ["<full-resource-ID-from-Workbench>"]`; replace the placeholder with your actual ID.
5. Save the world, prefab, and JSON. Start a test mission with the NGS GameMode and inspect the server log.

**Check:** With at least one registered slot and a valid prefab ID, the intended behavior is one enemy FOB at a time. If none appears, look for `[NGS][WARN]` messages about the slot, configuration, or prefab. Empty `enemyFob` lists cannot spawn an FOB.

### 5. Add AI, vehicles, aircraft, and supply points

1. In `Arma_Reforger\NGS_ConflictPVE\Configs\modpacks\vanilla.json`, add real resource IDs to the relevant arrays: `enemyAi`, `enemyGroundVehicles`, `enemyPatrolHelicopters`, `enemyAircraft`, and `friendlyAircraft`.
2. Configure the AI and vehicle prefabs with suitable behavior and routes. The scripts spawn and cap entities; they do not automatically create patrol waypoints or guarantee vehicle crews.
3. Place supply station prefabs in the world. Configure `NGS_SupplyPointComponent` with the matching native resupply actions and presentation. This component inherits native **magazine resupply** behavior; other supply services are not automatically provided.
4. For external mods, add their addon dependencies as required by Workbench and the server, and use resource IDs available to both. Compatibility is not guaranteed until tested.

**Check:** Run the mission and test each configured prefab and supply action. The `friendlyMob`, `friendlyFob`, and `supplyPoints` JSON lists are currently configuration fields only: filling them does not automatically place those objects in the world.

### 6. Configure building restrictions and cleanup

1. Place a zone entity at each friendly MOB or FOB and add `NGS_ZoneBuildRestrictionComponent`. Set its **Restricted radius in meters** around that entity.
2. Configure the actual campaign building editor prefab to use `NGS_RestrictedBuildingPlacingEditorComponent` for server-side placement checks. The exact prefab replacement depends on your world and is not yet verified.
3. For automatic corpse or wreck registration, add `NGS_CleanupCandidateComponent` to the appropriate prefab and select its cleanup category. Loose player-dropped items are tracked by the GameMode when enabled.
4. Adjust cleanup settings in `Arma_Reforger\NGS_ConflictPVE\Configs\gameplay\cleanup.json`.

**Check:** In a server test, try building inside and outside the zone as both an ordinary player and a verified admin. Test with any other building mods too: their placement systems may bypass this component. Confirm eligible corpses, wrecks, and dropped items are cleaned up without removing active player equipment.

### 7. Validate settings and test the full loop

From PowerShell in `Arma_Reforger\NGS_ConflictPVE`, run:

```powershell
.\Tools\build-ngs-pve.ps1 -Preset default
```

The tool checks JSON structure, not whether prefab IDs exist in Workbench. A warning about an empty enemy FOB list means an FOB cannot spawn.

Then test on a server: spawn one FOB, capture it, defend for the configured time, observe cleanup, and confirm the next FOB appears. Repeat with destruction instead of capture. Check AI, vehicles, restrictions, and supply separately.

For 128 players, select `Configs/presets/pop-128.json` in the GameMode **and** configure the server's own player limit separately. Test performance with the intended mods and player count; selecting the preset alone does not guarantee 128-player support or low-spec performance.

## Project files

### Project root

- `addon.gproj` — Enfusion Workbench project definition, including the addon identity used by the scripts to resolve bundled config resources.
- `resourceDatabase.rdb` — Workbench-managed resource database. It is generated/maintained by the tools; do not edit it by hand.
- `Arma_Reforger\README.md` — This guide, located in the repository root, not inside the addon.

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
