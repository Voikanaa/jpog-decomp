"""Measure reimplementation coverage and update docs/progress.md, the README badge and the
README progress cards (docs/progress-light.svg, docs/progress-dark.svg).

Usage: python tools/coverage.py [--build build/x86-debug] [--check]

On x86, our reimplemented functions have the same signatures and calling conventions as the
originals, so MSVC mangles them to the same names. Coverage is therefore the set of original
exported functions (symbols/<Module>.exports.csv) that are also defined in our static library
for that module. Exports our design deliberately replaces (SUPERSEDED) are listed separately and
left out of the percentage. Requires an up-to-date x86 build.

It also reports "unmatched" symbols: Toshi:: symbols we define that match no original export.
These usually mean a signature drifted from the original (e.g. `const float*` vs
`const float* const`, which MSVC mangles differently); --check fails on them.

--check exits non-zero if a generated file is out of date or a symbol is unmatched (used in CI).
"""
import argparse
import csv
import os
import re
import subprocess
import sys

import msvc
import progress_card

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROGRESS = os.path.join(ROOT, "docs", "progress.md")
README = os.path.join(ROOT, "README.md")
TABLE_MARKERS = ("<!-- coverage:begin -->", "<!-- coverage:end -->")
BADGE_MARKERS = ("<!-- coverage-badge:begin -->", "<!-- coverage-badge:end -->")
CARDS = {theme: os.path.join(ROOT, "docs", f"progress-{theme}.svg") for theme in progress_card.THEMES}

# Original module -> our static library (relative to the build directory). Modules without a
# library yet report 0%.
MODULES = [
    ("TKernelInterface", "src/toshi/kernel/toshi_kernel.lib"),
    ("TApplication", "src/toshi/application/toshi_application.lib"),
    ("TInputInterface", "src/toshi/input/toshi_input.lib"),
    ("TInputDXInterface", "src/toshi/inputdx/toshi_inputdx.lib"),
    ("TRenderInterface", "src/toshi/render/toshi_render.lib"),
    ("TRenderD3DInterface", "src/toshi/renderd3d/toshi_renderd3d.lib"),
    ("TTerrainInterface", "src/toshi/terrain/toshi_terrain.lib"),
    ("PPropertyParser", "src/ppropertyparser/ppropertyparser.lib"),
    ("TGuiInterface", "src/toshi/gui/toshi_gui.lib"),
    ("PGUICore", "src/pguicore/pguicore.lib"),
    ("PGUIRenderer", "src/pguirenderer/pguirenderer.lib"),
    ("SimJPTerrain", "src/simjpterrain/simjpterrain.lib"),
    ("Units", "src/game/jpog_units.lib"),
    ("TLineShaderD3D", "src/toshi/lineshader/toshi_lineshader.lib"),
    ("TSkinShaderD3D", "src/toshi/skinshader/toshi_skinshader.lib"),
    ("TSpriteShaderD3D", "src/toshi/spriteshader/toshi_spriteshader.lib"),
    ("TSysShaderD3D", "src/toshi/sysshader/toshi_sysshader.lib"),
    ("TTerrainShaderD3D", "src/toshi/terrainshader/toshi_terrainshader.lib"),
    ("SimJP", "src/game/jpog_game.lib"),  # only the complete classes
]

DEFINED_SYMBOL = re.compile(r"\bSECT[0-9A-F]+\s.*External\s+\|\s+(\S+)")


