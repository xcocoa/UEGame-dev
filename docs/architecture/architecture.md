# Observer Protocol -- Master Architecture Document

**Version**: 1.0
**Date**: 2026-04-29
**Engine**: Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production)
**Language**: C++ (Primary) + Blueprint (Gameplay Prototyping)
**Author**: Technical Director
**Status**: Draft

---

## 1. Document Status

| Field | Value |
|-------|-------|
| Document Version | 1.0 |
| Created | 2026-04-29 |
| Engine (Prototype) | Unreal Engine 4.26.2 |
| Engine (Production) | Unreal Engine 5.7 (planned) |
| Physics | PhysX (UE4) / Chaos (UE5) |
| Rendering | Deferred (UE4) / Lumen + Nanite (UE5) |
| Target Framerate | 60 FPS |
| Frame Budget | 16.6 ms |

### Covered GDDs

| ID | System | GDD Path | Version |
|----|--------|----------|---------|
| S01 | Stealth Tracking | `design/gdd/stealth-tracking-system.md` | v1.0 |
| S02 | Character AI | `design/gdd/character-ai-system.md` | v1.0 |
| S03 | Branching Narrative | `design/gdd/branching-narrative-system.md` | v1.0 |
| S04 | Character Customization | (Not Started) | -- |
| S05 | Run Loop Management | `design/gdd/run-loop-management.md` | v1.0 |
| S06 | Urban Environment | `design/gdd/urban-environment-system.md` | v1.0 |
| S07 | Input & Camera | `design/gdd/input-camera-system.md` | v1.0 |
| S08 | UI/HUD | `design/gdd/ui-hud-system.md` | v1.0 |
| S09 | Audio | `design/gdd/audio-system.md` | v1.0 |
| S10 | Scoring & Rating | `design/gdd/scoring-rating-system.md` | v1.0 |
| S11 | Save System | `design/gdd/save-system.md` | v1.0 |

### Cross-Review Reference

- `design/gdd/gdd-cross-review-2026-04-29.md` -- 5 Blocking issues identified and resolved in GDD revisions

---

## 2. Engine Knowledge Risk Summary

### UE 4.26.2 (Current -- Prototype Phase): LOW RISK

UE 4.26.2 released December 2020, fully within LLM training data (cutoff May 2025).
All APIs used in prototype GDDs are stable and well-documented:

| API/Feature | Risk | Notes |
|-------------|------|-------|
| UGameInstanceSubsystem | LOW | Stable since 4.24 |
| Behavior Tree + EQS | LOW | Mature system, unchanged API |
| UAIPerceptionComponent | LOW | Standard AI framework |
| UMG (Unreal Motion Graphics) | LOW | Standard UI framework |
| RecastNavMesh | LOW | Standard navigation |
| UCharacterMovementComponent | LOW | Core character framework |
| USaveGame serialization | LOW | Simple persistent I/O |
| PhysX collision/traces | LOW | Default physics engine in UE4 |
| Traditional Input System | LOW | Project Settings Axis/Action mappings |

### UE 5.7 (Planned -- Production Phase): HIGH RISK

UE 5.7 released November 2025, beyond LLM knowledge cutoff. The following domains
require reference documentation before migration:

| Domain | Risk | Key Changes |
|--------|------|-------------|
| **Rendering** | HIGH | Lumen (GI), Nanite (geometry), Substrate materials |
| **Physics** | HIGH | Chaos Physics replaces PhysX; collision API changes |
| **Characters** | HIGH | MetaHuman pipeline for character customization (S04) |
| **Input** | MEDIUM | Enhanced Input System replaces traditional input |
| **Navigation** | MEDIUM | NavMesh improvements, potential API changes |
| **UI** | MEDIUM | CommonUI framework, potential UMG updates |
| **AI** | MEDIUM | StateTree may supplement/replace Behavior Trees |
| **PCG** | LOW | Procedural Content Generation (not used in MVP) |
| **D3D12** | MEDIUM | Default renderer on Windows in UE 5.6+ |

**Migration Trigger**: Run `/setup-engine upgrade 4.26.2 5.7` after prototype gameplay loop is validated.

---

## 3. System Layer Map

### Layer Architecture (4 Layers)

```
+=========================================================================+
|                        PRESENTATION LAYER                               |
|                                                                         |
|    S08 UI/HUD              S09 Audio                                    |
|    (UMG Widgets)           (Dynamic Music + SFX)                        |
|         |                       |                                       |
|    reads all lower          reads S01 tension                           |
|    layer state              reads S03 voice cues                        |
|    via delegates            reads S06 time-of-day                       |
+=========================================================================+
         |                        |
         v                        v
+=========================================================================+
|                          FEATURE LAYER                                  |
|                                                                         |
|    S03 Branching         S04 Character         S10 Scoring              |
|    Narrative             Customization         & Rating                 |
|    (Story Engine)        (MetaHuman)           (S/A/B/C)               |
|         |                     |                     |                   |
|    reads S02 triggers    reads S05 unlocks     reads S01 events        |
|    reads S05 run state   reads S11 save data   reads S05 run end       |
+=========================================================================+
         |                        |                    |
         v                        v                    v
+=========================================================================+
|                           CORE LAYER                                    |
|                                                                         |
|    S01 Stealth           S02 Character AI       S05 Run Loop            |
|    Tracking              Behavior               Management              |
|    (Detection Engine)    (BT + Perception)      (State Machine)         |
|         |                     |                     |                   |
|    reads S02 target      reads S06 navmesh      reads S01 results      |
|    reads S06 cover       reads S05 config       reads S03 progress     |
|    reads S07 player      reads S03 triggers     reads S10 rating       |
+=========================================================================+
         |                        |                    |
         v                        v                    v
+=========================================================================+
|                        FOUNDATION LAYER                                 |
|                                                                         |
|    S06 Urban             S07 Input &            S11 Save                |
|    Environment           Camera                 System                  |
|    (NavMesh, Cover,      (Movement, Camera,     (Persistence,           |
|     Crowd, TimeOfDay)     Player Position)       Serialization)         |
|                                                                         |
|    No upward deps        No upward deps         No runtime deps        |
|    (reads S05 config     (reads S06 collision    (pure I/O)             |
|     at init only)         reads S08 UI state)                           |
+=========================================================================+
```

### Dependency Direction Rules

1. **Downward only**: Higher layers depend on lower layers, never the reverse
2. **Event-driven upward**: Lower layers communicate upward via Multicast Delegates only
3. **Same-layer caution**: Same-layer dependencies allowed via interfaces (S01 <-> S02 via noise system)
4. **No skip-layer writes**: A system must never directly write to a system 2+ layers away

### Inter-System Dependency Matrix

```
CONSUMER ->  S01  S02  S03  S04  S05  S06  S07  S08  S09  S10  S11
PROVIDER |
---------+--------------------------------------------------------
S01      |   .    n    .    .    E    .    .    E    E    E    .
S02      |   Q    .    E    .    .    .    .    Q    Q    .    .
S03      |   .    C    .    .    E    .    .    E    E    .    E
S04      |   .    .    .    .    .    .    .    Q    .    .    E
S05      |   .    E    E    E    .    E    .    E    .    .    E
S06      |   Q    Q    .    .    .    .    Q    .    E    .    .
S07      |   Q    .    .    .    .    .    .    E    E    .    .
S08      |   .    .    C    .    C    .    C    .    .    .    .
S09      |   .    .    .    .    .    .    .    .    .    .    .
S10      |   .    .    .    .    C    .    .    E    .    .    E
S11      |   .    .    .    .    .    .    .    .    .    .    .

Legend: Q = Query (poll each frame/tick)
        E = Event (Multicast Delegate subscription)
        C = Callback (request-response)
        n = Noise (UAISense_Hearing, indirect)
```

---

## 4. Module Ownership Map

### S01 -- Stealth Tracking System (Core)

