# Optimizing the tests themselves takes MSVC longer than everything else in a release build together, and
# only the code they test matters.
if(MSVC)
  string(REPLACE "/O2" "/Od" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
endif()

# What stands in for the other parts of the game, for all programs that test it.
add_library(jpog_test_support OBJECT
  game/TestDinosaur.cpp
  game/TestDinosaur.h
  game/TestFmod.cpp
  game/TestFmod.h
  game/TestGameKernel.cpp
  game/TestGameKernel.h
  game/TestParkManagers.cpp
  game/TestParkManagers.h
  game/TestParkState.cpp
  game/TestParkState.h
  game/TestParticles.cpp
  game/TestParticles.h
  game/TestSoundManager.cpp
  game/TestStates.cpp
  game/TestStates.h
  game/TestUnit.cpp
  game/TestUnit.h
  game/TestVisibleUnit.cpp
  game/TestWeatherLink.cpp
  game/TestWeatherLink.h
)
target_include_directories(jpog_test_support PRIVATE .)
target_link_libraries(jpog_test_support PRIVATE jpog_game doctest)
target_compile_definitions(jpog_test_support PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")

add_executable(jpog_tests
  main.cpp
  support/Differential.h
  support/FloatCompare.h
  support/OriginalModule.cpp
  support/OriginalModule.h
  application/TApplicationTests.cpp
  game/AAccessorTests.cpp
  game/AActiveUnitTests.cpp
  game/AAnimatableObjectTests.cpp
  game/AAnimationDataTests.cpp
  game/AAnimationStateTests.cpp
  game/AAnimParticleLibraryTests.cpp
  game/AAreaTriggerTests.cpp
  game/AAutoLoadingDataTests.cpp
  game/AAutosaveManagerTests.cpp
  game/AAvoidBeaconComponentTests.cpp
  game/ABINKMoviePlayerTests.cpp
  game/ABuildingAnimationSystemTests.cpp
  game/ABuildingAnimationTests.cpp
  game/ABuildingParticlesTests.cpp
  game/ABuildPlacementStateTests.cpp
  game/ACameraMoveTests.cpp
  game/ACollider2DTests.cpp
  game/AConstantsTests.cpp
  game/ACreatureSteerTests.cpp
  game/ACreditsStateTests.cpp
  game/ACRIMoviePlayerTests.cpp
  game/ADinoDataTests.cpp
  game/ADinoLureComponentTests.cpp
  game/ADinoMoveStateTests.cpp
  game/ADinoPerceptionTests.cpp
  game/ADiseaseManagerTests.cpp
  game/ADNAManagerTests.cpp
  game/ADriveTests.cpp
  game/ADriveVehicleStateTests.cpp
  game/ADynamicsTests.cpp
  game/AEnclosureAnalyserTests.cpp
  game/AFeatureTests.cpp
  game/AFloatHudElementTests.cpp
  game/AFlockTests.cpp
  game/AFollowStateTests.cpp
  game/AFoodDispCompTests.cpp
  game/AFossilHuntTests.cpp
  game/AFrontEndMovieStateTests.cpp
  game/AFSMParserTests.cpp
  game/AGameControllerTests.cpp
  game/AGameDialogTests.cpp
  game/AGameMenuStateTests.cpp
  game/AGeomTemplateTests.cpp
  game/AGeomTests.cpp
  game/AGraphHudElementTests.cpp
  game/AGraphicsDetailTests.cpp
  game/AGUIInputContextTests.cpp
  game/AGUIMatLibPictureTests.cpp
  game/AGUIMenuTests.cpp
  game/AGUIRenderModelTests.cpp
  game/AGUISystemTests.cpp
  game/AHatcheryComponentTests.cpp
  game/AHelicopterSteerTests.cpp
  game/AHelipadEntranceComponentTests.cpp
  game/AInputMapTests.cpp
  game/AInteriorAnimatingPathTests.cpp
  game/Airfield.cpp
  game/AKinematicsObstructionTests.cpp
  game/ALocaleTests.cpp
  game/ALocatorTests.cpp
  game/ALODRoadSteerTests.cpp
  game/AMaterialLibraryFilesTests.cpp
  game/AMenuStateTests.cpp
  game/AMessagePopupTests.cpp
  game/AMiniGameStateTests.cpp
  game/AMinimapTests.cpp
  game/AModelReposTests.cpp
  game/AMusicManagerTests.cpp
  game/ANeuralNetTests.cpp
  game/AnimationFixture.h
  game/AOptionLogicTests.cpp
  game/AOptionsTests.cpp
  game/AParamTests.cpp
  game/AParkInfoTests.cpp
  game/AParkManagerDialogStateTests.cpp
  game/AParkManagerTests.cpp
  game/AParkTimeTests.cpp
  game/AParserTests.cpp
  game/APlayerInfoTests.cpp
  game/APositionArrowTests.cpp
  game/APrimTests.cpp
  game/ARendererTests.cpp
  game/AResearchTests.cpp
  game/ARoadAddonInteractionTests.cpp
  game/ARoadNetworkTests.cpp
  game/ARootStateTests.cpp
  game/ASafariSteerTests.cpp
  game/ASaveDataTests.cpp
  game/AScopeCameraTests.cpp
  game/AScriptMoveStateTests.cpp
  game/AScrollingStateTests.cpp
  game/ASecurityCameraComponentTests.cpp
  game/ASelectStateTests.cpp
  game/AServiceTargetTests.cpp
  game/AShootingUnitComponentTests.cpp
  game/AStaffControllerTests.cpp
  game/ASteerKinematics2DTests.cpp
  game/ASteerManagerTests.cpp
  game/ASteerTests.cpp
  game/ATerrainAnalyserComponentTests.cpp
  game/ATerrainSelectionTests.cpp
  game/AToshiAnimationSystemTests.cpp
  game/ATreeDistributionTests.cpp
  game/ATriggerTests.cpp
  game/ATurretComponentTests.cpp
  game/AUnitArtifactTests.cpp
  game/AUnitBehaviourTests.cpp
  game/AUnitBuildingTests.cpp
  game/AUnitComponentTests.cpp
  game/AUnitDialogTests.cpp
  game/AUnitDinosaurDialogTests.cpp
  game/AUnitDinosaurOrderDialogTests.cpp
  game/AUnitDinosaurTests.cpp
  game/AUnitFactoryTests.cpp
  game/AUnitHatcheryDialogTests.cpp
  game/AUnitHelicopterTests.cpp
  game/AUnitIconsTests.cpp
  game/AUnitManagerTests.cpp
  game/AUnitNNPerceptionTests.cpp
  game/AUnitPopupTests.cpp
  game/AUnitSelectionTests.cpp
  game/AUnitTimerTests.cpp
  game/AUnitVehicleTests.cpp
  game/AVibrationManagerTests.cpp
  game/AVisBalloonComponentTests.cpp
  game/AVisComponentTests.cpp
  game/AVisibleUnitTests.cpp
  game/AVisitorAllTypesTests.cpp
  game/AVisitorDataTests.cpp
  game/AVisitorInterfaceTests.cpp
  game/AVisRideComponentTests.cpp
  game/AVisSafariComponentTests.cpp
  game/AWallManagerTests.cpp
  game/BuildingFixture.cpp
  game/BuildingViewTests.cpp
  game/CameraFixture.h
  game/CameraTests.cpp
  game/CheatTests.cpp
  game/DefaultStateTests.cpp
  game/DinopediaTests.cpp
  game/FossilDialogTests.cpp
  game/FossilHuntDialogTests.cpp
  game/FrontEndStateTests.cpp
  game/GuiSystem.h
  game/HeadOfficeTests.cpp
  game/HudElementTests.cpp
  game/JeepPark.cpp
  game/JeepPark.h
  game/LayingStatesTests.cpp
  game/LoadSaveStateTests.cpp
  game/MiniGameHudTests.cpp
  game/MiniGamePark.cpp
  game/MiniGamesTests.cpp
  game/MiniRangerTests.cpp
  game/MovieStateTests.cpp
  game/NewGameTests.cpp
  game/OptionsDialogs.h
  game/OptionsDialogTests.cpp
  game/ParkDialogTests.cpp
  game/ParkGui.h
  game/ParkHudElementTests.cpp
  game/ParticleSystemTests.cpp
  game/PhotoAlbumTests.cpp
  game/PlacementStatesTests.cpp
  game/ResearchDialogTests.cpp
  game/SafariTests.cpp
  game/SaveFixture.h
  game/SpeciesPark.h
  game/StateFixture.h
  game/StringParsingTests.cpp
  game/TacMapTests.cpp
  game/TargetTests.cpp
  game/TerraformPresetTests.cpp
  game/TestAmbience.cpp
  game/TestMissionController.cpp
  game/TestParkEventSystem.cpp
  game/TestParkManager.cpp
  game/TestTreeManager.cpp
  game/TestWeatherManager.cpp
  game/TriggerEditorTests.cpp
  game/UnitClassesTests.cpp
  game/UnitFiles.h
  game/UnitItemTests.cpp
  game/VisibleUnitEffectsTests.cpp
  game/WallPark.cpp
  gui/GuiStandIns.h
  gui/PGUICoreTests.cpp
  gui/Player.h
  gui/TGUIClassesTests.cpp
  gui/TGUIFontTests.cpp
  gui/TGUIInterfaceTests.cpp
  gui/TestGui.h
  gui/TGUIPropertyTests.cpp
  input/TInputDeviceTests.cpp
  kernel/TDebugTests.cpp
  kernel/TEventTests.cpp
  kernel/TLocaleTests.cpp
  kernel/TMintermTests.cpp
  kernel/TObjectTests.cpp
  kernel/TSchedulerTests.cpp
  kernel/containers/TContainerTests.cpp
  kernel/containers/TPoolTests.cpp
  kernel/file/TFileLexerTests.cpp
  kernel/file/TFileTests.cpp
  kernel/file/TISOFileTests.cpp
  kernel/math/TBoundsTests.cpp
  kernel/math/TMathGeometryTests.cpp
  kernel/math/TMathTests.cpp
  kernel/math/TMatrix44Tests.cpp
  kernel/math/TQuaternionTests.cpp
  kernel/math/TRandomTests.cpp
  kernel/math/TVectorTests.cpp
  kernel/memory/TMemoryTests.cpp
  kernel/strings/TCStringPoolTests.cpp
  kernel/strings/TStringTests.cpp
  kernel/time/TTimerTests.cpp
  kernel/time/TTimeTests.cpp
  platform/PlatformTests.cpp
  ppropertyparser/PPropertyNameTests.cpp
  ppropertyparser/PPropertyReaderTests.cpp
  ppropertyparser/PPropertyValueTests.cpp
  ppropertyparser/PPropertyWriterTests.cpp
  render/FakeRenderer.h
  render/GameFiles.h
  render/ImageFileTests.cpp
  render/OriginalRender.h
  render/SceneFixtures.h
  render/ModelFixtures.h
  render/SkeletonFixtures.h
  render/ShaderAssemblerTests.cpp
  render/TDImpTests.cpp
  render/TKeyframeLibraryTests.cpp
  render/TLineShaderTests.cpp
  render/TMaterialLibraryTests.cpp
  render/TModelTests.cpp
  render/TRenderContextTests.cpp
  render/TRenderInterfaceTests.cpp
  render/TRenderResourceTests.cpp
  render/TResourceTests.cpp
  render/TSceneTests.cpp
  render/TSunTests.cpp
  terrain/IslandGenerationTests.cpp
  terrain/THeightFieldTests.cpp
  terrain/TTerrainDecalTests.cpp
  terrain/TTerrainInterfaceSceneTests.cpp
  terrain/TTerrainInterfaceTests.cpp
  terrain/TTerrainQuadTreeTests.cpp
  terrain/TTerrainSectionTests.cpp
)
if(JPOG_X86)
  target_sources(jpog_tests PRIVATE support/ImportOverride.h gui/PGUIRendererTests.cpp input/TInputDXInterfaceTests.cpp renderd3d/BlockResourceTests.cpp renderd3d/D3DRenderer.h
    renderd3d/FakeDevice.h renderd3d/TModelD3DTests.cpp renderd3d/TGrassShaderTests.cpp renderd3d/TOrderTableTests.cpp renderd3d/TRenderContextD3DTests.cpp
    renderd3d/TRenderD3DInterfaceTests.cpp renderd3d/TSkinShaderTests.cpp renderd3d/TSpriteShaderTests.cpp renderd3d/TSysShaderTests.cpp renderd3d/TTerrainShaderTests.cpp renderd3d/TTextureResourceHALTests.cpp)
  target_link_libraries(jpog_tests PRIVATE pguirenderer toshi_inputdx toshi_renderd3d toshi_skinshader toshi_spriteshader toshi_sysshader toshi_terrainshader)
else()
  target_sources(jpog_tests PRIVATE shell/GameDataTests.cpp shell/GameImportTests.cpp ../src/shell/DiscFiles.cpp ../src/shell/GameData.cpp
    ../src/shell/GameImport.cpp ../src/shell/InstallerPaths.cpp)
  target_link_libraries(jpog_tests PRIVATE mspack compoundfilereader)
endif()
target_include_directories(jpog_tests PRIVATE .)
target_link_libraries(jpog_tests PRIVATE jpog_test_support jpog_units jpog_game toshi_kernel toshi_application toshi_input toshi_render toshi_lineshader pguicore simjpterrain toshi_terrain toshi_gui ppropertyparser doctest)
target_compile_definitions(jpog_tests PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")
if(NOT JPOG_X86 AND NOT MSVC)
  # Helpers that only the x86 differential tests use are unused in portable builds.
  target_compile_options(jpog_tests PRIVATE -Wno-unused-function -Wno-unused-const-variable)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  # doctest includes <ciso646> on Clang, which libstdc++ 15 flags with a #warning in C++20.
  target_compile_options(jpog_tests PRIVATE "-Wno-#warnings")
endif()

# One CTest test for each file, so that they run in parallel. Each build has its own folder for temporary files.
set(test_temp ${CMAKE_CURRENT_BINARY_DIR}/temp)
file(MAKE_DIRECTORY ${test_temp})
get_target_property(test_sources jpog_tests SOURCES)
list(FILTER test_sources INCLUDE REGEX "Tests\\.cpp$")
foreach(source ${test_sources})
  string(REPLACE "/" "?" pattern ${source}) # "?" is any character: Windows has backslashes there
  add_test(NAME ${source} COMMAND jpog_tests "--source-file=*?${pattern}")
  # Leaks the original has on purpose (linux-asan); ignored by other builds.
  set_tests_properties(${source} PROPERTIES ENVIRONMENT
    "TMP=${test_temp};TEMP=${test_temp};TMPDIR=${test_temp};LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp")
  # The original kernel opens files for itself alone, so tests that read the same ones take turns.
  if(source MATCHES "TLocaleTests|TModelTests|TModelD3DTests|TKeyframeLibraryTests|TMaterialLibraryTests|TTerrainShaderTests")
    set_tests_properties(${source} PROPERTIES RESOURCE_LOCK game_data)
  endif()
endforeach()

# MSVC spends most of a test's compile time on these headers. The other compilers read every header, so
# they still find a missing #include. sccache can't keep files that use a precompiled header: CI compiles
# these again in every run, which takes less time than the ones that a usual change invalidates.
if(MSVC)
  foreach(program jpog_tests jpog_test_support)
    target_precompile_headers(${program} PRIVATE <algorithm> <array> <chrono> <cmath> <cstdint> <cstring>
      <filesystem> <fstream> <functional> <memory> <random> <string> <vector> <doctest/doctest.h>)
    set_target_properties(${program} PROPERTIES DISABLE_PRECOMPILE_HEADERS OFF CXX_COMPILER_LAUNCHER "")
  endforeach()
  set_source_files_properties(main.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON) # it has doctest itself
endif()

# The tests above replace these classes, so the real ones have programs of their own.
add_executable(sound_tests main.cpp game/FakeFmod.cpp game/FakeFmod.h game/SoundManagerTests.cpp
                           game/TestGameKernel.cpp game/TestGameKernel.h render/GameFiles.h)
add_executable(park_event_tests main.cpp game/TestParkManager.cpp game/MailTests.cpp game/ParkEventTests.cpp game/TestMissionController.cpp
                                game/TestAmbience.cpp game/TestTreeManager.cpp)
target_link_libraries(park_event_tests PRIVATE jpog_test_support)
target_compile_definitions(park_event_tests PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")
add_executable(mission_tests main.cpp game/TestParkManager.cpp game/MissionTests.cpp game/TestAmbience.cpp game/TestTreeManager.cpp)
target_link_libraries(mission_tests PRIVATE jpog_test_support toshi_lineshader)
target_compile_definitions(mission_tests PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")
add_executable(park_manager_tests main.cpp game/ParkManagerTests.cpp)
target_link_libraries(park_manager_tests PRIVATE jpog_test_support toshi_lineshader)
add_executable(weather_tests main.cpp game/TestParkManager.cpp game/BuildingFixture.cpp game/TestAmbience.cpp game/TestTreeManager.cpp
                             game/WallPark.cpp game/WeatherTests.cpp)
target_link_libraries(weather_tests PRIVATE jpog_test_support toshi_lineshader)
target_compile_definitions(weather_tests PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")
add_executable(tree_tests main.cpp game/TestParkManager.cpp game/BuildingFixture.cpp game/TestAmbience.cpp game/TestWeatherManager.cpp
                          game/TreeTests.cpp game/WallPark.cpp)
target_link_libraries(tree_tests PRIVATE jpog_test_support toshi_lineshader)
target_compile_definitions(tree_tests PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")
add_executable(ambience_tests main.cpp game/TestParkManager.cpp game/AmbienceTests.cpp game/BuildingFixture.cpp
                              game/EffectTests.cpp game/TestMissionController.cpp game/TestParkEventSystem.cpp game/TestTreeManager.cpp
                              game/TestWeatherManager.cpp game/WallPark.cpp)
target_link_libraries(ambience_tests PRIVATE jpog_test_support toshi_lineshader)
target_compile_definitions(ambience_tests PRIVATE JPOG_ORIGINAL_DIR="${JPOG_ORIGINAL_DIR}")
add_test(NAME game/SoundManagerTests.cpp COMMAND sound_tests)
add_test(NAME game/MissionTests.cpp COMMAND mission_tests)
add_test(NAME game/ParkManagerTests.cpp COMMAND park_manager_tests)
add_test(NAME game/WeatherTests.cpp COMMAND weather_tests)
add_test(NAME game/TreeTests.cpp COMMAND tree_tests)
add_test(NAME game/AmbienceTests.cpp COMMAND ambience_tests)
add_test(NAME game/ParkEventTests.cpp COMMAND park_event_tests "--source-file=*ParkEventTests.cpp")
add_test(NAME game/MailTests.cpp COMMAND park_event_tests "--source-file=*MailTests.cpp")
foreach(program sound_tests park_event_tests mission_tests park_manager_tests weather_tests tree_tests ambience_tests)
  target_include_directories(${program} PRIVATE .)
  target_link_libraries(${program} PRIVATE jpog_game doctest)
endforeach()
set_tests_properties(game/SoundManagerTests.cpp game/MissionTests.cpp game/ParkManagerTests.cpp game/WeatherTests.cpp game/TreeTests.cpp
                     game/AmbienceTests.cpp game/MailTests.cpp game/ParkEventTests.cpp PROPERTIES ENVIRONMENT
  "TMP=${test_temp};TEMP=${test_temp};TMPDIR=${test_temp};LSAN_OPTIONS=suppressions=${CMAKE_CURRENT_SOURCE_DIR}/lsan.supp")
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  foreach(program jpog_test_support sound_tests park_event_tests mission_tests park_manager_tests weather_tests tree_tests ambience_tests)
    target_compile_options(${program} PRIVATE "-Wno-#warnings")
  endforeach()
endif()

if(WIN32)
  add_executable(crash_tests game/CrashTests.cpp)
  target_include_directories(crash_tests PRIVATE .)
  target_link_libraries(crash_tests PRIVATE jpog_crash doctest)
  # It checks the names and lines in the reports, and CI builds everything else without them.
  set_target_properties(crash_tests PROPERTIES MSVC_DEBUG_INFORMATION_FORMAT Embedded)
  target_link_options(crash_tests PRIVATE /DEBUG)
  add_test(NAME game/CrashTests.cpp COMMAND crash_tests)
  set_tests_properties(game/CrashTests.cpp PROPERTIES ENVIRONMENT "TMP=${test_temp};TEMP=${test_temp}")
endif()

# Every dialog of the game, with the original TGuiInterface.dll and PGUICore.dll and with ours.
if(JPOG_X86)
  add_executable(gui_comparison gui/GuiComparison.cpp gui/GuiStandIns.h gui/Player.h gui/WidgetScenarios.cpp
                                gui/WidgetScenarios.h ../src/game/Memory.cpp)
  target_link_libraries(gui_comparison PRIVATE jpog_common original::TKernelInterface original::TGuiInterface
                                               original::TInputInterface original::PPropertyParser
                                               original::PGUICore)
  target_include_directories(gui_comparison PRIVATE .)
  target_compile_definitions(gui_comparison PRIVATE JPOG_IMPORT_ENGINE_DATA JPOG_IMPORT_PPROPERTYPARSER_DATA)
  if(EXISTS "${JPOG_ORIGINAL_DIR}/TGuiInterface.dll")
    add_test(NAME gui/GuiComparison COMMAND ${CMAKE_COMMAND}
      "-DPROGRAM=$<TARGET_FILE:gui_comparison>" "-DGAME=${JPOG_ORIGINAL_DIR}"
      "-DOUR_DLLS=$<TARGET_FILE_DIR:toshi_kernel_dll>;$<TARGET_FILE_DIR:toshi_input_dll>;$<TARGET_FILE_DIR:ppropertyparser_dll>"
      "-DOUR_GUI=$<TARGET_FILE_DIR:toshi_gui_dll>" "-DOUR_WIDGETS=$<TARGET_FILE_DIR:pguicore_dll>"
      "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/gui_comparison"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/gui/GuiComparison.cmake")
    set_tests_properties(gui/GuiComparison PROPERTIES RESOURCE_LOCK game_data)
  endif()
endif()

# New islands and the terrain, with the original SimJPTerrain.dll and with ours.
if(JPOG_X86)
  add_executable(terrain_comparison terrain/DrawingScenarios.cpp terrain/DrawingScenarios.h
                                    terrain/FakeTerrainRenderer.h terrain/IslandScenarios.cpp
                                    terrain/IslandScenarios.h terrain/Numbers.h terrain/TerrainComparison.cpp
                                    terrain/TerrainLog.h terrain/TerrainScenarios.cpp terrain/TerrainScenarios.h
                                    ../src/game/Memory.cpp ../src/toshi/render/TSpriteShader.cpp
                                    ../src/toshi/render/TSysMesh.cpp)
  target_link_libraries(terrain_comparison PRIVATE jpog_common original::TKernelInterface original::TRenderInterface
                                                   original::TTerrainInterface original::SimJPTerrain doctest)
  target_include_directories(terrain_comparison PRIVATE .)
  target_compile_definitions(terrain_comparison PRIVATE JPOG_IMPORT_ENGINE_DATA)
  if(EXISTS "${JPOG_ORIGINAL_DIR}/SimJPTerrain.dll")
    add_test(NAME terrain/TerrainComparison COMMAND ${CMAKE_COMMAND}
      "-DPROGRAM=$<TARGET_FILE:terrain_comparison>" "-DGAME=${JPOG_ORIGINAL_DIR}"
      "-DOUR_TERRAIN=$<TARGET_FILE_DIR:simjpterrain_dll>;$<TARGET_FILE_DIR:toshi_terrain_dll>" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/terrain_comparison"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/terrain/TerrainComparison.cmake")
  endif()
endif()

# Plays the real game by itself. It needs the game and some minutes, so it is no CTest test: tools/play_game.py.
if(JPOG_X86)
  add_executable(play_game WIN32 play/PlayGame.cpp play/PlayFeatures.cpp play/PlayGame.h)
  target_include_directories(play_game PRIVATE .)
  target_link_libraries(play_game PRIVATE jpog_program delayimp)
  # Loaded late: it wants the address where the preset x86-asan has its own memory, and only moves if that is taken.
  target_link_options(play_game PRIVATE /DELAYLOAD:binkw32.dll)
endif()