# Exports deliberately not reimplemented because our design replaces them, so they are left out
# of the coverage denominator and listed in their own column. Patterns are substrings of the
# mangled name.
SUPERSEDED = {
    # The original 32-bit packed heap: TMemory runs on the C runtime heap instead (docs/plan.md,
    # "Memory"). No other module imports these.
    "TKernelInterface": (
        "MemBlockSlot@TMemory@Toshi@@", "?AllocMem@TMemory@", "?ConvertProcessToHole@TMemory@",
        "?DumpMemInfoToFile@TMemory@", "?ExtendNodeSize@TMemory@", "?FreeMem@TMemory@",
        "?GetGlobalFlags@TMemory@", "?GetMemNodeFromAddress@TMemory@", "?GetNodeSize@TMemory@",
        "?GetProcessMemBlock@TMemory@", "?GetSlotIndex@TMemory@", "?IsAllocMB@TMemory@",
        "?IsMemNodeMB@TMemory@", "?IsProcess@TMemory@", "?MapSizeToFreeList@TMemory@",
        "?MemRecurse@TMemory@", "?MemRecurseR@TMemory@", "?SetHoleSize@TMemory@",
        "?SetProcess@TMemory@", "?m_szInvalidMemoryBlockId@TMemory@", "?m_szUnsedMemory@TMemory@",
        "?m_szValidMemoryBlockId@TMemory@",
    ),
    # Copies of inline functions of the game, which are counted for SimJP.
    "Units": ("AActionValues@@", "AQualities@@"),
}
# Compiler-generated "default constructor closures" (emitted only where a class with default
# arguments is default-constructed in an array); superseded in every module.
SUPERSEDED_EVERYWHERE = ("??_F",)


def superseded(module, name):
    patterns = SUPERSEDED.get(module, ()) + SUPERSEDED_EVERYWHERE
    return any(p in name for p in patterns)