| Aspect | Details |
|--------|---------|
| **Owns** | `DetectionLevel` (float 0-1), `TrackingState` (enum), `SuspicionEvents[]`, `CoverPointOccupied` (bool), `TargetDistance` (float), `LineOfSightBlocked` (bool), `LostTimer` (float) |
| **Exposes** | `OnDetectionLevelChanged(float)`, `OnTrackingStateChanged(Old, New)`, `OnMissionFailed(Reason)`, `OnMissionSuccess(TriggerID, D)`, `OnNearDetection()`, `OnSuspicionEvent(Data)` |
| **Consumes** | S02: TargetWorldPosition, TargetRotation, TargetAIState, FOV params (poll). S06: CoverPoints, CrowdDensity, EffectiveOcclusion, LOS traces (query). S07: PlayerWorldPosition, MovementState (poll) |
| **UE4 Classes** | `UGameInstanceSubsystem` (UStealthTrackingSubsystem), `UDataAsset` (UStealthTrackingConfig), `FHitResult` / `LineTraceSingleByChannel` for LOS |

### S02 -- Character AI Behavior System (Core)

| Aspect | Details |
|--------|---------|
| **Owns** | `TargetSchedule{}`, `TargetAIState` (enum), `AlertLevel` (float 0-1), `TargetFieldOfView`, `AlertThreshold`, `NPCCrowdAgents[]`, `NarrativeTriggerPoints[]` |
| **Exposes** | `TargetWorldPosition/Rotation` (per-frame), `GetCurrentPerceptionParams()`, `OnTargetAlertStateChanged(State)`, `OnNarrativeTriggerReached(ID)`, `GetTargetIndicatorData()` |
| **Consumes** | S06: NavMesh, Waypoints, InterestPoints (init + query). S05: CurrentRunConfig (event). S03: NarrativeTriggerPointConfig[] (init). S01: noise via UAISense_Hearing (indirect) |
| **UE4 Classes** | `AAIController` (UAIController_Target), `UBehaviorTreeComponent`, `UBlackboardComponent`, `UAIPerceptionComponent` (Sight + Hearing), `UScheduleComponent` (custom), `UAlertStateMachineComponent` (custom), `ADetourCrowdAIController` (crowd NPCs), `UDataAsset` (UDA_TargetSchedule, UDA_AIParameters) |

### S03 -- Branching Narrative System (Feature)

| Aspect | Details |
|--------|---------|
| **Owns** | `CharacterStoryState{}`, `NarrativeFlags{}` (Session + Persistent), `PlayerChoiceHistory[]`, `ActiveNarrativeNodes[]`, `EndingProgress{}`, `CharacterRelationshipMap{}`, `SeenNodeIDs[]` |
| **Exposes** | `OnDialogueStart(Data)`, `OnChoiceRequired(Data)`, `OnChapterUnlocked(CharID, Chapter)`, `OnChapterCompleted(CharID, Chapter)`, `OnEndingUnlocked(CharID, EndingID)`, `OnVoiceLineTrigger(LineID)`, `GetActiveTriggerConfigs()`, `GetNarrativeDiscoveryProgress(CharID)` |
| **Consumes** | S02: OnNarrativeTriggerReached (event). S05: OnRunStarted, OnRunEnded (events). S08: OnChoiceSelected callback. S10: RatingResult (for rating-gated unlocks). S11: NarrativeStateData (load) |
| **UE4 Classes** | `UGameInstanceSubsystem` (UNarrativeManager), JSON data files in `assets/data/narrative/` loaded via `FJsonSerializer` |

### S04 -- Character Customization System (Feature, MVP minimal)

| Aspect | Details |
|--------|---------|
| **Owns** | `PlayerAppearanceConfig{}`, `UnlockedItems[]`, `CustomizationPresets[]` |
| **Exposes** | `PlayerAppearanceConfig` (visual output), `AppearanceDataForSave` (to S11) |
| **Consumes** | S05: UnlockTriggered (event). S08: player selections (UI callback). S11: saved appearance data |
| **UE4 Classes** | `UGameInstanceSubsystem` (UCharacterCustomizationSubsystem), `UDataAsset` (appearance presets). UE5 migration: MetaHuman framework |

### S05 -- Run Loop Management (Core)

| Aspect | Details |
|--------|---------|
| **Owns** | `GlobalProgress{}` (CompletionCounts, BestRatings, ObservationProgress, RunStats), `CurrentRunConfig{}`, `UnlockRegistry{}`, `ChapterAvailability{}`, Macro State Machine (LOBBY / RUN_ACTIVE / RUN_END / RESULT) |
| **Exposes** | `OnRunStarted(RunConfig)`, `OnRunEnded(Result, Config)`, `OnUnlockTriggered(Data)`, `OnRunStartFailed(Error)`, `LobbyMenuData` (FLobbyMenuData), `ProgressDataForSave` |
| **Consumes** | S01: OnMissionSuccess, OnMissionFailed (events). S03: OnChapterUnlocked, OnNarrativeTriggerReached (events). S08: RunStartCommand, OnRunAbandoned, OnResultDismissed (callbacks). S10: RatingResult (callback). S11: SaveData (load) |
| **UE4 Classes** | `UGameInstanceSubsystem` (URunLoopManagerSubsystem), `UDataAsset` (BP_RunLoopManagerConfig, DT_ChapterDefinitions, DT_UnlockDefinitions) |

### S06 -- Urban Environment System (Foundation)

| Aspect | Details |
|--------|---------|
| **Owns** | `NavigationMesh`, `CoverPoints[]`, `CrowdDensityMap` (grid), `TimeOfDay` (enum), `AreaTriggers[]`, `InterestPoints[]`, `WaypointRegistry`, `TotalActiveAgents` |
| **Exposes** | `GetOccupiedCoverPoint()`, `QueryBestCoverPoint()`, `GetCrowdDensityAtLocation()`, `IsLineOfSightBlocked()`, `IsWithinMissionBoundary()`, `GetWaypointsForSchedule()`, `GetInterestPointsInRadius()`, `FindPath()`, `ProjectToNavMesh()`, `GetNearestCandidateCoverPoint()`, `OnTimeOfDaySet(ETimeOfDay)`, `OnPlayerExitMissionBoundary`, `OnMissionBoundaryFailed` |
| **Consumes** | S05: CurrentRunConfig (AreaID, TimeOfDay at init only) |
| **UE4 Classes** | `AActor` (AUrbanLevelManager -- singleton per level), `AActor` (ACoverPointActor, ACrowdZoneActor, AAreaTriggerActor, AWaypointActor, AInterestPointActor), `ARecastNavMesh`, `ANavMeshBoundsVolume`, `ANavModifierVolume`, `UDataAsset` (UCoverSystemConfig, UCrowdConfig, UTimeOfDayConfig) |

### S07 -- Input & Camera System (Foundation)

| Aspect | Details |
|--------|---------|
| **Owns** | `PlayerWorldPosition` (FVector), `PlayerVelocity` (FVector), `CameraTransform` (FTransform), `InputMapping{}`, `MovementState` (EMovementState enum), `DodgeCooldownRemaining` (float) |
| **Exposes** | `GetPlayerRootPosition()`, `GetPlayerChestPosition()`, `GetMovementState()`, `OnMovementStateChanged(Old, New)`, `GetDodgeCooldownRemaining()`, `HasCandidateCoverPoint()`, `OnDodgeTriggered` |
| **Consumes** | S06: GetNearestCandidateCoverPoint (poll), physics collision. S08: OnUIStateChanged (event, for input blocking) |
| **UE4 Classes** | `ACharacter` (AObserverPlayerCharacter), `UCharacterMovementComponent`, `USpringArmComponent`, `UCameraComponent`, `APlayerController` (AObserverPlayerController), `UDataAsset` (UInputCameraConfig), UE4 traditional Input System (Axis/Action Mappings in Project Settings) |

### S08 -- UI/HUD System (Presentation)

