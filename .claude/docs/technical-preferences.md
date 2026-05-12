# Technical Preferences

<!-- Populated by /setup-engine. Updated as the user makes decisions throughout development. -->
<!-- All agents reference this file for project-specific standards and conventions. -->
<!-- PROTOTYPE PHASE: UE 4.26.2. Upgrade path: /setup-engine upgrade 4.26.2 5.7 -->

## Engine & Language

- **Engine**: Unreal Engine 4.26.2 (prototype) → UE 5.7 (production)
- **Language**: C++ (primary), Blueprint (gameplay prototyping)
- **Rendering**: Deferred Rendering (UE4 default)
- **Physics**: PhysX

## Input & Platform

<!-- Written by /setup-engine. Read by /ux-design, /ux-review, /test-setup, /team-ui, and /dev-story -->
<!-- to scope interaction specs, test helpers, and implementation to the correct input methods. -->

- **Target Platforms**: PC (prototype phase); PC / Mac / Mobile (production phase)
- **Input Methods**: Keyboard/Mouse, Gamepad
- **Primary Input**: Keyboard/Mouse
- **Gamepad Support**: Partial (recommended for stealth gameplay)
- **Touch Support**: None (prototype); Full (production mobile version)
- **Platform Notes**: Stealth gameplay benefits from analog movement (gamepad). All UI must support both KB/M and gamepad navigation. Mobile touch controls deferred to UE5 production phase.

## Naming Conventions

- **Classes**: Prefixed PascalCase (`A` for Actor, `U` for UObject, `F` for struct, `E` for enum)
- **Variables**: PascalCase (e.g., `MoveSpeed`, `DetectionLevel`)
- **Signals/Events**: PascalCase delegates (e.g., `OnTargetDetected`, `OnChapterComplete`)
- **Files**: Match class without prefix (e.g., `PlayerController.h/.cpp`)
- **Scenes/Prefabs**: PascalCase with type prefix (e.g., `BP_PlayerCharacter`, `WBP_HUD`)
- **Constants**: UPPER_SNAKE_CASE or PascalCase (e.g., `MAX_DETECTION_RANGE`)
- **Booleans**: `b` prefix (e.g., `bIsAlive`, `bIsDetected`)

## Performance Budgets

- **Target Framerate**: 60 fps
- **Frame Budget**: 16.6 ms
- **Draw Calls**: 2000 max (prototype target)
- **Memory Ceiling**: 4 GB (PC prototype)

## Testing

- **Framework**: Unreal Automation System (FAutomationTestBase)
- **Minimum Coverage**: Core gameplay systems (stealth detection, AI behavior, save/load)
- **Required Tests**: Balance formulas, gameplay systems, AI behavior state machines
- **CI Runner**: Headless with `-nullrhi` flag

## Forbidden Patterns

<!-- Add patterns that should never appear in this project's codebase -->
- [None configured yet — add as architectural decisions are made]

## Allowed Libraries / Addons

<!-- Add approved third-party dependencies here -->
- [None configured yet — add as dependencies are approved]

## Architecture Decisions Log

<!-- Quick reference linking to full ADRs in docs/architecture/ -->
- [No ADRs yet — use /architecture-decision to create one]

## Engine Specialists

<!-- Written by /setup-engine when engine is configured. -->
<!-- Read by /code-review, /architecture-decision, /architecture-review, and team skills -->
<!-- to know which specialist to spawn for engine-specific validation. -->

- **Primary**: unreal-specialist
- **Language/Code Specialist**: ue-blueprint-specialist (Blueprint graphs) or unreal-specialist (C++)
- **Shader Specialist**: unreal-specialist (no dedicated shader specialist — primary covers materials)
- **UI Specialist**: ue-umg-specialist (UMG widgets, CommonUI, input routing, widget styling)
- **Additional Specialists**: ue-gas-specialist (Gameplay Ability System, attributes, gameplay effects), ue-replication-specialist (property replication, RPCs — not needed for this single-player game but available)
- **Routing Notes**: Invoke primary for C++ architecture and broad engine decisions. Invoke Blueprint specialist for Blueprint graph architecture and BP/C++ boundary design. Invoke UMG specialist for all UI implementation. GAS specialist available if ability system is adopted. Replication specialist not expected to be needed (single-player).

### File Extension Routing

<!-- Skills use this table to select the right specialist per file type. -->

| File Extension / Type | Specialist to Spawn |
|-----------------------|---------------------|
| Game code (.cpp, .h files) | unreal-specialist |
| Shader / material files (.usf, .ush, Material assets) | unreal-specialist |
| UI / screen files (.umg, UMG Widget Blueprints) | ue-umg-specialist |
| Scene / prefab / level files (.umap, .uasset) | unreal-specialist |
| Native extension / plugin files (Plugin .uplugin, modules) | unreal-specialist |
| Blueprint graphs (.uasset BP classes) | ue-blueprint-specialist |
| General architecture review | unreal-specialist |

## Upgrade Path

<!-- Track the planned engine upgrade -->

| Phase | Engine | Purpose | Trigger |
|-------|--------|---------|---------|
| Prototype | UE 4.26.2 | Validate core stealth loop | Current |
| Production | UE 5.7 | MetaHuman, Nanite, Lumen | After prototype validation |

**Upgrade command**: `/setup-engine upgrade 4.26.2 5.7`

**What changes on upgrade**:
- Rendering: Deferred → Lumen (global illumination) + Nanite (geometry)
- Physics: PhysX → Chaos Physics
- Characters: Custom → MetaHuman pipeline
- Materials: Standard → Substrate Material System
- Performance budgets: Will need re-evaluation for UE5