# Helpers the compiler emits on its own (scalar/vector deleting destructors and the like); never our code.
COMPILER_GENERATED = ("??_G", "??_E", "??_H", "??_I", "??_R", "??_9", "??__G")  # + arrays, RTTI, vcall thunks
# Classes the original defines entirely inline (no exported members), so ours are header-only too.
HEADER_ONLY_CLASSES = ("?$TArray@", "?$TQList@", "?$TManagedPtr@", "?$TDList@", "?$TEmitter@", "?$TListener@",
                       "?$TNodeList@", "?$TMap@", "?$TNodeTree@", "?$TComparator@", "Comparator@TPCString@",
                       "?$TStack@", "?$THashMap@", "?$THash@", "?$TEqual@", "?$TSortedArray@",
                       "Comparator@TGUIPropertySpec@", "??0TGUIActionEvent@Toshi@@",
                       "TTransformData@Toshi@@", "TLineShader@Toshi@@",
                       "TVertexFactoryResource@Toshi@@", "TIndexFactoryResource@Toshi@@",
                       "TD3DAdapter@Toshi@@", "0APathElement@@", "ASteerLine@@QAE", "0ASteerRandomPoints@@",
                       "AShakeData@ACamera@@",
                       "TSkinMaterial@Toshi@@", "TSkinMesh@Toshi@@", "TSkinShader@Toshi@@",
                       "TSysMaterial@Toshi@@", "TSysMesh@Toshi@@", "TSysShader@Toshi@@",
                       "TSpriteMaterial@Toshi@@", "TSpriteMesh@Toshi@@", "TSpriteShader@Toshi@@",
                       "TGrassMaterial@Toshi@@", "TGrassMesh@Toshi@@", "TGrassShader@Toshi@@",
                       "TTerrainMaterial@Toshi@@", "TTerrainMesh@Toshi@@", "TTerrainShader@Toshi@@",
                       "TWaterMaterial@Toshi@@", "TWaterMesh@Toshi@@", "TWaterShader@Toshi@@",
                       "??0ADirectiveNode@@", "Statistic@AParkStatistics@@",
                       "AnimationLink@ASafariPoint@@", "ASafariPathNode@ASafariPath@@",
                       "ASafariUndoNode@ASafariNetwork@@", "OwnedGate@ASafariNetworkManager@@",
                       "??1FeatureChangeEvent@AFeatureInfo@@", "??1AOptionChangeEvent@@",
                       "??0TGUIRectangle@Toshi@@", "??0Node@TextureSet@PGUITRTextureFactory@@",
                       "TGUIValueChangeEvent@Toshi@@QAE", "??0Widgets@ADialogVisibleDinosField@@",
                       "?$TMap_TPair@", "?$TNodeWrapper@", "?$TConstNodeWrapper@", "?$TGUIPairNode@",
                       "TGUIStyleParameterInfo@Toshi@@",
                       "TGUIStateVarInfo@Toshi@@", "TGUIStateRule@Toshi@@", "TGUIInputManager@Toshi@@",
                       "ContextCommandInfo@TGUIInputContext@", "TopLevelInfo@TGUIInterface@",
                       "StateSlaveInfo@TGUIWidget@", "Neighbour@TGUIWindow@", "Cache@TGUIFrameComponent@",
                       "Data@TGUIComponentCache@", "?GetCount@TSumOfMinterms@", "?IsSame@TSumOfMinterms@",
                       # data-only terrain classes without exports: their implicit constructors
                       "??0TTerrainFieldBuffer@", "??0TStrataFieldBuffer@", "??0TShadowFieldBuffer@",
                       "??0TTerrainSectionSetElem@",
                       "?GetHighestPoint@TTerrainSection@",
                       "APrimIntersectResult@@Q", "APrimIntersectResult@@U", "??_7APrimIntersectResult@@",
                       "??1AAnimation@@",
                       "??0AUnitHashRef@@", "??0AUnitProxyNode@@", "??1AUnitProxyNode@@",
                       "RayIntersectList@APrim@@Q", "?AddChild@APrimComposite@@", "ATransform@@Q",
                       "Child@APrimComposite@@Q", "0AAttachmentObjectTypeData@@Q",
                       "1AAttachmentObjectTypeData@@Q",
                       "AUnitNNNode@AUnitNNManager@@", "?GetInstance@ASoundManager@",
                       "AFlockUnit@@Q", "0AFlockUnit@@", "1AFlockUnit@@",
                       "?HasFlags@AActiveUnit@@", "?SetFlags@AActiveUnit@@",
                       "?GetDriveModifiers@AUnitDinosaur@@", "?HasDinoFlag@AUnitDinosaur@@",
                       "?IsHuntNeedLow@AUnitDinosaur@@", "?RemoveFromStatistics@AUnitDinosaur@@",
                       "?SetDinoFlag@AUnitDinosaur@@", "?ResetEvent@AEnclosureAnalyser@@",
                       "?Carry@ADinoMoveState@@", "?CheckIfAwake@ADinoMoveState@@",
                       "?GetCageBase@ADinoMoveState@@", "?GetHangingPosition@ADinoMoveState@@",
                       "?IsDone@ADinoMoveState@@", "?Leave@ADinoMoveState@@",
                       "?LiftOrPutDown@ADinoMoveState@@", "?LowerCage@ADinoMoveState@@",
                       "?MoveCage@ADinoMoveState@@", "?PlayDoorAnimation@ADinoMoveState@@",
                       "?StartCarrying@ADinoMoveState@@",
                       "?EndCollisionSoundAfter@ASafariSteer@@", "?GetVehicle@ASafariSteer@@",
                       "?HitSmallUnit@ASafariSteer@@", "?IsAnythingOnGroundHit@ASafariSteer@@",
                       "?IsUserControlled@ASafariSteer@@", "?ReturnToDefaultState@ASafariSteer@@",
                       "?SetDepotDoor@ASafariSteer@@", "?SlowTurn@ASafariSteer@@",
                       "?StartCollisionEffects@ASafariSteer@@", "?EndWheelEffects@AUnitVehicle@@",
                       "?GetEffectMagnitude@AUnitVehicle@@", "?GetSafariSteer@AUnitVehicle@@",
                       "?GetSteerPosition@AUnitVehicle@@", "?PlayModelAnimation@AUnitVehicle@@",
                       "?ResetTyres@AUnitVehicle@@", "?SetMaterial@AUnitVehicle@@",
                       "?SetMaterialAlpha@AUnitVehicle@@", "?SetWheelEffect@AUnitVehicle@@",
                       "?ShowWheelEffect@AUnitVehicle@@", "?StopFire@AUnitVehicle@@",
                       "NearbyBuilding@ASafariSteer@@", "AAnimParticleSetting@AAnimParticleLibrary@@QAE",
                       "0APUnitAnalysisCacheData@ADinoPerception@@",
                       "0ATerritoryFactor@AUnitTerritory@@", "?GetBehaviour@AUnitBehaviour@@",
                       "?RequestStateUpdate@AUnitSelection@@", "AGeneticMod@@Q", "AUnitIconNode@@Q",
                       "AUnitAnimIconNode@@Q",
                       "ABuildingParticlesNode@@", "AInteriorLink@@", "ATreeNode@ATreeManager@@",
                       "ALensFlareParticles@@", "ALensFlareGroupParticles@@", "0AUpgradeAccessor@@",
                       "APlayItem@AAuxAestheticComponent@@Q", "0ABlockPathNode@@", "0ARoadPathNode@@",
                       "0ARoadAddonNode@ARoadPoint@@", "0ARoadSegmentRefNode@@", "1ARoadSegmentRefNode@@",
                       "ARenderList@AWallManager@@", "AreaIterator@AWallManager@@A", "AreaIterator@AWallManager@@Q",
                       "?GetInterface@TRenderInterface@")