| Aspect | Details |
|--------|---------|
| **Owns** | `CurrentScreen` (EScreenState enum), `HUDVisibility{}`, `ActiveDialogue`, `PendingChoice` |
| **Exposes** | `OnDialogueFinished()` (to S03), `OnChoiceSelected(OptionID)` (to S03), `RunStartCommand(CharID, Chapter)` (to S05), `OnResultDismissed()` (to S05), `OnResultScreenReady` (to S05), `OnUIStateChanged(bIsOpen)` (to S07) |
| **Consumes** | S01: DetectionLevel, TrackingState, NearDetection, LOSTCountdown (events). S02: TargetIndicatorData (poll). S03: DialogueStart, ChoiceRequired (events). S05: LobbyMenuData, UnlockTriggered, macro state (events). S10: RatingData (via S05) |
| **UE4 Classes** | `UUserWidget` subclasses (WBP_DetectionMeter, WBP_TargetIndicator, WBP_DialoguePanel, WBP_ChoicePanel, WBP_MissionResult, WBP_LobbyMenu), `UDataAsset` (DA_UIHUDConfig). All widgets are pure display -- zero game logic |

### S09 -- Audio System (Presentation)

| Aspect | Details |
|--------|---------|
| **Owns** | `CurrentMusicTension` (float 0-1), `ActiveAudioLayers[]`, `VoiceLineQueue[]` |
| **Exposes** | Pure audio output (no data exports) |
| **Consumes** | S01: TrackingState changes (event). S03: VoiceLineTrigger (event). S06: TimeOfDay (event). S07: MovementStateChanged, DodgeTriggered (events). S02: target world position (poll for spatial audio) |
| **UE4 Classes** | `UAudioComponent`, `USoundCue`, `USoundAttenuation`, custom `UAudioLayerManager` (subsystem) |

### S10 -- Scoring & Rating System (Feature)

| Aspect | Details |
|--------|---------|
| **Owns** | `FCurrentRunMetrics{}` (CautionCount, DangerCount, ExposureTime, Duration, PerfectPhases), `FinalRating` (ERatingGrade), `BestRatings{}` (per character per chapter) |
| **Exposes** | `OnRatingCalculated(FRatingData)` (to S08), `RatingResult` callback (to S05), `OnRatingDataForSave(Data)` (to S11) |
| **Consumes** | S01: OnSuspicionEvent (event, during run). S05: OnRunStarted (for config), OnRunEnded (trigger calculation) |
| **UE4 Classes** | `UGameInstanceSubsystem` (UScoringRatingSubsystem), `UDataAsset` (UScoringConfig) |

### S11 -- Save System (Foundation)

| Aspect | Details |
|--------|---------|
| **Owns** | `SaveSlots[]`, `AutoSaveConfig{}`, `UObserverSaveGame` (serialized data), `Checksum` (CRC32) |
| **Exposes** | `SaveToSlot()`, `LoadFromSlot()`, `SlotExists()`, `DeleteSlot()`, `CommitSeenNode()`, `WasLastSessionCrash()`, `GetCrashRecoveryRunID()`, `ClearCrashFlag()`, `StartAutoSaveTimer()`, `StopAutoSaveTimer()`, `OnSaveCorrupted` event |
| **Consumes** | S05: GetProgressDataForSave() / RestoreProgressData(). S03: GetNarrativeStateForSave() / RestoreNarrativeState(). S04: GetAppearanceDataForSave() / RestoreAppearanceConfig(). S10: GetRatingDataForSave() / RestoreRatingData() |
| **UE4 Classes** | `UGameInstanceSubsystem` (USaveSystemSubsystem), `USaveGame` (UObserverSaveGame), `UGameplayStatics::SaveGameToSlot/LoadGameFromSlot`, `FCrc::MemCrc32` |

---

## 5. Data Flow

### 5.1 Frame Update Path (Per-Tick Hot Path)

```
                    INPUT DEVICES
                        |
                        v
              +-------------------+
              |   S07 Input &     |
              |   Camera System   |
              |                   |
              | PlayerPosition    |
              | MovementState     |
              | CameraTransform   |
              +--------+----------+
                       |
            +----------+----------+
            |                     |
            v                     v
    +---------------+     +----------------+
    | S06 Urban     |     | S01 Stealth    |
    | Environment   |     | Tracking       |
    |               |     |                |
    | CrowdDensity  |---->| DetectionLevel |
    | CoverOcclusion|     | TrackingState  |
    | LOS Raycast   |     +-------+--------+
    +-------+-------+             |
            |                     |
            v                     v
    +---------------+     +----------------+     +----------------+
    | S02 Character |     | S08 UI/HUD     |     | S09 Audio      |
    | AI Behavior   |     |                |     |                |
    |               |     | DetectionMeter |     | MusicTension   |
    | AlertLevel    |---->| TargetIndicator|     | Footstep SFX   |
    | TargetPos     |     | StateOverlay   |     |                |
    +---------------+     +----------------+     +----------------+
```

**Frame Budget Allocation (16.6ms target)**:

| System | Budget | Notes |
|--------|--------|-------|
| S07 Input processing | 0.5 ms | Input polling + movement physics |
| S06 Spatial queries | 1.0 ms | Cover queries, LOS ray (0.1s interval), density grid |
| S01 Detection calculation | 0.5 ms | Formula evaluation, state machine update |
| S02 AI Perception + BT | 2.0 ms | 1 target + 30 crowd agents |
| S08 UI widget update | 1.0 ms | UMG render updates |
| S09 Audio | 0.5 ms | Audio layer management |
| Rendering | 10.0 ms | Scene rendering |
| Headroom | 1.1 ms | Safety margin |

### 5.2 Event/Signal Path (Event Bus Architecture)

All cross-system communication uses UE4 Dynamic Multicast Delegates. No direct
function calls from lower layers to higher layers.

```
+----------+   OnMissionFailed    +----------+   OnRunEnded      +----------+
|   S01    | ------------------> |   S05    | ----------------> |   S03    |
| Stealth  |   OnMissionSuccess   | Run Loop |   OnRunStarted    | Narrative|
+----------+                      +-----+----+                   +-----+----+
     |                                  |                              |
     | OnDetectionLevelChanged          | OnUnlockTriggered            | OnDialogueStart
     | OnTrackingStateChanged           | LobbyMenuData                | OnChoiceRequired
     | OnSuspicionEvent                 |                              | OnChapterUnlocked
     | OnNearDetection                  v                              |
     |                            +----------+                         |
     +-------------------------> |   S08    | <-----------------------+
     |                            |  UI/HUD  |
     |                            +-----+----+
     |                                  |
     | OnTrackingStateChanged           | RunStartCommand (callback)
     |                                  | OnChoiceSelected (callback)
     v                                  | OnResultDismissed (callback)
+----------+                            |
|   S09    |                      +-----+----+
|  Audio   |                      |   S07    |
+----------+                      |  Input   | <-- OnUIStateChanged
                                  +----------+
```

**Event Naming Convention**: `On[Subject][Verb]` (e.g., `OnDetectionLevelChanged`, `OnMissionFailed`)

### 5.3 Save/Load Path

```
SAVE FLOW (Full Write):
=======================
S05.GetProgressDataForSave()  ----+
S03.GetNarrativeStateForSave() ---+---> S11 USaveSystemSubsystem
S04.GetAppearanceDataForSave() ---+         |
S10.GetRatingDataForSave()    ----+         v
                                     UObserverSaveGame
                                            |
                                     Calculate CRC32 Checksum
                                            |
                                     UGameplayStatics::SaveGameToSlot()
                                            |
                                     Disk: ObserverSave_[SlotID].sav


LOAD FLOW:
==========
Disk: ObserverSave_[SlotID].sav
         |
UGameplayStatics::LoadGameFromSlot()
         |
         v
   UObserverSaveGame
         |
   Verify CRC32 ----[FAIL]----> OnSaveCorrupted -> Default State
         |
   Check SaveVersion ----[Higher]----> Reject (display update prompt)
         |                   |
         |              [Lower]----> MigrateIfNeeded()
         |
   Check bRunInProgress ----[true]----> Crash recovery flow
         |
   Distribute to systems:
         |
   S05.RestoreProgressData() ----+
   S03.RestoreNarrativeState() --+--> Game Ready
   S04.RestoreAppearanceConfig()-+
   S10.RestoreRatingData() ------+


SEEN-NODE ATOMIC WRITE (S03 -> S11):
=====================================
S03.ActivateNode(NodeID)
    |
    +--- NodeID not in SeenNodeIDs?
              |
    S11.CommitSeenNode(CharID, NodeID)   <-- SYNCHRONOUS BLOCKING
              |
    Append to UObserverSaveGame.SeenNodeIDs
    Recalculate CRC32
    SaveGameToSlot(slot_auto)            <-- Immediate disk write
```

