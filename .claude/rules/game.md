---
paths:
  - "src/game/**"
  - "src/toshi/{render,renderd3d,gui,terrain}/**"
  - "src/pgui{core,renderer}/**"
  - "tests/game/**"
  - "cmake/OriginalModules.cmake"
  - "tools/make_import_lib.py"
---
# jpog.exe on the original engine (x86)

- `src/game/` (**jpog.exe**): WinMain, `AApplication` with the original task tree,
  `ARootTask` (also loads and deletes the game around a park), `AMaterialLibraryFiles` (which `.tml` to load),
  `AOptions` with `AOptionLogic` (in `jpog_game`; test with `tests/game/SwitchShaders.h`)
  (`Options.ini`, display mode), `CrashHandler`.
- **`jpog_game`** (`game_sources` in `src/game/CMakeLists.txt`): the portable part of SimJP.exe's code (#51), a static library
  that the tests link and `tools/coverage.py` counts; jpog.exe compiles the same files. Every function in it must do all
  that the original does; skeletons stay in jpog.exe only. So far collision: `APrim*` (shapes and their tests against each
  other and rays), `AGeom` (a shape with a place and a name), `AGeomResults`. Leaf classes (#116): models, animation
  data, timers, accessors, `AParser`, tables about dinosaurs and visitors. Then `ASaveData` (saved games and
  missions), `AParam(s)` (arguments of the units' scripts), `ASteer*` (movement), `AUnitProxy`, `APerception` and the
  drives (`ADrive*`: what a dinosaur or a visitor wants most, #116), `ANeuralNet` (what units learn with), `ATreeDistribution` (where trees grow), `AOptions`,
  `AUnitFactory` (the types of units, from `Data/Units`), `AGeomTemplate` (their collision shapes),
  `AUnit`, `AUnitManager`, `AUnitHash` (units near a place), `AUnitOrders`, `AFSM*` (their state machines; test with `tests/game/TestUnit.h`), `AUnitBehaviour` (runs them), `AUnitNNPerception` (what
  units see in others), `AVisibleUnit` (with a model; test with `tests/game/TestVisibleUnit.h`), `AActiveUnit*` (dinosaurs and people: what their state machines call, one file for each subject), `AUnitDinosaur` (needs, orders and what dialogs show have their own files; test with `tests/game/TestDinosaur.h`), `ADinoPerception` (what it has seen), `AUnitTerritory`, `ADinoBehaviourLOD` (dinosaurs far away), `AUnitIcons`, `AFlock*` (herds), `ADinoInfo`/`ADinoList` (the species and their DNA; test with `tests/game/SpeciesPark.h`), `ADNAManager` (fossils, market, sequencing), `AFossilHunt*` (where they are dug up), `AResearch*` and `AAward*` (requirements and effects), `APlayerInfo` (money), `AParkStatistics`, `AParkInfo` (visitors and the rating), `AHeadOfficePerformanceData`, `ACorporateInfo`, `ADiseaseManager`, `AUnitComponent` (a part of a unit), `ACommonBuildingData`, `AVisData`, `AKinematicsObstruction*`, `AConstants` (`Constant.ini`), `ALocale`, animations by name (`AAnimationState`), `ALocator` (places on a model), `AModelRepos`,
  `AVisitorAllTypes`, `AVisitorInterface*` (a visitor; states and drives have their own files; test with `VisitorPark` in `tests/game/TestVisitors.h`), `AVisitorBehaviour` (where to go at a junction), `AVisComponent` (what a building offers), `ABuildingAnimation` and its classes (doors, lifts and models on buildings; the model's animations are "bld_..."), `AUnitBuilding` (creation and the inside have their own files; test with `tests/game/BuildingFixture.h`), `ABuildingExit`, `AInterior*` (paths in buildings), `ABuildingSteer` (moves along them), `ACommonBuildingComponent`, `AVis*Component` (what visitors use; `AVisRideComponent` has the queue and the ride, `AVisSafariComponent` its car and `AVisBalloonComponent` its balloon, whose waypoints `ABalloonWaypointState` places), `AEnclosureAnalyser` (what they see of the dinosaurs around), `AParkEntranceComponent` and `AHelipadEntranceComponent` (visitors come by helicopter), `ABuildingAnimationSystem`, `ARoadNetwork`, `ARoadPoint` and `ARoadAddonType` (roads and what stands there; test with `tests/game/RoadPark.h`), `ARoadPath` and `ABlockPath` (ways along roads, and for new ones), `ATrigger*` and the other triggers of missions (`AAreaTrigger`, `AMusterTrigger`), `A*ServiceTarget` (what the staff has to do), `AUnitStaff`, `AStaffController`, `AActualStaffController` (the staff of a building) and `A*ControllerList` (all cleaners, rangers or vets and their targets), `ARoadPairInteraction`, `ARoadAddonInteraction` (visitors rest on benches), `ATerrainAnalyserComponent` (the landscape in photos), `ALoadTimeProfiler`, `AEQualities`/`AHQualities` (what visitors see of dinosaurs), `AToshiAnimationSystem` (animates, moves and attaches the models), `AAnimatableObject` (a unit's model with its
  animations; test it with `tests/game/AnimationFixture.h`), `ASteerKinematics*` (moves a unit; `Ground.h` is the terrain's height), `ALODRoadSteer` (along roads), `ASteerManager` (finds ways over land: a map of cells of 4x4), `ACreatureSteer` (dinosaurs and people on those ways), `ASafariSteer` and `AUnitVehicle` (a safari's car; test with `tests/game/JeepPark.h`), `AAirSteer` and `AHelicopterSteer` (forces in the air; its states have their own file) with `ABalloonSteer`, `AUnitHelicopter` and `AUnitHelicopterCommon` (fuel, passengers, sounds, tasks; test with `tests/game/Airfield.h`),
  `ACamera` and its subclasses (over the park, following a unit, free, the map's; test with `CameraPark` in `CameraTests.cpp` or `CameraFixture.h`), `ACameraMove` (how missions move the camera; the curves are in `AHermiteTransition.cpp`) and `AScriptMoveManager`, `ACameraManager` and `ATarget` (what the player points at; `TargetTests.cpp`), `AUnitSelection` (the selected unit), `ATerrainSelection` (the cursor on the ground, levelling, previews of new terrain; its meshes are `FakeSysMesh`es in tests),
  `AWallManager` (fences; building, whole fences, saving and drawing have their own files; `WallNodes` keeps the parts,
  `WallRenderCache` what is drawn; test with `tests/game/WallPark.h`) and `APrimWallManagerPlugin` (their collision shape),
  `ASafariNetwork` (a safari's way), its `ASafariPoint`s, `ASafariPath` (finds the way) and `ASafariNetworkManager` (all of them, and the gates; test with `SafariPark` in `SafariTests.cpp`, original parks with `tests/game/OriginalIsland.h`),
  `AParkTime` (the park's calendar; test saving with `tests/game/SaveFixture.h`). Expected values are worked
  out by hand from the disassembly, as SimJP.exe can't run in tests; `Data/Missions/Islands/*.sav` are text saves written
  by the original: their `[Class]` block has the version of every class, and
  their objects show what the original calculated (`ADriveTests.cpp` compares 451 dinosaurs). For each class that they
  contain, add a `CheckOriginalSaves` test (`tests/game/OriginalSaves.h`; its `firstLine` finds a part such as "Steer" by its type): what we load and save again must be the same text. Helpers that the original doesn't have go in
  namespace `jpog` or an anonymous one, or the coverage check fails.
- What `jpog_game` needs of unfinished code is declared in `GameKernel.h` (the kernel), `ParkState.h` (the park and the root
  task) and `UnitLink.h` (the animation system, units' links to unfinished classes), and defined by jpog.exe (`GameLink.cpp` with the root task's `AGameController`, `AApplication.cpp`, `StateLink.cpp`) and by the tests (`tests/game/Test*.cpp`).
- Large classes land in parts: the header declares the whole class, and `Unfinished.cpp` (jpog.exe and the tests only, so it never
  counts) has a loud stub for each function that finished code calls but that is not written yet. Delete the stub with the real function.
  `UnfinishedInternal.cpp` has what SimJP.exe doesn't export. `AParticleSystem` keeps a fixed number of each effect (`AParticles`); `MakeParticles`
  makes them. `AAnimParticleLibrary` has the settings of particle effects; the vehicle's tests keep
  the particles it creates (`tests/game/TestParticles.h`). `ParticlePark.h` is a park with the real particle system. `ABuildingParticles` plays the effects on buildings (`Data/Particle/buildpar.txt`).
  The tests replace the park's managers with ones that remember what was asked (`tests/game/TestParkManagers.h`, `TestVisitors.h`).
- **`src/game/units/`** (`jpog_units`): the unit classes of `Units.dll` (dinosaurs, fences, staff, tornado...), found by the name
  in a unit's file. jpog.exe compiles them in, as the original DLL imports SimJP.exe. What Units.dll doesn't export is in
  namespace `jpog`. Test with `UnitItemTests.cpp` (made-up files) and `tests/game/OriginalUnits.h` (the game's files).
- **`ARenderer`** (`ARendererPark.cpp` draws the park) is in `jpog_game`; `RenderLink.h` has what it needs of the program. Its tests have no
  park, as the terrain can't be constructed there. A park starts in jpog.exe (transfer control to an `ADefaultState`) and is
  drawn, but nothing in the menu does that yet.
- `tests/game/TestTerrain.h`: a flat terrain for tests of what stands on it. It has no vtable (#66), so nothing virtual works, and
  the sanitizers of GCC and Clang skip those tests (`JPOG_TEST_TERRAIN`); MSVC's address sanitizer runs them.
- **States:** `ARootStateController` runs a stack of `ARootState`s (test with `tests/game/StateFixture.h`; what they need of the GUI is in `StateLink.h`), those of the park being `AGameState`s, and `AScrollingState`s if the player can move the camera. The last one is current:
  `AFrontEndSplashState` (licences, logo, intro, title) → `AFrontEndMainMenuState`. `ACreditsState` shows the slides of `Credits.ini`. Each names the
  picture behind the GUI in its `AGUIGameHUD` (also the hints, the parts of the HUD and its buttons); `AGUISystem::OnScreenPaint` draws it, then the movie.
- **Dialogs:** an `AGameDialog` is a dialog of the `.gui` files with `ADialogField`s: widgets that show a value of the game by the name in
  its `AAccessorCollection`, and that let the player change it. `AModalDialogState` shows one (test with `AGameDialogTests.cpp`), `AMessagePopupState` a question with buttons
  (`AMessagePopup`, `AEndGamePopupState`; test with `tests/game/PopupGui.h`). `AUnitDialog` and `AUnitBuildingDialog` show a unit's values.
  `AFrontEndOptionsState` shows the options (`AWindows*Dialog`: sound, video, screen size, keys; test with `tests/game/OptionsDialogs.h`). A table or list of
  `src/pguicore/` shows nothing new until `RefreshItemList`. A dialog's `Create` runs only once. `AParkManagerDialogState` goes through the park manager's dialogs.
- **Dinopedia:** `ADinopediaState` shows an `ADinopediaDialog`, one state for each page that the player came through: menus, texts with
  pages, points, popularity and the species of `Data/GUI/Dinoped.ini` (test with `DinopediaPark` in `DinopediaTests.cpp`). `PushButtonListener.h` connects buttons.
- **Head office:** `AHeadOfficeDialogState` shows its dialogs (report, objectives) and the messages that fill the screen (`AHeadOfficeGameEventDialog`; finished code
  asks for one with `jpog::FadeInHeadOfficeEvent`, which the tests replace). `ADissolveState` makes the screen black between two states. Test with `HeadOfficeTests.cpp`.
- **Hatchery and security:** `AHatcheryComponent` (eggs and the species' population), `ASecurityCameraComponent` and `ATurretComponent`, whose model is a unit of its own at the building.
  The states in which the player looks through them are not written yet (`CreateSecurityCameraState` and `CreateTurretControlState` in `StateLink.h`). Test with `tests/game/SecurityPark.h`.
- **Messages:** `AParkEventSystem` keeps `AParkEvent`s (about a unit, a place) in a folder for each sender, as `Data/GUI/Events.ini` describes them. Finished code only gives their
  numbers. `park_event_tests` tests the real one; for the other tests `TestParkEventSystem.cpp` writes the numbers into `g_aEvents`.
  `AParkEventHudElement` shows the senders in the HUD, `AMailReadingState` the messages (`MailTests.cpp`, in the same program).
- **Photos:** `APhotoAlbum` (photos have numbers from 1; objectives of missions, the prize of a quarter) and `APhotoAnalyser`, whose `ADinoAnalyserComponent` gives the
  points; the components for terrain, trees and wildlife aren't asked for a score. Settings: `Data/PhtScore.ini`. Nothing takes a photo or creates the park's album in jpog.exe yet.
- **Missions:** `AMissionController` has the list of missions, the current one and its objectives. `AMissionParser` reads a script (`Data/Missions/*.mis`) into an `AMissionFSM`
  (states, actions, transitions) and an `AMission` runs it; the functions that scripts call are in `AMissionFunctions.cpp` (the table) and `AMission{World,Dinosaurs,Park,Units,Areas,Photos,Messages}.cpp`.
  Script numbers of objectives and timers start at 1. `mission_tests` (`MissionTests.cpp`) has the real controller, the other tests `TestMissionController.cpp`.
  `AMiniGameController` keeps the settings of the small games. Their common state is `AMiniGameState` (`.cpp`, `*Weapons`, `*Targets`, `*Paint`; `AMiniGameStateTests.cpp`), with `AScopeCamera` to aim;
  the games are `AMiniSafariState`, `AMiniBalloonState`, `AMiniHuntingState` (unfinished in the original) and `AMiniRgrAttackState` (the ranger's helicopter; input, targets and camera have their own files). Test with `GamePark` in `MiniGamePark.h`.
  They also have the views from buildings: `ASecurityCameraState`, `ATurretControlState` and `ABuildingCamState` (`BuildingViewTests.cpp`).
- **Cheats, movies, editors:** `ACheatActivator` (codes and effects; jpog.exe doesn't create it yet), `AMoviePlayingState` (on `jpog::GetMoviePlayer`) and `ATriggerPlaceState`, the developers' editor for triggers.
- **Park:** `AParkManager` owns the managers (`AParkManagerTask.cpp`: creation, the HUD, updates; `*Terrain`, `*Saving`, `*Debug`; accessors in `AParkManager.cpp`). `park_manager_tests`
  (`ParkManagerTests.cpp`) has the real task without a terrain and HUD; all other programs have `TestParkManager.cpp`. `TestTerrainCreation.cpp` replaces what is next to the terrain's constructor until #66 is done.
  HUD elements with the name of a dialog: `AMoneyHudElement`, `AParkStatsHudElement`, `AUnitLabelHudElement`, `AUnitStatsHudElement` (`ParkHudElementTests.cpp`; `FollowedUnit.h` is whom the last two show).
- **Default state:** `ADefaultState` (selecting units, the HUD, cheat codes through `jpog::ProcessCheatCodeInput`) and `APointerController`, which aims the `ATarget` at the mouse (`DefaultStateTests.cpp`).
- **Map:** `ATacMapState` paints the ground (`APPMHandler` pictures, read by `CreateTextures`, which `ARootTask` calls), buildings and fences once into 16-bit pixels, and five times a second what moves on a copy. `AWeatherForecastPopup` shows three kinds of weather (`TacMapTests.cpp`).
- **Ambience:** `AEnvironmentManager` and `AAmbientSoundManager` are real in `ambience_tests` (`AmbienceTests.cpp`; `EffectTests.cpp` has the effects that need a terrain); all other programs have `TestAmbience.cpp`.
  The effects that fly or run come from `ASwarmParticles`. `AParticleSystem` starts with one effect of each kind; its table of numbers, which has no fish or rats, only counts if the detail changes when it is created.
- **Trees:** `ATreeManager` (`.cpp`, `*Animation`, `*Regions`, `*Render`, `TreeHelpers.h`) makes a section's trees again from `ATreeDistribution` and the density when it comes into view.
  `tree_tests` (`TreeTests.cpp`) has the real one; all other programs have `TestTreeManager.cpp`, which only remembers what was asked for.
- **Weather:** `AWeatherManager` (`.cpp`, `*Kinds`, `*Light`, `*Lightning`) reads `Data/Weather.ini` (`WeatherValues`), and has an `ASky` and a `RainEffect`. It reaches the shaders through `WeatherLink.h`.
  `weather_tests` (`WeatherTests.cpp`) has the real one, as have `park_event_tests` and `mission_tests`; `jpog_tests` has `TestWeatherManager.cpp`, which only is what the tests set.
- **Dialogs about the park:** `AStructureSummaryDialog` (buildings), `AEntertainmentSummaryDialog` (where visitors watch dinosaurs), `AParkFinanceDialog`, `AParkGuestbookDialog` and `AParkSafetyDialog`. Test with `ParkGui<Park>` (`tests/game/ParkGui.h`: the GUI system in any park), as in `ParkDialogTests.cpp`.
- **Fossils:** `ADNAInventoryDialog` (sell, get the DNA) and `AFossilMarketDialog` (buy) share `DNAItemPanel.h`; `ADinoSummaryDialog` lists the park's species. Test with
  `tests/game/SpeciesGui.h` (four species and the GUI system), as in `FossilDialogTests.cpp`. `AResearchDialog` and `ADNAModificationDialog` (genes; nothing opens it) are in `ResearchDialogTests.cpp`,
  `AFossilHuntDialog` with its maps (`AFossilHuntWorldMap`, `AFossilHuntGroundMap`) in `FossilHuntDialogTests.cpp`.
- **States with the camera:** `AFollowState` (a unit), `ADriveVehicleState` (the player steers it), `ADemoState` (tutorials), `ASelectState` (a unit is selected) `AUnitInfoState` (its dialog) and `AScriptMoveState` (a mission moves the camera; `CameraMovePlayer` plays recorded moves). Test with
  `tests/game/ScrollingFixture.h`, whose cameras write down how they are moved.
- **States that change the park:** `ABuildPlacementState` places a building; `AWallAddonPlacementState`, `AGatePlacementState`, `ARoadAddonPlacementState`, `AArtifactPlacementState` (lures) and `AFloraPlacementState` are like it. `APathLayingState`,
  `AWallLayingState` and `ASafariLayingState` lay roads, fences and safaris' ways, `ATerraformPreset` shapes the ground, `ADemolishState` removes things (`WallSearch` finds the fence), `ADinoMoveState` carries a dinosaur to another place. Test with `tests/game/PlacementPark.h` (128x128) or `RoadStatePark.h`.
- **GUI system:** `AGUISystem` owns the screen, the menus, the dialogs on it and the HUD: a list of `AHudElement`s (`AWidgetHudElement` with a
  widget, `APopupHudElement` for some seconds, `AToolbarHudElement`, small ones in `HudElementTests.cpp`, `AGraphHudElement`, `AMinimap`, `AFloatHudElement` for texts that float over the park). Test with `tests/game/GuiSystem.h`, which has small dialogs in
  place of the game's; menus need texts there, as those with the same text are one menu.
  `JPOG_DECLARE_GAME_CLASS` (`DeclareClass.h`) declares what a class with a `TClass` needs, `JPOG_DECLARE_GAME_WIDGET` (`DeclareWidget.h`) what
  a widget needs. `WidgetText.h` sets texts. `AGUIRenderObject` shows a scene of its own in a dialog, `AGUIRenderModel` a unit's model.
- **Menus:** `AMenuState` shows one (`AStartMenuState`, `AUnitOrdersState`, `AGameMenuState`: what the player can build, with an `ABuildPreviewPopup`). `AGUIMenu` loads the `*Menu.ini` files into `AGUIMenuItem`s (test with `AGUIMenuTests.cpp`); `AGUIInputContext` gives the screen's buttons and a pop-up menu
  the commands of the current state.
- **Video and sound:** `ABINKMoviePlayer` (binkw32, test with the stand-in in its test file; `MovieSound.cpp` has its DirectSound device; initialise it before a movie starts and stop the movie before shutting it down), `ASoundManager` with its `ASample`s (tested by `sound_tests` with
  `tests/game/FakeFmod.h`; the other tests replace it: `TestSoundManager.h`) and `AMusicManager` (fmod; in `jpog_game`, test with `tests/game/TestFmod.h`), declared in `BinkApi.h` and `FmodApi.h`. FMOD starts with the original's
  flags, so sounds and music are **silent while the window is not in front**; movies are not.
- Without input the main menu shows about 2 min 45 s after the start (the intro is 2.5 min).
- **Input:** `AInputHandler` (mouse, keyboard and one controller, which `AVibrationManager` shakes, test with `tests/game/TestVibrations.h`; not tried with a real controller yet, #82; `AInputMap` has the keys of `controls.ini` and `AGUICommands` the commands they give) →
  `AGUISystem::NotifyInputEvent` → the current state's `ProcessInput`, then the screen. The devices
  work only while the window is in front. To test, throw events into
  `TInputInterface::GetInputEventEmitter()` in a temporary build: the mouse sends relative
  movements, and the pointer doubles those over 6. The keyboard sends its virtual stick on every
  update, also at rest.
- Of the main menu's buttons only Quit does something, without asking first.
- `src/toshi/render/` (`toshi_render`): all of TRenderInterface.dll (#88): resources, material and keyframe
  libraries, `TRenderContext`, `TRenderInterface`, the scene graph (`TScene`, `TSceneObject.h`), models and
  animation (`TModel`, `TSkeleton`, `TGFXFileObject`), and the import of the studio's model files (`TDImp`,
  `TDBase`; unused by the game).
- `src/toshi/lineshader/`: TLineShaderD3D.dll (#93), portable. The shader DLLs are in `Shaders/D3D/`
  (`FOLDER` in `jpog_drop_in_dll`); `Setup/Shaders/` has other builds with asserts, not the reference.
- `src/toshi/sysshader/`: TSysShaderD3D.dll (#93), x86 only. Write GPU programs as text: the portable
  `src/toshi/render/ShaderAssembler` turns them into the tokens of Direct3D 8 (vs/ps 1.x), and the tests compare
  those with the original's. `tests/renderd3d/ShaderFixtures.h` compares a shader DLL's use with the original's,
  and counts the calls too: two empty logs are equal.
- `src/toshi/spriteshader/`: TSpriteShaderD3D.dll (#93), x86 only. Its base, `src/toshi/render/TSpriteShader`, is
  portable: it collects triangles and lines into meshes. `src/toshi/renderd3d/ShaderHelpers.h` is what the shader
  DLLs share. The shader ignores alpha, depth and clip states, and `RenderString`, as the original does.
- `src/toshi/skinshader/`: TSkinShaderD3D.dll (#93), x86 only, draws the models. A vertex shader moves the vertices
  with their bones ("high-end"), or the processor does. The menu has no models: only the tests exercise it so far.
- `src/toshi/terrainshader/`: TTerrainShaderD3D.dll (#93), x86 only: terrain, sky, water and grass. `TTerrainShaderHAL`
  is split over `Terrain{Setup,Sky,Water,Texture}.cpp`; "high-end" uses pixel shaders and volume textures. The menu
  shows none of it: only the tests exercise it so far.
- `src/toshi/renderd3d/`: all of TRenderD3DInterface.dll (#94), x86 only. `Direct3D8.h` declares Direct3D 8
  ourselves (the SDK has no d3d8.h) and `d3d8.dll` is loaded at run time. Tests compare the calls logged by
  `tests/renderd3d/FakeDevice.h`; call our virtuals non-virtually there, the fake renderer has its own vtable.
  `TRenderD3DInterfaceTests.cpp` runs whole renderers instead, the original's too. Pictures (DDS, TGA) are read
  by the portable `src/toshi/render/ImageFile`, which replaces D3DX: its mipmaps equal D3DX's byte for byte,
  except those of compressed files without any, which stay uncompressed. `LoadAndAssembleShader` (unused) is
  the only function that does nothing.
- `src/toshi/gui/`: TGuiInterface.dll (#108), portable: `TGUIInterface` reads and writes the `.gui` files (blocks,
  styles, dialogs). `gui_comparison` (`tests/gui/GuiComparison.cpp`) runs all of the game's dialogs with the original DLLs
  and with ours and compares the logs; extend it (`WidgetScenarios.cpp`) when a GUI class changes. Copies of dialogs lose their state slaves, as
  in the original. In a static library nothing may only be found by its class name: the linker drops such files.
- `src/pguirenderer/`: PGUIRenderer.dll (#106), portable: draws the GUI with the sprite shader.
- `src/pguicore/`: PGUICore.dll (#111), portable: the widgets, layout managers and menus of the game's dialogs. The
  `PGUI_*` macros in `PGUIClass.h` and `PGUIClassDefinition.h` declare and define what every widget class has.
- `src/simjpterrain/`: SimJPTerrain.dll (#113). The island generator and what stands on the ground (`TerrainCells.cpp`), the height field and `TerrainSafety.cpp` are portable. The rest of the terrain (`ASimJPTerrain.cpp`,
  `ASimJPPrevTerrain*`) is only in the x86 build, on the original TTerrainInterface.dll.
  Bugs that change what the player sees are kept, with a comment. `terrain/TerrainComparison` runs everything with the original DLL and ours.
- `src/toshi/terrain/` (lib `toshi_terrain`, #66): height field, sections, decals, quad tree and interface, portable.
  Construction and drawing are missing, so jpog.exe still uses the original DLL. Turn floats into integers with
  `Truncation.h`: a plain cast differs on ARM for values out of range.
- **Hybrid launch:** `jpog.exe` links the engine DLLs via import libs generated from `symbols/`
  (`tools/make_import_lib.py`, `cmake/OriginalModules.cmake`, `jpog_original_module(Name)`).
  Configuring copies `original_game/` to `game_run/` if that is missing; each build installs
  `jpog.exe` there, and it must run there. Crashes write `game_run/jpog_crash.log`.
- L2 (the main menu) is reached, on **our** kernel, PPropertyParser, TApplication, TInputInterface,
  TInputDXInterface, TRenderInterface, TRenderD3DInterface, shader, TGuiInterface, PGUIRenderer, PGUICore and
  SimJPTerrain DLLs.
- The original can't delete its renderer (#20), so the game crashes on exit with
  `JPOG_REPLACE_TRENDERD3DINTERFACE=OFF`; ours can.
- No hook DLL yet (deferred, #2).