# Classes that the original has but doesn't export; they are known by their TClass and vtable.
NOT_EXPORTED_CLASSES = ("??0TTerrainGrassMesh@", "??0TTerrainMeshEx@",
                        "SelectedItem@AUnitSelectionHudElement@@", "?GetCar@AMiniSafariState@@",
                        "AMiniGameModeHudElement", "PreRenderEvent@ARenderer@@Q",
                        "?GetTurret@ATurretControlState@@", "APPMHandler@@Q",
                        "ASoundSetting@AAmbientSoundManager@@Q", "AWeatherSounds@AAmbientSoundManager@@Q",
                        "?CreateTransitions@AMiniRgrAttackState@@", "?Refuse@AMiniRgrAttackState@@",
                        "?EnableShaking@ACamera@@", "?StopMoving@ACamera@@",
                        "?GetMiniGameEmitter@AUnitHelicopterCommon@@",
                        "??0Target@AMiniGameState@@", "??1Target@AMiniGameState@@", "??_7Target@AMiniGameState@@",
                        "@Target@AMiniGameState@@", "ProxUnit@AMiniGameState@@Q", "Arrow@AMiniGameState@@U",
                        "Arrow@AMiniGameState@@Q", "??_7Arrow@AMiniGameState@@", "@Features@AMiniGameState@@",
                        "?CountShot@AMiniGameState@@", "?DrawArrowToTarget@AMiniGameState@@",
                        "?PaintFadeIn@AMiniGameState@@", "?PaintScope@AMiniGameState@@",
                        "?ProcessZoomButton@AMiniGameState@@", "?ShowPhotoScores@AMiniGameState@@",
                        "?UpdateFlash@AMiniGameState@@", "?UpdateMoneySlide@AMiniGameState@@",
                        "?UpdatePhotoCapture@AMiniGameState@@", "?UpdateShootAim@AMiniGameState@@",
                        "@AScoreHudElement@@", "??0AScoreHudElement@@",
                        "??1AScoreHudElement@@", "??_7AScoreHudElement@@",
                        "@AMiniGameStatsHudElement@@", "??0AMiniGameStatsHudElement@@",
                        "??1AMiniGameStatsHudElement@@", "??_7AMiniGameStatsHudElement@@",
                        "@ARadarHudElement@@", "??0ARadarHudElement@@",
                        "??1ARadarHudElement@@", "??_7ARadarHudElement@@",
                        "@AHudElement@@", "@AWidgetHudElement@@", "@AHelpMessageHudElement@@", "??0AHudElement@@",
                        "??0AWidgetHudElement@@", "??0AHelpMessageHudElement@@", "??1AHudElement@@",
                        "??1AWidgetHudElement@@", "??1AHelpMessageHudElement@@", "??_7AHudElement@@",
                        "??_7AWidgetHudElement@@", "??_7AHelpMessageHudElement@@",
                        "PlacementInfo@ABuildPlacementState@@",
                        "@AParticles@@", "??0AParticles@@", "??1AParticles@@", "??4AParticles@@", "??_7AParticles@@",
                        "ALockedMesh@AParticleSystem@@Q", "AMeshNode@AParticleSystem@@Q",
                        "AParticlesNode@AParticleSystem@@QAE", "??0AAnimatableObjectNode@AParticleSystem@@",
                        "??1AAnimatableObjectNode@AParticleSystem@@", "?Activate@AParticleSystem@@",
                        "?FlushMeshes@AParticleSystem@@", "?GetInstance@AParticleSystem@@",
                        "?ReturnModel@AParticleSystem@@", "?SetNumVisible@AParticleSystem@@",
                        "?TakeWaiting@AParticleSystem@@", "_helper@VTCString@Toshi@@", "_helper_eh@VTCString@Toshi@@",
                        "ConstVisitor@AGeom@@Q", "ConstVisitor@AGeom@@6", "DinoInfo@ADinoAnalyserComponent@@Q",
                        "Population@AHatcheryComponent@@",
                        "APhoto@APhotoAlbum@@", "DinoSeen@APhotoAlbum@@", "DinoRequirementNode@APhotoAlbum@@",
                        "ParamData@AWindowsVideoOptionsDialog@@", "RowData@AWindowsControlsOptionsDialog@@",
                        "RowData@AStructureSummaryDialog@@",
    "@ASwarmParticles@@", "??0ASwarmParticles@@", "??1ASwarmParticles@@",
    "??_7ASwarmParticles@@",
    "@AButterflyParticles@@", "??0AButterflyParticles@@", "??1AButterflyParticles@@",
    "??_7AButterflyParticles@@", "Flight@AButterflyParticles@@Q",
    "@AFlyingModelParticles@@", "??0AFlyingModelParticles@@", "??1AFlyingModelParticles@@",
    "??_7AFlyingModelParticles@@",
    "@AFishParticles@@", "??0AFishParticles@@", "??1AFishParticles@@",
    "??_7AFishParticles@@",
    "@ALandModelParticles@@", "??0ALandModelParticles@@", "??1ALandModelParticles@@",
    "??_7ALandModelParticles@@",
    "@ACloudParticles@@", "??0ACloudParticles@@", "??1ACloudParticles@@",
    "??_7ACloudParticles@@",
    "@AElectricFenceParticles@@", "??0AElectricFenceParticles@@", "??1AElectricFenceParticles@@",
    "??_7AElectricFenceParticles@@",
    "@AFireDisasterParticles@@", "??0AFireDisasterParticles@@", "??1AFireDisasterParticles@@",
    "??_7AFireDisasterParticles@@",
    "@AMistParticles@@", "??0AMistParticles@@", "??1AMistParticles@@",
    "??_7AMistParticles@@",
    "@APuffCloudParticles@@", "??0APuffCloudParticles@@", "??1APuffCloudParticles@@",
    "??_7APuffCloudParticles@@",
    "@AArrayParticles@@", "??0AArrayParticles@@", "??1AArrayParticles@@", "??_7AArrayParticles@@",
    "@ASplashParticles@@", "??0ASplashParticles@@", "??1ASplashParticles@@",
    "??_7ASplashParticles@@", "@ASparkParticles@@", "??0ASparkParticles@@", "??1ASparkParticles@@",
    "??_7ASparkParticles@@", "@ABloodParticles@@", "??0ABloodParticles@@", "??1ABloodParticles@@",
    "??_7ABloodParticles@@", "@ASmokeParticles@@", "??0ASmokeParticles@@", "??1ASmokeParticles@@",
    "??_7ASmokeParticles@@", "@AFireParticles@@", "??0AFireParticles@@", "??1AFireParticles@@",
    "??_7AFireParticles@@", "?Start@AParticleSystem@@", "??$Start@",
    "@ALensFlareParticles@@", "??0ALensFlareParticles@@", "??1ALensFlareParticles@@",
    "??_7ALensFlareParticles@@",
    "@ALensFlareGroupParticles@@", "??0ALensFlareGroupParticles@@", "??1ALensFlareGroupParticles@@",
    "??_7ALensFlareGroupParticles@@",
    "@ALensFlareLocatorParticles@@", "??0ALensFlareLocatorParticles@@", "??1ALensFlareLocatorParticles@@",
    "??_7ALensFlareLocatorParticles@@",
    "@AAvoidanceBeconParticles@@", "??0AAvoidanceBeconParticles@@", "??1AAvoidanceBeconParticles@@",
    "??_7AAvoidanceBeconParticles@@",
    "@ABuildingParticles@@", "??0ABuildingParticles@@", "??1ABuildingParticles@@",
    "?StopEmitting@AAvoidBeaconComponent@", "?SetParticlesActive@ADinoLureComponent@",
    "@ADebrisParticles@@", "??0ADebrisParticles@@", "??1ADebrisParticles@@", "??_7ADebrisParticles@@",
    "@ATornadoParticles@@", "??0ATornadoParticles@@", "??1ATornadoParticles@@", "??_7ATornadoParticles@@",
    "@AMusterPulseParticles@@", "??0AMusterPulseParticles@@", "??1AMusterPulseParticles@@",
    "??_7AMusterPulseParticles@@",
    "?FillParams@AAnimParticleSetting@",
    "AAnimationItem@AInteriorAnimatingPathData@@Q", "AAnimationItemRef@AInteriorAnimatingPath@@Q",
    "?GetAestheticState@AInteriorAnimatingPath@@", "?GetAnimatingData@AInteriorAnimatingPath@@",
    "DinoRequirement@AMusterTrigger@@Q",
    "@AFloat@@", "??0AFloat@@", "??1AFloat@@", "ATimedFloat@AFloatHudElement@@Q",
    "?ForgetFarStrandedVisitors@AVisSafariComponent@@", "?GetFacing@AVisSafariComponent@@",
    "?GetJeepSteer@AVisSafariComponent@@", "?IsWayComplete@AVisSafariComponent@@",
    "?FinishCrash@AVisBalloonComponent@@", "?UpdateCurrentWaypoint@ABalloonWaypointState@@",
    "?SetRandomRatios@ADynamicsSteer@@", "?GetBuilding@AFoodDispComp@@", "?HasReachedLimit@AFoodDispComp@@",
    "?SetFlagBits@AFoodDispComp@@",
    "@AParkEvent@@", "??0AParkEvent@@", "??1AParkEvent@@", "??_7AParkEvent@@", "AParkEventInfo@@QAE",
    "AParkEventFilter@@QAE", "Folder@AParkEventSystem@@QAE", "DelayedEvent@AParkEventSystem@@",
    "@AParkEventHudElement@@", "??0AParkEventHudElement@@", "??1AParkEventHudElement@@", "??_7AParkEventHudElement@@",
    "@AMoneyHudElement@@", "??0AMoneyHudElement@@", "??1AMoneyHudElement@@", "??_7AMoneyHudElement@@",
    "@AParkStatsHudElement@@", "??0AParkStatsHudElement@@", "??1AParkStatsHudElement@@", "??_7AParkStatsHudElement@@",
    "@AUnitLabelHudElement@@", "??0AUnitLabelHudElement@@", "??1AUnitLabelHudElement@@", "??_7AUnitLabelHudElement@@",
    "@AUnitStatsHudElement@@", "??0AUnitStatsHudElement@@", "??1AUnitStatsHudElement@@", "??_7AUnitStatsHudElement@@",
    "@ASample@@", "??0ASample@@", "??1ASample@@", "??_7ASample@@", "ItemListData@ADNAInventoryDialog@@",
    "ItemListData@AFossilMarketDialog@@",
                        "AMusicAttrib@AMusicManager@@", "ADinoNotes@ADinopediaSpeciesListDialog@@QAE",
                        "UnitCache@ADinoPerception@@", "??0ATerritoryDecal@@", "??1ATerritoryDecal@@",
                        "??_7ATerritoryDecal@@", "@ATimeLeftHudElement@@", "??0ATimeLeftHudElement@@",
                        "??1ATimeLeftHudElement@@", "??_7ATimeLeftHudElement@@", "??0AMissionFnPtrWrapper@@",
                        "@AVisitorDinoAnimInteractionNode@@", "??0AVisitorDinoAnimInteractionNode@@",
                        "??1AVisitorDinoAnimInteractionNode@@", "??_7AVisitorDinoAnimInteractionNode@@",
                        "@ASingleVisitorAnimInteractionNode@@", "??0ASingleVisitorAnimInteractionNode@@",
                        "??1ASingleVisitorAnimInteractionNode@@", "??_7ASingleVisitorAnimInteractionNode@@",
                        "HintInfo@AMission@@", "MissionInfo@AMissionController@@QAE",
                        "AObjectiveInfo@AMissionController@@QAE",
                        "ATreeRegionsPreview@ATreeManager@@", "ASaveHeader@ALoadSaveState@@",
                        "ASaveSortFunctor@ALoadSaveState@@S", "?DeleteSaveHeaders@ALoadSaveState@@",
                        "?Ask@ALoadSaveStateWin@@", "?LoadGame@ALoadSaveStateWin@@",
                        "?OpenMainMenu@AFrontEndSplashState@@", "?ShowImage@AFrontEndDemoState@@",
                        "?ShowNextImage@AFrontEndDemoState@@", "?IsMenuButton@AFrontEndMainMenuState@@",
                        "?ShowVersion@AFrontEndMainMenuState@@", "?StartBackgroundMovie@AFrontEndMainMenuState@@",
                        "?FillList@AFrontEndScenarioState@@", "?GetSelectedMission@AFrontEndScenarioState@@",
                        "?ShowCompleted@AFrontEndScenarioState@@", "?ShowInfo@AFrontEndScenarioState@@",
                        "?ShowKind@AFrontEndScenarioState@@", "?StartOrBeep@AFrontEndScenarioState@@",
                        # Units.dll
                        "AUnitNode@AUnitTornado@@Q", "?GetNumTraits@AUnitTornado@@",
                        "?Imp_UpdateAesthetics@AUnitInvisBeacon@@", "?SetBalloonVisible@AUnitBalloon@@",
                        "?SetModelsPosition@AUnitBalloon@@", "?StartCrash@AUnitBalloon@@",
                        "?UpdateCrash@AUnitBalloon@@", "?UpdateSway@AUnitBalloon@@",
                        "?ShowNewUnit@AUnitVisitorDialog@@",
                        "?0AInputHandler@@", "?1AInputHandler@@", "_7AInputHandler@@", "@AInputHandler@@",
                        "AMaterialLibraryFiles@@", "MaterialLibrary@ARootTask@@Q")