### 5.4 Initialization Sequence

```
Game Boot
  |
  v
[1] UGameInstance::Init()
      |
      +-- USaveSystemSubsystem (S11) created
      +-- URunLoopManagerSubsystem (S05) created
      +-- UNarrativeManager (S03) created
      +-- UScoringRatingSubsystem (S10) created
      +-- UStealthTrackingSubsystem (S01) created
      |
      v
[2] S11.LoadFromSlot("slot_auto") or "slot_manual_0"
      |
      +-- Verify checksum, migrate if needed
      +-- Check crash recovery (bRunInProgress)
      |
      v
[3] Distribute save data to all subsystems
      |
      +-- S05.RestoreProgressData()
      +-- S03.RestoreNarrativeState()
      +-- S10.RestoreRatingData()
      |
      v
[4] S05 enters LOBBY macro state
      |
      +-- S05 builds LobbyMenuData
      +-- S08 displays LobbyMenuScreen
      |
      v
[5] Player selects Character + Chapter -> RunStartCommand
      |
      v
[6] S05 builds FRunConfig (incl. TimeOfDay, TargetDuration, PhaseDefinitions)
      |
      v
[7] S05 broadcasts OnRunStarted(RunConfig)
      |
      +-- [7a] S06: AUrbanLevelManager.ApplyTimeOfDayPreset(TimeOfDay)
      |         Initialize NavMesh, CoverPoints, CrowdZones
      |         Generate crowd NPCs based on TimeOfDay coefficients
      |
      +-- [7b] S02: Load TargetSchedule from DataAsset
      |         Initialize AlertLevel=0, AIState=ROUTINE
      |         Begin Behavior Tree execution
      |         (WAITS for S06 to complete NavMesh init)
      |
      +-- [7c] S03: Load chapter nodes.json, trigger-config.json
      |         Build NarrativeTriggerConfig[], send to S02
      |
      +-- [7d] S10: Reset FCurrentRunMetrics, record MissionStartTime
      |
      +-- [7e] S01: MissionStartGracePeriod begins (2.0s)
      |         DetectionLevel forced to 0.0
      |         After grace period: normal detection tick begins
      |
      +-- [7f] S11: Set bRunInProgress=true, StartAutoSaveTimer()
      |
      v
[8] GAME RUNNING (RUN_ACTIVE state)
```

### 5.5 Complete Run Loop Flow

```
[LOBBY]
  |
  | Player selects Character + Chapter
  | S08 -> RunStartCommand(CharID, ChapterIdx) -> S05
  |
  v
[RUN START]
  |
  | S05 builds FRunConfig
  | S05 broadcasts OnRunStarted(RunConfig)
  | All systems initialize (see 5.4 steps 7a-7f)
  |
  v
[RUN ACTIVE]
  |
  | Per-frame: S07 -> S01 -> S08 (detection loop)
  | Per-frame: S02 BT execution, target movement
  | Per 0.5s: S06 CrowdDensityGrid refresh
  | Per 0.1s: S01 LOS raycast
  | Per 30s:  S11 auto-save ObservationProgress
  |
  | S02 target reaches NarrativeTrigger waypoint
  |   -> S02.OnNarrativeTriggerReached(TriggerID)
  |   -> S03 activates narrative node chain
  |   -> S08 displays dialogue/choice
  |   -> S01 DetectionLevel FROZEN during narrative lock
  |   -> S02 AlertLevel FROZEN during narrative lock
  |
  +----[SUCCESS]------+----[FAIL]---------+----[ABANDONED]----+
  |                    |                   |                   |
  | S01.OnMission      | S01.OnMission     | S08.OnRun         |
  | Success()          | Failed(Reason)    | Abandoned()       |
  |                    |                   |                   |
  v                    v                   v                   v
[RUN END] (internal settlement, no UI, no player input)
  |
  | Step 1:  Record result type (SUCCESS / FAIL / ABANDONED)
  | Step 2:  TotalRunsAttempted++
  | Step 3:  S05 broadcasts OnRunEnded(Result) -> S03 + S10
  |            S03: if SUCCESS -> 10-step chapter settlement
  |            S10: if SUCCESS -> calculate rating
  |                 if FAIL    -> output FAIL grade
  | Step 4:  S05 waits for S10 RatingResult callback
  | Step 5:  if SUCCESS: CompletionCount++, update BestRating
  | Step 6:  Update ChapterState (Available -> Completed -> Mastered)
  | Step 7:  Check UnlockDefinitions -> fill PendingUnlockQueue
  |            (must wait for S03 settlement to complete first)
  | Step 8:  Broadcast OnUnlockTriggered for each new unlock
  | Step 9:  S11 save (ProgressDataForSave)
  |            S11 set bRunInProgress=false, StopAutoSaveTimer()
  | Step 10: Transition to RESULT state
  |
  v
[RESULT] (full-screen UI)
  |
  | S08 displays MissionResultScreen
  |   Rating letter animation (0.4s)
  |   Score breakdown reveal
  |   Unlock notifications (1.5s intervals)
  |   "Continue" button + AutoSkip countdown (5s)
  |
  | Player presses Continue / AutoSkip timeout
  | S08 -> OnResultDismissed() -> S05
  |
  v
[LOBBY] (cycle restarts)
```

---

## 6. API Boundaries

### 6.1 S01 Stealth Tracking -- Public Interface

```cpp
// ================================================================
// UStealthTrackingSubsystem : UGameInstanceSubsystem
// Owns: DetectionLevel, TrackingState, SuspicionEvents
// ================================================================

// --- State Queries (S08, S10 read) ---
UFUNCTION(BlueprintCallable)
float GetDetectionLevel() const;

UFUNCTION(BlueprintCallable)
ETrackingState GetTrackingState() const;

UFUNCTION(BlueprintCallable)
float GetLostTimerRemaining() const;

// --- Delegates (subscribers bind at BeginPlay) ---
UPROPERTY(BlueprintAssignable)
FOnDetectionLevelChanged OnDetectionLevelChanged;
// Fires: every frame when |delta| > 0.005
// Invariant: value always in [0.0, 1.0]

UPROPERTY(BlueprintAssignable)
FOnTrackingStateChanged OnTrackingStateChanged;
// Fires: when ETrackingState enum value changes
// Invariant: OldState != NewState

UPROPERTY(BlueprintAssignable)
FOnMissionFailed OnMissionFailed;
// Fires: exactly once per run (DETECTED | TARGET_LOST | NOT_AT_SCENE)
// Invariant: system stops all updates after this fires

UPROPERTY(BlueprintAssignable)
FOnMissionSuccess OnMissionSuccess;
// Fires: exactly once per run
// Payload: TriggerID (FName), current DetectionLevel (float)

UPROPERTY(BlueprintAssignable)
FOnNearDetection OnNearDetection;
// Fires: when D first crosses 0.80 while rising

UPROPERTY(BlueprintAssignable)
FOnSuspicionEvent OnSuspicionEvent;
// Fires: on upward state transitions (SAFE->CAUTION, CAUTION->DANGER)
// Payload: FSuspicionEventData

// --- Narrative Lock Interface (S03 calls) ---
// S01 checks S03->IsNarrativeLocked() each tick.
// When locked: DetectionLevel frozen, state machine paused.
```

### 6.2 S02 Character AI -- Public Interface

```cpp
// ================================================================
// UAIController_Target : AAIController
// Owns: AlertLevel, TargetAIState, TargetSchedule
// ================================================================

// --- Per-frame data (S01 polls) ---
UFUNCTION(BlueprintCallable)
FVector GetTargetWorldPosition() const;

UFUNCTION(BlueprintCallable)
FRotator GetTargetWorldRotation() const;

UFUNCTION(BlueprintCallable)
FVector GetTargetEyePosition() const;  // head bone location

UFUNCTION(BlueprintCallable)
FTargetPerceptionParams GetCurrentPerceptionParams() const;
// Returns: FOVHalfAngle, PeripheralHalfAngle, VisualRange,
//          HearingRadius, PersonalSpaceRadius
// Invariant: values change only on AIState transitions

// --- Events ---
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTargetAlertStateChanged, ETargetAIState, NewState);
// Invariant: fires only on actual state changes

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnNarrativeTriggerReached, FName, TriggerID);
// Fires: when target arrives at waypoint with valid NarrativeTriggerID

// --- HUD Data (S08 polls) ---
UFUNCTION(BlueprintCallable)
FTargetIndicatorData GetTargetIndicatorData() const;
// Returns: bTargetVisible, ScreenPosition, Distance, bIsOffScreen
```