def original_exports(module):
    """All exported mangled names (functions and data)."""
    path = os.path.join(ROOT, "symbols", f"{module}.exports.csv")
    with open(path, newline="", encoding="utf-8") as f:
        return {row["name"] for row in csv.DictReader(f)}


# Library and compiler symbols that can appear in a module's library.
NOT_MODULE_SYMBOLS = ("@std@@", "@std@@YA", "std@@YA_NUstrong_ordering@", "std@@YA_NUpartial_ordering@",
                      "?fabs@@YAMM@Z", "?sqrt@@YAMM@Z",
                      "?copysign@@YAMMM@Z", "??$isfinite@N@@", "??$isfinite@M@@", "?fpclassify@@YAHN@Z",
                      "?fpclassify@@YAHM@Z", "??_C@",
                      "__empty_global_delete", "??2@Y", "??3@Y", "??_U@Y", "??_V@Y")


# Only in the two VicinityHashCompare functions the original repeats a bool instead of referring back to it.
REPEATED_BOOL = "AAI_NI_NP6G"


def original_name(symbol):
    """The original (VC6) mangling of one of our symbols. VC6 encodes a const pointer static data
    member (`static const T* const x`) as `2PB...B`, modern MSVC as `2QB...B`. Both encode a const
    array as `2QB...B`, so look for the unchanged symbol too."""
    if symbol.startswith("?VicinityHashCompare@"):
        return symbol.replace("AAI_NI2P6G", REPEATED_BOOL)
    return re.sub("@@([0-2])QB", r"@@\1PB", symbol)  # private, protected or public