### 6.3 S05 Run Loop -- Public Interface

```cpp
// ================================================================
// URunLoopManagerSubsystem : UGameInstanceSubsystem
// Owns: GlobalProgress, CurrentRunConfig, UnlockRegistry, MacroState
// ================================================================

// --- State Queries ---
UFUNCTION(BlueprintCallable)
EGameMacroState GetCurrentMacroState() const;

UFUNCTION(BlueprintCallable)
const FRunConfig& GetCurrentRunConfig() const;
// Invariant: valid only during RUN_ACTIVE state

UFUNCTION(BlueprintCallable)
FLobbyMenuData GetLobbyMenuData() const;
// Invariant: refreshed every time LOBBY state is entered

// --- Events ---
UPROPERTY(BlueprintAssignable)
FOnRunStarted OnRunStarted;
// Payload: FRunConfig (CharacterID, ChapterIndex, TimeOfDay,
//          TargetDurationSeconds, PhaseDefinitions, AreaID,
//          IntelBonusModifier, RunAttemptNumber)

UPROPERTY(BlueprintAssignable)
FOnRunEnded OnRunEnded;
// Payload: ERunResult, FRunConfig

UPROPERTY(BlueprintAssignable)
FOnUnlockTriggered OnUnlockTriggered;
// Payload: FUnlockData (UnlockID, UnlockType, ContentID)
// Fires: during RESULT state, one per unlock, spaced by 1.5s

// --- S11 Save Interface ---
UFUNCTION()
FProgressSaveData GetProgressDataForSave() const;

UFUNCTION()
void RestoreProgressData(const FProgressSaveData& Data);
```

### 6.4 S06 Urban Environment -- Public Interface

```cpp
// ================================================================
// AUrbanLevelManager : AActor (singleton per level)
// Owns: CoverPoints, CrowdDensityGrid, NavMesh, TimeOfDay
// ================================================================

// --- Cover Queries (S01 primary consumer) ---
const FCoverPointData* GetOccupiedCoverPoint(const AActor* Player) const;
const FCoverPointData* QueryBestCoverPoint(FVector Pos, FVector ThreatDir,
                                            float MaxDist = 400.f) const;

// --- Crowd Density (S01 primary consumer) ---
float GetCrowdDensityAtLocation(FVector WorldPos) const;
// Returns: raw density [0.0, 1.0]. S01 converts to F_crowd internally.
// Invariant: grid refreshed every 0.5s; cached between refreshes

// --- LOS (S01 calls at 0.1s interval) ---
bool IsLineOfSightBlocked(FVector From, FVector To,
                           ECollisionChannel Ch = ECC_Visibility) const;

// --- Navigation (S02 primary consumer) ---
TArray<FWaypointData> GetWaypointsForSchedule(FName ScheduleID) const;
bool FindPath(FVector Start, FVector End,
              TArray<FVector>& OutPath, bool& bOutPartial) const;

// --- Boundary (S05 subscribes) ---
FOnPlayerExitMissionBoundary OnPlayerExitMissionBoundary;
FOnMissionBoundaryFailed OnMissionBoundaryFailed;
```

### 6.5 S07 Input & Camera -- Public Interface

```cpp
// ================================================================
// AObserverPlayerCharacter : ACharacter
// Owns: PlayerPosition, MovementState, CameraTransform
// ================================================================

// --- S01 Core Interface (polled every frame) ---
UFUNCTION(BlueprintCallable) FVector GetPlayerRootPosition() const;
UFUNCTION(BlueprintCallable) FVector GetPlayerChestPosition() const;
UFUNCTION(BlueprintCallable) EMovementState GetMovementState() const;
// Invariant: GetMovementState() always returns a valid enum value
//            (MS_IDLE as default at startup)

// --- Events ---
FOnMovementStateChanged OnMovementStateChanged;
// Invariant: OldState != NewState; fires exactly once per transition
FOnDodgeTriggered OnDodgeTriggered;

// --- HUD helpers ---
UFUNCTION(BlueprintCallable) float GetDodgeCooldownRemaining() const;
UFUNCTION(BlueprintCallable) bool HasCandidateCoverPoint() const;
```

### 6.6 S11 Save System -- Public Interface

```cpp
// ================================================================
// USaveSystemSubsystem : UGameInstanceSubsystem
// Owns: SaveSlots, AutoSaveTimer, UObserverSaveGame
// ================================================================

void SaveToSlot(const FString& SlotID, FOnSaveComplete Callback);
void LoadFromSlot(const FString& SlotID, FOnLoadComplete Callback);
bool SlotExists(const FString& SlotID) const;
void DeleteSlot(const FString& SlotID);

// Atomic seen-node write (S03 exclusive)
void CommitSeenNode(const FString& CharacterID, const FString& NodeID);
// Invariant: synchronous blocking write; data on disk before return
// Invariant: idempotent (duplicate NodeID is no-op)

// Crash recovery
bool WasLastSessionCrash() const;
FString GetCrashRecoveryRunID() const;
void ClearCrashFlag();

// Auto-save timer (S05 controls)
void StartAutoSaveTimer();
void StopAutoSaveTimer();

// Events
FOnSaveCorrupted OnSaveCorrupted;
```

---

## 7. UE4 Module Structure

```
ObserverProtocol/
|
+-- Source/
|   |
|   +-- ObserverCore/                     [Module: ObserverCore]
|   |   +-- ObserverCore.Build.cs
|   |   +-- Public/
|   |   |   +-- ObserverCoreModule.h
|   |   |   +-- Types/
|   |   |   |   +-- ObserverEnums.h       // ETrackingState, EMovementState,
|   |   |   |   |                         // ETargetAIState, ERatingGrade,
|   |   |   |   |                         // EChapterState, ETimeOfDay,
|   |   |   |   |                         // EMissionFailReason, ERunResult
|   |   |   |   +-- ObserverStructs.h     // FSuspicionEventData, FRunConfig,
|   |   |   |   |                         // FTargetPerceptionParams, etc.
|   |   |   |   +-- ObserverDelegates.h   // All shared delegate declarations
|   |   |   +-- Interfaces/
|   |   |       +-- ISaveDataProvider.h   // GetXxxForSave() / RestoreXxx()
|   |   +-- Private/
|   |       +-- ObserverCoreModule.cpp
|   |
|   +-- StealthSystem/                    [Module: StealthSystem] (S01)
|   |   +-- StealthSystem.Build.cs
|   |   +-- Public/
|   |   |   +-- StealthTrackingSubsystem.h
|   |   |   +-- StealthTrackingConfig.h   // UDataAsset
|   |   +-- Private/
|   |       +-- StealthTrackingSubsystem.cpp
|   |       +-- DetectionCalculator.cpp   // Pure math, testable
|   |
|   +-- AIBehavior/                       [Module: AIBehavior] (S02)
|   |   +-- AIBehavior.Build.cs
|   |   +-- Public/
|   |   |   +-- AIController_Target.h
|   |   |   +-- ScheduleComponent.h
|   |   |   +-- AlertStateMachineComponent.h
|   |   |   +-- DA_TargetSchedule.h       // UDataAsset
|   |   |   +-- DA_AIParameters.h         // UDataAsset
|   |   +-- Private/
|   |   |   +-- AIController_Target.cpp
|   |   |   +-- ScheduleComponent.cpp
|   |   |   +-- AlertStateMachineComponent.cpp
|   |   +-- BehaviorTree/
|   |       +-- BTT_MoveToWaypoint.h/.cpp
|   |       +-- BTT_ExecuteWaypointBehavior.h/.cpp
|   |       +-- BTT_FaceLastStimulusLocation.h/.cpp
|   |       +-- SVC_PerceptionUpdate.h/.cpp
|   |       +-- SVC_PositionBroadcast.h/.cpp
|   |
|   +-- NarrativeSystem/                  [Module: NarrativeSystem] (S03)
|   |   +-- NarrativeSystem.Build.cs
|   |   +-- Public/
|   |   |   +-- NarrativeManager.h        // UGameInstanceSubsystem
|   |   |   +-- NarrativeTypes.h          // FNarrativeNode, FChoiceOption, etc.
|   |   +-- Private/
|   |       +-- NarrativeManager.cpp
|   |       +-- NarrativeJsonLoader.cpp
|   |       +-- NarrativeFlagEvaluator.cpp
|   |
|   +-- RunLoop/                          [Module: RunLoop] (S05)
|   |   +-- RunLoop.Build.cs
|   |   +-- Public/
|   |   |   +-- RunLoopManagerSubsystem.h
|   |   |   +-- RunLoopConfig.h           // UDataAsset
|   |   |   +-- UnlockDefinition.h
|   |   +-- Private/
|   |       +-- RunLoopManagerSubsystem.cpp
|   |       +-- ChapterProgressTracker.cpp
|   |       +-- ObservationProgressTracker.cpp
|   |
|   +-- UrbanEnvironment/                 [Module: UrbanEnvironment] (S06)
|   |   +-- UrbanEnvironment.Build.cs
|   |   +-- Public/
|   |   |   +-- UrbanLevelManager.h       // AActor singleton
|   |   |   +-- CoverPointActor.h
|   |   |   +-- CrowdZoneActor.h
|   |   |   +-- AreaTriggerActor.h
|   |   |   +-- WaypointActor.h
|   |   |   +-- InterestPointActor.h
|   |   |   +-- CrowdDensityGrid.h
|   |   +-- Private/
|   |       +-- UrbanLevelManager.cpp
|   |       +-- CoverPointActor.cpp
|   |       +-- CrowdDensityGrid.cpp
|   |       +-- CrowdZoneActor.cpp
|   |
|   +-- InputCamera/                      [Module: InputCamera] (S07)
|   |   +-- InputCamera.Build.cs
|   |   +-- Public/
|   |   |   +-- ObserverPlayerCharacter.h
|   |   |   +-- ObserverPlayerController.h
|   |   |   +-- InputCameraConfig.h       // UDataAsset
|   |   +-- Private/
|   |       +-- ObserverPlayerCharacter.cpp
|   |       +-- ObserverPlayerController.cpp
|   |       +-- CoverAttachmentHandler.cpp
|   |       +-- DodgeHandler.cpp
|   |
|   +-- UIHUD/                            [Module: UIHUD] (S08)
|   |   +-- UIHUD.Build.cs
|   |   +-- Public/
|   |   |   +-- UIHUDManager.h
|   |   |   +-- ScreenStateManager.h
|   |   +-- Private/
|   |       +-- UIHUDManager.cpp
|   |       +-- Widgets/
|   |           +-- WBP_DetectionMeter.h/.cpp
|   |           +-- WBP_TargetIndicator.h/.cpp
|   |           +-- WBP_DialoguePanel.h/.cpp
|   |           +-- WBP_ChoicePanel.h/.cpp
|   |           +-- WBP_MissionResult.h/.cpp
|   |           +-- WBP_LobbyMenu.h/.cpp
|   |
|   +-- ScoringSystem/                    [Module: ScoringSystem] (S10)
|   |   +-- ScoringSystem.Build.cs
|   |   +-- Public/
|   |   |   +-- ScoringRatingSubsystem.h
|   |   |   +-- ScoringConfig.h           // UDataAsset
|   |   +-- Private/
|   |       +-- ScoringRatingSubsystem.cpp
|   |       +-- ScoringCalculator.cpp     // Pure math, testable
|   |
|   +-- SaveSystem/                       [Module: SaveSystem] (S11)
|       +-- SaveSystem.Build.cs
|       +-- Public/
|       |   +-- SaveSystemSubsystem.h
|       |   +-- ObserverSaveGame.h        // USaveGame subclass
|       +-- Private/
|           +-- SaveSystemSubsystem.cpp
|           +-- SaveMigrator.cpp
|
+-- Content/
|   +-- Data/
|   |   +-- Stealth/        // DA_Stealth_Day_Normal.uasset, etc.
|   |   +-- AI/             // DA_AIParameters.uasset, DA_TargetSchedule_*.uasset
|   |   +-- RunLoop/        // BP_RunLoopManagerConfig.uasset, DT_UnlockDefs.uasset
|   |   +-- Scoring/        // DA_ScoringConfig.uasset
|   |   +-- UI/             // DA_UIHUDConfig.uasset
|   |   +-- InputCamera/    // DA_InputCameraConfig.uasset
|   |   +-- Environment/    // DA_CoverSystemConfig, DA_CrowdConfig, DA_TimeOfDayConfig
|   |   +-- Narrative/      // JSON files (characters/, flags/, global/)
|   |
|   +-- Maps/
|   |   +-- Map_Lobby.umap
|   |   +-- Map_DistrictA_Day.umap
|   |   +-- Map_DistrictA_Night.umap
|   |   +-- Map_Tutorial_Test.umap
|   |
|   +-- Blueprints/
|       +-- AI/             // BT_TargetCharacter.uasset, BB_Target.uasset
|       +-- Characters/     // BP_PlayerCharacter.uasset, BP_TargetCharacter.uasset
|       +-- UI/             // WBP_*.uasset (Widget Blueprints)
|
+-- Plugins/
    +-- (none for MVP; reserved for future MetaHuman, PCG plugins)
```

**Module Dependency Rules**:

| Module | May Depend On |
|--------|---------------|
| ObserverCore | UE4 Engine only (no game modules) |
| StealthSystem | ObserverCore |
| AIBehavior | ObserverCore |
| NarrativeSystem | ObserverCore |
| RunLoop | ObserverCore |
| UrbanEnvironment | ObserverCore |
| InputCamera | ObserverCore |
| UIHUD | ObserverCore |
| ScoringSystem | ObserverCore |
| SaveSystem | ObserverCore |

All inter-module communication goes through interfaces declared in ObserverCore. No game module
directly references another game module's internal headers. Subsystems discover each other
via `GetGameInstance()->GetSubsystem<T>()` at runtime.

---

## 8. Technical Requirements Baseline

### S01 -- Stealth Tracking

| TR ID | Requirement |
|-------|-------------|
| TR-S01-001 | DetectionLevel must be a continuous float [0.0, 1.0], updated every frame |
| TR-S01-002 | 5-state machine (SAFE/CAUTION/DANGER/DETECTED/LOST) with hysteresis (theta_hyst = 0.05) |
| TR-S01-003 | LOS raycast via LineTraceSingleByChannel at 0.1s intervals, cached between |
| TR-S01-004 | FOV check: horizontal theta_fov=90deg, vertical 60deg, from target eye bone |
| TR-S01-005 | Distance zones: D_proximity=2m, D_optimal_max=8m, D_max=18m, D_lost=35m |
| TR-S01-006 | Cover factor from S06: F_cover = 1.0 - S06.EffectiveOcclusion |
| TR-S01-007 | Crowd factor: F_crowd = Clamp(1.0 - rho_crowd * K_crowd_max, K_crowd_min, 1.0) |
| TR-S01-008 | Frame DeltaTime clamped to MaxDetectionDeltaTime (0.1s) to prevent spike frames |
| TR-S01-009 | MissionStartGracePeriod (2.0s) forces D=0 at run start |
| TR-S01-010 | DETECTED is irreversible terminal state; all updates stop |
| TR-S01-011 | Narrative lock: freeze DetectionLevel when S03.IsNarrativeLocked() == true |
| TR-S01-012 | All detection parameters stored in UStealthTrackingConfig DataAsset, no hardcoded values |
| TR-S01-013 | D-BLOCK-01 sync: S02 AlertLevel SUSPICIOUS -> S01 DetectionLevel >= theta_danger |

### S02 -- Character AI