def our_name(name):
    """Our compiler's mangling of an original (VC6) export name; the inverse of original_name."""
    if name.startswith("?VicinityHashCompare@"):
        return name.replace(REPEATED_BOOL, "AAI_NI2P6G")
    return re.sub("@@([0-2])PB(.*B)$", r"@@\1QB\2", name)


def other_exports(module):
    """Exports of every other module (cached)."""
    if module not in _OTHER_EXPORTS:
        _OTHER_EXPORTS[module] = set().union(*(original_exports(m) for m, _ in MODULES if m != module))
    return _OTHER_EXPORTS[module]


_OTHER_EXPORTS = {}


def original_functions(module):
    """Mangled names of exported functions (data symbols such as vtables are excluded)."""
    path = os.path.join(ROOT, "symbols", f"{module}.exports.csv")
    with open(path, newline="", encoding="utf-8") as f:
        return {row["name"] for row in csv.DictReader(f) if "(" in row["demangled"]}


def defined_symbols(lib_path):
    out = subprocess.run([msvc.tool("dumpbin.exe"), "/nologo", "/symbols", lib_path],
                         capture_output=True, text=True, check=True, errors="replace").stdout
    return {m.group(1) for m in map(DEFINED_SYMBOL.search, out.splitlines()) if m}


def total_skipped(modules):
    return sum(len({f for f in original_functions(m) if superseded(m, f)}) for m, _ in modules)