| TR ID | Requirement |
|-------|-------------|
| TR-S02-001 | Behavior Tree with 5 priority blocks: NarrativeLock > Suspicious > Searching > Alert > Routine |
| TR-S02-002 | UAIPerceptionComponent with Sight + Hearing senses, parameters vary by AIState |
| TR-S02-003 | 4-state AlertLevel machine (ROUTINE/ALERT/SEARCHING/SUSPICIOUS) + DETECTED trigger |
| TR-S02-004 | Schedule waypoint system driven by UDA_TargetSchedule DataAsset |
| TR-S02-005 | Detour Crowd for NPC agents, max 30 concurrent, LOD at 1500cm distance |
| TR-S02-006 | Personal space (250cm) forces detection regardless of FOV angle |
| TR-S02-007 | Perception params exposed via GetCurrentPerceptionParams() for S01 query |
| TR-S02-008 | IsNarrativeLocked pauses SVC_PerceptionUpdate, freezes AlertLevel |
| TR-S02-009 | All AI parameters in UDA_AIParameters DataAsset |

### S03 -- Branching Narrative

| TR ID | Requirement |
|-------|-------------|
| TR-S03-001 | Three node types: DialogueNode, ChoiceNode, TriggerNode |
| TR-S03-002 | Two-tier flag storage: SessionFlags (volatile) + PersistentFlags (saved) |
| TR-S03-003 | Success: SessionFlags merged into PersistentFlags; Failure: SessionFlags discarded |
| TR-S03-004 | SeenNodeIDs written immediately on node activation (before run success/failure) |
| TR-S03-005 | JSON data-driven content in assets/data/narrative/, hot-reloadable without recompile |
| TR-S03-006 | Prerequisites support AND, OR (pipe separator), NOT (! prefix) boolean logic |
| TR-S03-007 | MaxNodeChainDepth = 50, safety cutoff prevents infinite loops |
| TR-S03-008 | Chapter status: LOCKED/AVAILABLE/COMPLETED/MASTERED; check uses >= COMPLETED |
| TR-S03-009 | Default ending fallback when no ending conditions met |

### S05 -- Run Loop Management

| TR ID | Requirement |
|-------|-------------|
| TR-S05-001 | Macro state machine: LOBBY -> RUN_ACTIVE -> RUN_END -> RESULT -> LOBBY |
| TR-S05-002 | FRunConfig includes: CharacterID, ChapterIndex, TimeOfDay, TargetDurationSeconds, PhaseDefinitions, AreaID, IntelBonusModifier |
| TR-S05-003 | ObservationProgress [0, 100] accumulates on trigger reach (success or fail), resets on 100 |
| TR-S05-004 | IntelBonusModifier = 0.15 when ObservationProgress >= 100; reduces Phase1 detection by 15% |
| TR-S05-005 | Chapter unlock: CompletionCount[N] >= MinChapterCompletion (default 1) |
| TR-S05-006 | RUN_END settlement: Steps 1-10, S03 settlement must complete before Step 7 |
| TR-S05-007 | Implemented as UGameInstanceSubsystem (persists across level loads) |
| TR-S05-008 | All tuning parameters in DataAsset (BP_RunLoopManagerConfig) |

### S06 -- Urban Environment

| TR ID | Requirement |
|-------|-------------|
| TR-S06-001 | ARecastNavMesh with static bake, AgentRadius=34cm, AgentHeight=180cm |
| TR-S06-002 | 6 cover point types with directional occlusion (CoverDirections + ArcHalfAngle) |
| TR-S06-003 | CrowdDensityGrid: uniform 200cm cells, Gaussian-weighted sampling, 0.5s refresh |
| TR-S06-004 | TimeOfDay static per level (DAY/NIGHT), affects cover, crowd, lighting |
| TR-S06-005 | SHADOW_ZONE: occlusion=0 during DAY, occlusion=0.55 during NIGHT |
| TR-S06-006 | Mission boundary: 3s timeout before fail, 3s grace period at level start |
| TR-S06-007 | Max 60 crowd NPCs total, LOD at 1500cm, cull at 3000cm |
| TR-S06-008 | EffectiveOcclusion output [0, 1]: S01 reads directly, computes F_cover = 1.0 - value |
| TR-S06-009 | CrowdDensity output is raw LocalDensity [0, 1]; S06 does NOT compute occlusion bonus |

### S07 -- Input & Camera

| TR ID | Requirement |
|-------|-------------|
| TR-S07-001 | 5-state movement: IDLE/WALK/RUN/CROUCH/COVER with defined transitions |
| TR-S07-002 | UE4 traditional Input System (not Enhanced Input), KB/M + gamepad |
| TR-S07-003 | Sprint blocked in CROUCH/COVER; CoverAttach blocked in RUN |
| TR-S07-004 | Dodge: 150cm, 0.4s, 1.5s cooldown, does not change MovementState |
| TR-S07-005 | SpringArm camera: asymmetric retract (600cm/s) / extend (200cm/s), min 50cm |
| TR-S07-006 | FOV: 80deg normal, 90deg run, Lerp speed 4.0/s |
| TR-S07-007 | LookBehind: 180deg flip in 0.2s, movement continues, camera input blocked |
| TR-S07-008 | UI input blocking: OnUIStateChanged(true) zeroes all movement/camera axes |
| TR-S07-009 | All parameters in UInputCameraConfig DataAsset |

### S08 -- UI/HUD

| TR ID | Requirement |
|-------|-------------|
| TR-S08-001 | Screen state machine: LOBBY/HUD_ACTIVE/DIALOGUE/CHOICE/RESULT |
| TR-S08-002 | Pure display architecture: zero game logic in any Widget |
| TR-S08-003 | Detection meter: arc progress bar, color mapped to TrackingState, 0.2s color lerp |
| TR-S08-004 | Typewriter text: 30 chars/sec, first confirm shows full text, second advances |
| TR-S08-005 | CHOICE state: S07 movement input disabled via OnUIStateChanged |
| TR-S08-006 | Result screen: rating animation 0.4s, score breakdown, unlock cards, AutoSkip 5s |
| TR-S08-007 | DETECTED overrides all: Z-Order 50 flash overlay fires instantly |

### S10 -- Scoring & Rating

| TR ID | Requirement |
|-------|-------------|
| TR-S10-001 | FinalScore = W_s*Stealth + W_e*Efficiency + W_x*Exposure + W_p*PerfectBonus; weights sum to 1.0 |
| TR-S10-002 | FAIL determined by ERunResult, not by score; successful runs always get >= C |
| TR-S10-003 | Thresholds: S >= 90, A >= 75, B >= 55, C >= 30 |
| TR-S10-004 | PERIPHERAL_NOTICE counted but not in scoring formula |
| TR-S10-005 | Zero-phase config: PerfectBonus defaults to 100 |
| TR-S10-006 | All weights and thresholds in UScoringConfig DataAsset |

### S11 -- Save System

| TR ID | Requirement |
|-------|-------------|
| TR-S11-001 | UObserverSaveGame extends USaveGame with CRC32 checksum validation |
| TR-S11-002 | 2 slots MVP: slot_manual_0, slot_auto |
| TR-S11-003 | CommitSeenNode: synchronous blocking atomic write (same-frame disk persistence) |
| TR-S11-004 | Auto-save every 30s during RUN_ACTIVE (ObservationProgress increments only) |
| TR-S11-005 | Crash recovery via bRunInProgress flag |
| TR-S11-006 | Version migration: sequential v1->v2->v3 migration chain |
| TR-S11-007 | Corruption: rename to _corrupted_[timestamp].sav, reset to new game, no crash |
| TR-S11-008 | Single write queue (FIFO) prevents concurrent slot writes |

---

## 9. Required ADRs

### Priority 1: Before Any Code (Foundation + Core Decisions)

| ADR ID | Title | Scope | Why Before Code |
|--------|-------|-------|-----------------|
| ADR-001 | **GameInstanceSubsystem Pattern** | All systems | Confirms S01/S03/S05/S10/S11 as UGameInstanceSubsystem; S06 as level actor singleton; establishes subsystem discovery pattern |
| ADR-002 | **Event Bus: Dynamic Multicast Delegates** | All cross-system comms | Must lock down delegate naming/payload conventions before any subscriber code is written |
| ADR-003 | **DataAsset-Driven Configuration** | All tuning knobs | Every system references DataAssets; need to decide asset naming, hot-reload policy, default fallback |
| ADR-004 | **Shared Enum/Struct Module (ObserverCore)** | All systems | Must exist before any module can compile; defines all shared types |
| ADR-005 | **Initialization Order Contract** | S05/S06/S02/S01/S03 | Documents the boot sequence (Section 5.4) as binding contract |
| ADR-006 | **S01/S02 Dual Detection Sync Protocol** | S01, S02 | Resolves D-BLOCK-01: defines S02->S01 AlertLevel sync injection rule |
| ADR-007 | **Narrative Lock Protocol** | S01, S02, S03 | Resolves X-BLOCK-01: S01/S02 freeze during S03 IsNarrativeLocked |

### Priority 2: Before Related System Development

| ADR ID | Title | Scope | When Needed |
|--------|-------|-------|-------------|
| ADR-008 | **S06->S01 Cover Data Contract** | S01, S06 | Before S01 or S06 implementation; resolves C-BLOCK-03 (F_cover = 1 - EffectiveOcclusion) |
| ADR-009 | **S06->S01 Crowd Data Contract** | S01, S06 | Before S01 or S06 implementation; resolves C-BLOCK-04 (S06 provides raw density only) |
| ADR-010 | **RUN_END Settlement Ordering** | S03, S05, S10 | Before S05 implementation; S03 settlement must complete before S05 Step 7 |
| ADR-011 | **Chapter State Enum Unification** | S03, S05 | Resolves C-BLOCK-05: use S05's 4-value enum, S03 checks >= COMPLETED |
| ADR-012 | **S08/S10 Score Breakdown Data Contract** | S08, S10 | Before S08 result screen; unify FScoreBreakdown field names |
| ADR-013 | **S08/S07 Input Blocking Convention** | S07, S08 | Resolves C-WARN-03: use OnUIStateChanged delegate (not direct function call) |

### Priority 3: Deferrable to Implementation Phase

| ADR ID | Title | Scope | Notes |
|--------|-------|-------|-------|
| ADR-014 | **Save Version Migration Strategy** | S11 | Needed before any schema-breaking save change |
| ADR-015 | **UE5 Migration Plan** | All | Deferred until prototype loop validated |
| ADR-016 | **S04 MetaHuman Integration** | S04 | Deferred until UE5 migration |
| ADR-017 | **S12 Ability System Architecture** | S12, S01 | Post-MVP; S01 has placeholder FAbilityStealthModifiers |
| ADR-018 | **Performance Profiling Methodology** | All | Define benchmarking tools, target hardware spec |
| ADR-019 | **Automated Test Framework Setup** | All | FAutomationTestBase runner with -nullrhi |

---

## 10. Architecture Principles

### P1: Event-Driven Decoupling (Low Layers Never Reference High Layers)

Foundation and Core layer systems expose data via queries and changes via
Multicast Delegates. They never `#include` headers from Feature or Presentation
layers. This guarantees that S06 (Urban Environment) and S07 (Input/Camera)
can compile and run without any knowledge of S03 (Narrative) or S08 (UI).

### P2: DataAsset-Driven Configuration (Zero Hardcoded Gameplay Values)

Every tuning parameter -- detection rates, AI thresholds, camera FOV, scoring
weights, save intervals -- lives in a UDataAsset. Designers can iterate without
programmer involvement or recompilation. Systems must validate DataAsset values
at initialization and fall back to safe defaults if invalid.

### P3: GameInstanceSubsystem as System Backbone

All cross-level persistent systems (S01, S03, S05, S10, S11) are implemented
as UGameInstanceSubsystem subclasses. This guarantees their state survives level
transitions (LOBBY map <-> gameplay map) without manual serialization. Level-bound
systems (S06) use AActor singletons that are initialized fresh each level load.

### P4: Single Ownership, Read-Only Sharing

Every data field has exactly one owning system that may write to it. All other
systems access it read-only via getter functions or delegate payloads. This
eliminates race conditions and makes debugging straightforward: "who changed
this value?" always has a single answer.

### P5: Fail-Safe Degradation (Never Crash on Bad Data)

Systems must handle missing dependencies gracefully:
- S01 without S02: pause detection, log warning
- S06 query out of bounds: return 0.0, no crash
- S11 corrupted save: reset to new game, show UI notice
- S03 unknown FlagID: treat as unset, log warning

No system may crash the game due to data from another system being unavailable,
malformed, or out of expected range.

---

## 11. Open Questions

| ID | Question | Impact | Blocked Systems | Proposed Resolution |
|----|----------|--------|-----------------|---------------------|
| OQ-01 | S04 GDD not started -- what is the minimum viable MetaHuman preset system for MVP? | Feature completeness | S04, S05 (unlock integration) | Create minimal S04 GDD with 3 preset bodies + 3 outfits; defer MetaHuman customization sliders to Vertical Slice |
| OQ-02 | S09 Audio GDD interface validation -- 5 systems send events to S09 but no S09 GDD validates reception | Interface correctness | S09 | Prioritize writing S09 GDD receiver stubs before implementation of sending systems |
| OQ-03 | 18m-35m "perception blind zone" (D-WARN-01) -- is this acceptable gameplay? | Dominant strategy risk | S01 design balance | Playtest in prototype; if exploited, shrink D_lost to 25m or introduce directional indicator degradation |
| OQ-04 | Cross-chapter difficulty scaling -- no document defines parameter progression from Chapter 1 to 3 | Difficulty curve | S01, S02, S10 | Create `design/balance/difficulty-scaling.md` before entering production |
| OQ-05 | RUN_END Step 3 -> Step 7 timing: is S03's 10-step settlement synchronous or async? | Unlock correctness | S03, S05 | ADR-010 must resolve this; recommend S05 waits for S03 OnChapterSettlementComplete before proceeding to Step 5+ |
| OQ-06 | S10/S08 score breakdown field mismatch (D-WARN-04) -- which naming wins? | UI display correctness | S08, S10 | ADR-012 must unify; recommend S10 output matches display semantics (BaseScore, DetectionPenalty, TimeBonus, PerfectBonus) |
| OQ-07 | Entity registry (entities.yaml) is empty -- TR/formula values not cross-checkable | Consistency tooling | All | Populate entities.yaml from this architecture document as part of ADR-004 work |

---

## Appendix A: Cross-Review Resolution Status

The following blocking issues from `gdd-cross-review-2026-04-29.md` have been
addressed in GDD revisions and are reflected in this architecture document:

| Issue ID | Status | Resolution |
|----------|--------|------------|
| C-BLOCK-01 (Engine version) | RESOLVED | GDDs correctly target UE 4.26.2 for prototype; game-concept updated to reflect dual-phase engine strategy |
| C-BLOCK-02 (FRunConfig fields) | RESOLVED | S05 FRunConfig now includes TimeOfDay, TargetDurationSeconds, PhaseDefinitions, AreaID |
| C-BLOCK-03 (Cover data scale) | RESOLVED | S01 uses `F_cover = 1.0 - S06.EffectiveOcclusion` (documented in S01 GDD Section 4.8) |
| C-BLOCK-04 (Crowd formula) | RESOLVED | S06 outputs raw density only; S01 computes F_crowd internally (S06 GDD Section 4.2 updated) |
| C-BLOCK-05 (Chapter enum) | RESOLVED | S05 uses 4-value enum; S03 checks `>= COMPLETED` to include Mastered (S05 GDD Section 3.2.1 note) |
| D-BLOCK-01 (Dual detection) | RESOLVED | S01 GDD Section 3.13 defines D-BLOCK-01 sync constraint: S02 SUSPICIOUS -> S01 D >= theta_danger |
| X-BLOCK-01 (Narrative lock) | RESOLVED | S01 GDD Edge Case EC-11 defines DetectionLevel freeze during narrative lock |

---

*Document End -- Observer Protocol Master Architecture v1.0*
*Next Steps: Create ADR-001 through ADR-007 (Priority 1) before any implementation begins*