def measure(build_dir):
    """Returns the markdown table, the overall percentage, the unmatched symbols and the
    (reimplemented, counted) functions per module."""
    rows = ["| Module | Functions | Superseded | Reimplemented | Coverage |", "|---|---:|---:|---:|---:|"]
    total = done = 0
    unmatched = []
    stats = {}
    for module, lib in MODULES:
        functions = original_functions(module)
        skipped = {f for f in functions if superseded(module, f)}
        counted = functions - skipped
        implemented = 0
        if lib:
            lib_path = os.path.join(build_dir, lib)
            if not os.path.exists(lib_path):
                sys.exit(f"{lib_path} not found; build the x86-debug preset first")
            ours = defined_symbols(lib_path)
            implemented = len(counted & (ours | {original_name(s) for s in ours}))
            exports = original_exports(module)
            # C++ symbols of this module (Toshi:: for the kernel, all for the others; symbols
            # another module exports, e.g. inline kernel code, are not this module's).
            unmatched += [f"{module}: {s}" for s in sorted(ours)
                          if s.startswith("?") and (module != "TKernelInterface" or "@Toshi@@" in s)
                          and "?A0x" not in s and exports.isdisjoint((s, original_name(s)))
                          and original_name(s) not in other_exports(module)
                          and not any(x in s for x in NOT_MODULE_SYMBOLS)
                          and not s.startswith(COMPILER_GENERATED)
                          and not any(c in s for c in HEADER_ONLY_CLASSES + NOT_EXPORTED_CLASSES)
                          and "@jpog@@" not in s]  # our own helpers (namespace jpog)
        stats[module] = (implemented, len(counted))
        total += len(counted)
        done += implemented
        rows.append(f"| {module} | {len(functions)} | {len(skipped)} | {implemented} | "
                    f"{implemented / len(counted):.1%} |")
    rows.append(f"| **Total** | **{total + total_skipped(MODULES)}** | **{total_skipped(MODULES)}** | **{done}** | "
                f"**{done / total:.1%}** |")
    return "\n".join(rows), 100.0 * done / total, unmatched, stats


def badge(percent):
    color = "red" if percent < 10 else "orange" if percent < 50 else "yellow" if percent < 90 else "brightgreen"
    # Raw HTML rather than markdown image syntax: the README badge block is an HTML <p>.
    url = f"https://img.shields.io/badge/reimplemented-{percent:.1f}%25-{color}?style=flat-square"
    return f'<img alt="Reimplemented" src="{url}">'


def replace_between(text, markers, content):
    begin, end = markers
    start, stop = text.index(begin) + len(begin), text.index(end)
    return text[:start] + content + text[stop:]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", default=os.path.join(ROOT, "build", "x86-debug"))
    parser.add_argument("--check", action="store_true", help="fail if the generated sections are out of date")
    args = parser.parse_args()

    table, percent, unmatched, stats = measure(args.build)
    for symbol in unmatched:
        print(f"unmatched: {symbol}", file=sys.stderr)
    # (path, function from the current text to the generated text)
    targets = [
        (PROGRESS, lambda text: replace_between(text, TABLE_MARKERS, "\n" + table + "\n")),
        (README, lambda text: replace_between(text, BADGE_MARKERS, badge(percent))),
    ] + [(path, lambda _, theme=theme: progress_card.render(stats, theme)) for theme, path in CARDS.items()]

    stale = []
    for path, generate in targets:
        text = ""
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                text = f.read()
        updated = generate(text)
        if updated == text:
            continue
        stale.append(os.path.relpath(path, ROOT))
        if not args.check:
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(updated)

    if args.check:
        if stale:
            sys.exit(f"out of date: {', '.join(stale)}; run python tools/coverage.py")
        if unmatched:
            sys.exit(f"{len(unmatched)} symbol(s) match no original export (signature mismatch?)")
        return
    print(table)


if __name__ == "__main__":
    main()
