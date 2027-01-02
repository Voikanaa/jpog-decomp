# Bugs and flaws of the original game

Our code keeps the behaviour of the original, bugs included. This list is the base for fixes that the player can switch on
later ([#179](https://github.com/Voikanaa/jpog-decomp/issues/179)). Each flaw has an ID that never changes. "Differs" marks
those where our code can't follow the original, as it would crash or be undefined behaviour.

The comments in the code have the same IDs (``grep -rn 'Quirk `' src``). `tools/check_repo.py` compares them with this list.

## Front end

| ID | Where | Flaw |
|---|---|---|
| `demo-short-time` | `AFrontEndDemoState::ShowNextImage` | The shorter time of the later pictures stays for the first two pictures of the next demo |
| `splash-shared-times` | `AFrontEndSplashState` | The times of the licences and the title never start again, so a later splash state goes back to the menu at once |
| `menu-idle-stick` | `AFrontEndMainMenuState::ProcessInput` | A stick only counts as input when it is pushed right or down; the keyboard's virtual stick always counts, so the menu never becomes idle with a keyboard |
| `menu-idle-deleted` | `AFrontEndMainMenuState::OnUpdate` | Uses the state after it was deleted. Differs: returns first |
| `menu-null-widget` | `AFrontEndMainMenuState::IsMenuButton` | Doesn't expect that the pointer or the focus leaves all widgets. Differs: checks it |
| `menu-version-hidden` | `AFrontEndMainMenuState::ShowVersion` | The version is made, placed and hidden |
| `menu-site-b-particles` | `AFrontEndMainMenuState::OnSiteBAction` | A new game on Site B doesn't create the models of the particles, unlike other new games |
| `scenario-no-first` | `AFrontEndScenarioState::FillList` | Only the list of the missions has a first item; when all exercises are complete, the list box selects one later |
| `scenario-rescue-label` | `AFrontEndScenarioState::OnInsertion` | Asks for safaris twice instead of rescues, so the label is wrong for a rescue mission that is selected at first |
| `scenario-empty-list` | `AFrontEndScenarioState::GetSelectedMission` | Crashes when the list is empty. Differs: no mission |
| `scenario-destructor` | `AFrontEndScenarioState` destructor | Crashes if the state was never in the stack. Differs: checks it |

## Saved games

| ID | Where | Flaw |
|---|---|---|
| `save-overwrite-first` | `ALoadSaveStateWin::OnUpdate` | Deletes the old file before the new one is saved, so a failure loses the game |
| `save-silent-failure` | `ALoadSaveStateWin::SaveGame` | The player isn't told when a game can't be saved |
| `load-stuck` | `ALoadSaveStateWin::OnUpdate` | When a game can't be loaded in the main menu, the message "loading" stays forever |
| `load-cancel-delete` | `ALoadSaveStateWin::ProcessCommand` | The key that cancels works for the question whether to overwrite a game, but not whether to delete it |
| `load-nameless` | `ALoadSaveStateWin::UpdateHeaderInfo` | A file that can't be opened is in the list without a name |
| `load-site-b-money` | `ALoadSaveStateWin::UpdateHeaderInfo` | The money of a game on Site B is shown as 0 |
| `load-count` | `ALoadSaveStateWin::RefreshGameList` | The number of files starts undefined. Differs: starts at 0 |
| `save-midnight` | `ALoadSaveState::CreateSaveName` | Midnight is hour 0 on a clock of 12 hours |
| `save-progress-dead` | `ALoadSaveState::UpdateProgress` | Nothing sets the size of the saved game, so the progress bar never moves |
| `save-progress-shared` | `ALoadSaveState::s_pProgress` | The bar of the first popup is used for all later ones |
| `save-destructor` | `ALoadSaveState` destructor | Crashes without a dialog. Differs: checks it |
| `height-file-undefined` | `THeightField::Serialise` | The third number of a `.s00` file is never set, so it has what was in memory. Differs: 0, or what the loaded file had |
| `load-label-order` | `ALoadSaveStateWin` destructor | Asks for the label of the money before it clears that of the year. Differs: has both already |
| `save-wide-strings` | `ASaveData::GetValue` | Wide strings of text files come back empty, as the reader takes them for plain ones |
| `save-artifact-type` | `ADeployArtifactServiceTarget::Serialise` | Doesn't save the artifact's type |
| `camera-move-length` | `ACameraMove` | Saves the length instead of loading it |

## Root task and options

| ID | Where | Flaw |
|---|---|---|
| `root-input-twice` | `ARootTask::OnActivate`, `OnDeactivate` | The input handler is activated twice, and the state controller isn't |
| `root-movie-playing` | `ARootTask` destructor | A movie that is playing isn't stopped |
| `options-brightness` | `ARootTask::DeserialiseOptions` | Reads "ScreenBrightess", but "ScreenBrightness" is written, so the brightness is lost |
| `options-windowed` | `ARootTask::SerialiseOptions` | Whether the game runs in a window is read, but never written |
| `options-scattering` | `ARootTask::ResetOptions` | The offset for the low draw distance compares the constants for low and medium, whatever is chosen |
| `options-unset` | `ARootTask::LoadMaterialLibrary` | The colour depth is undefined if its option is missing. Differs: 0 |
| `loading-dialog` | `ARootTask::EndLoadingProgress` | The dialog itself stays visible, without its parts |
| `main-task-again` | `AMainTask::OnCreate` | Creates itself again |
| `root-path-probe` | `MaterialLibraryExists` in `ARootTask.cpp` | Tests whether a file exists by opening it |
| `options-brightness-overwrites` | `AOptionLogic::OptionGet` | A missing break: the brightness overwrites whether the game is in a window |
| `options-leak` | `AOptions::LoadOptions` | The set of options leaks when it can't be read |
| `options-copy` | `AOptions` copy constructor | Copies the links of the listeners, and shares the tree of options |
| `options-close-group` | `AOptions::CloseGroup` | Doesn't check whether it is at the top level |
| `options-resolution` | `ARenderer::SerialiseOptions` | Only the width of the resolution is saved, and loading it sets no height or depth |
| `profiler-file-name` | `ALoadTimeProfiler::FormatFileName` | The numbers have no leading zeros and January is 0, so different times can give the same name |
| `time-quarter-second` | `AParkTime` | Adds a quarter of a second and not the time, so `IsNewQuarterSecond` is true after every update |
| `game-state-controller` | `AGameState::GetGameController` | Always returns null, as nothing ever sets the pointer. Nothing in the original calls it: the game uses the one of `ARootTask` |

## Movie players

The one for CRI movies (`cri-`) is unused.

| ID | Where | Flaw |
|---|---|---|
| `cri-destructor` | `ACRIMoviePlayer` destructor | Doesn't shut the library down |
| `cri-sound-off` | `ACRIMoviePlayer::InitializeAudioResource` | Without sound it opens the device all the same, and then uses it |
| `cri-no-movie` | `ACRIMoviePlayer::InitializeMoviePlayer` | If the movie can't be created, its work memory is never freed, and the sound and the texture stay too |
| `cri-loop-name` | `ACRIMoviePlayer::Update` | A movie that loops starts again without the extension of its file |
| `cri-load` | `ACRIMoviePlayer::LoadMovie` | Always loads the same movie, from the disk of a developer |
| `cri-convert` | `ACRIMoviePlayer::ConvertARGBToRGBA` | Only makes the pixels one colour, and writes four pixels behind the last one |
| `cri-path-length` | `ACRIMoviePlayer::StartMovie` | Long names write behind the buffer. Differs: cuts them |
| `cri-lock` | `ACRIMoviePlayer::RenderToTexture` | Expects that the texture can be locked. Differs: checks it |
| `bink-pitch` | `ABINKMoviePlayer::RenderToFrameBuffer` | The first row is counted with the width, but the others with the pitch |
| `bink-last-frame` | `ABINKMoviePlayer::RenderToTiles` | The last frame of a movie that doesn't loop isn't shown |
| `bink-locale` | `ABINKMoviePlayer::SetLocaleInfoA` | The path of the movies is the same for every language |
| `bink-flags` | `ABINKMoviePlayer` | Has its own copies of most flags of the base class, so `IsInitialized`, for example, is always false. Shutting it down doesn't stop a movie, and movies only have sound if the player is initialised first |
| `cri-locale` | `ACRIMoviePlayer::SetLocaleInfoA` | The path of the movies is the same for every language |

## Building and drawing the terrain

| ID | Where | Flaw |
|---|---|---|
| `terrain-outside` | `TTerrainInterface::GetLODHeight` | Points beyond the last sections take their level of detail from the memory behind them (grass at the edge of the map). Differs: takes the finest level |
| `terrain-destroy` | `TTerrainInterface::Destroy` | Crashes for a terrain that wasn't created with a renderer. Differs: destroys what there is |
| `terrain-uv-matrices` | `TTerrainInterface` constructor | Sets only 4 of its 16 matrices of texture coordinates |
| `terrain-texture-mesh` | `TTerrainInterface::ActivateTerrainSection` | Expects that a section whose ground changed has got a mesh. Differs: checks it |
| `decal-lock` | `TTerrainDecalSection`, `TTerrainDecalMesh` | Expect that a decal's mesh can be locked. Differs: check it |
| `decal-lights` | `TTerrainDecalSection::Render` | The lights of a decal made of triangles stay on if it has no triangles |
| `decal-height` | `TTerrainDecalSection::BuildMeshes` | A corner between the elements of the ground gets the height of the element before it, so the decal can be above or below the ground |
| `decal-flat` | `TTerrainDecalSection::NoTesselate` | A flat decal that doesn't touch the section is clipped again for every picture |
| `decal-snapped` | `TTerrainDecal` constructor for polygons | Removes the type of decals that lie on whole elements, so that nothing can make one. The game asks for it |
| `decal-rectangle` | `TTerrainDecal` constructor for rectangles | Doesn't set the bounds, so that only rectangles that the ground's meshes draw are ever seen |
| `decal-size` | `TTerrainDecalSection::BuildMeshesQuickClip` | Nothing splits a mesh that is too big for 16-bit numbers. Differs: leaves out the rest |
| `terraform-hill-slope` | `ATerraformPreset` | Hills get the slope of mountains, but the preview and the cost have that of hills |
| `terrain-selection-edge` | `ATerrainSelection` | Forgets the other edge if only that has a slope |
| `tree-cells` | `ATreeManager` | Uses cells of 8 metres where the cache has sections of 16 |
| `tree-models` | `ATreeManager` | Its models still count as used after it has gone |

## Units and animations

| ID | Where | Flaw |
|---|---|---|
| `unit-print` | `AActiveUnit::Print` | Replaces the escapes in the argument itself |
| `unit-face-land` | `AActiveUnit::FaceLand` | Measures the distance from the best land so far instead of the cell it looks at |
| `unit-acquire-tree` | `AActiveUnit::AcquireTree` | Finds nothing unless the second parameter is set |
| `animation-names` | `AAnimationState::AddAnimation` | Animations are kept with their real names, so those that begin with "_" are never found |
| `animation-separate` | `ASeparateAnimation::Create` | "Animation" sets both animations, and "Animation1" has no effect if there is an "Animation" |
| `flock-need` | `AFlock::SetFlockNeed` | Counts a need twice that is set twice |
| `geometry-place` | `AGeomTemplateInstance` | Leaves out the place of the shape itself |
| `geometry-bone` | `AGeomTemplateInstance` | Shapes with a bone are tested where they are in the template, not at their bone |
| `geometry-composite` | `APrim::TestPrimIntersect_Composite_Prim` | `result` gets no contacts; it only makes the test go on after the first hit |
| `model-base-name` | `AModelRepos::GetBaseName` | Leaves out the first character of a name without a folder |
| `sound-breakpoints` | `AVisibleUnit::LoadSoundBreakPointsFromINX` | Adds the last group's again as sounds, but with the callback for footsteps, which takes the sound, the volume and the pitch for the shake |
| `sound-breakpoint-time` | `AVisibleUnit::AddAnimBreakPoint` | Ignores the time |
| `footstep-splash` | `jpog::CreateFootstepSplash` | The amount is 0, so there is no splash |
| `ranger-population` | `AUnitRangerHelicopter` | The population grows once more when one is destroyed |
| `visitor-dialog-list` | `AUnitVisitorDialog::RefreshDinoList` | Makes the whole list again each time, as nothing remembers what it shows |
| `food-cow-damage` | `AUnitFoodCow::HurtUnit` | Dies if the damage is less than 0 |
| `excrement-class` | `AUnitExcrement` | Is an active unit, but its class says that it is only a visible one |
| `unit-traits-base` | `AActiveUnit`, `AUnitDinosaur`, `AUnitFood` | The index of a trait leaves out the traits of the base classes |
| `unit-update-time` | `AActiveUnit::Imp_UpdateControl` | Gives the base class the time of the last update |
| `unit-keeps-target` | `AActiveUnit::AcquireTarget` | Keeps the old target if the name is unknown |
| `unit-territory-factor` | `AActiveUnit::IsUnitInsideTerritory` | The factor is for the square of the radius, not for the radius |
| `unit-attack-range` | `AActiveUnit::FleeMusterTarget` | Uses the range of the other unit, not its own |
| `unit-fence-side` | `AActiveUnit` | The other side of a fence is only 1 away |
| `unit-facing-length` | `AActiveUnit` | Uses a direction that doesn't have the length 1 |
| `unit-target-position` | `AActiveUnit` | Saves a direction as the position of the target |
| `attraction-no-name` | `AVisData::GetAttractionName` | For a building without a name of its own it reads the number before the names as if it were a text, which crashes unless that is 0 |
| `prey-other-unit` | `AActiveUnit::IsPreferredPrey`, `AActiveUnit::IsPlaymate` | Only checks the ID of the other unit, so for people, vehicles and the tornado it reads behind the table: names of needs such as "Defend" as if they were its prey. That changes what an event in an enclosure is worth. Differs: they have no prey |
| `flock-mass` | `AFlock::IsWithinFlockMass` | Compares the square of the distance with the radius itself |
| `dinosaur-dead-need` | `AUnitDinosaur` | The text about a low need is shown for a dead dinosaur too |
| `visitor-scared` | `AVisitorInterface` | A visitor stays scared of a building if a later one is better |
| `visitor-security` | `AParkInfo::ChangeSecurity` | A small loss of security makes the security of the park 0 |
| `perception-nearer` | `ADinoPerception` | A unit that is nearer comes in, but the one that is further away stays |
| `dinosaur-hunt-limit` | `AUnitDinosaur` | The value of the others in a hunting group has no limit, as its own is limited again instead |
| `safari-last-step` | `ASafariSteer` | The last step can be too long, as the whole time is compared with the longest step |
| `hash-distance` | `AUnitHash` | The reach is made of both radii only; the distance is forgotten |
| `territory-rating` | `AUnitTerritory` | The rating is always 0, as the loop starts at the end of the list |
| `traits-index` | `AUnitTraits` | An index past the end goes on in the next group |
| `geometry-line` | `APrim::FindPrimLineIntersect_Capsule` | Gives wrong answers for most lines: wrong length, wrong end of the capsule, and it expects a direction of length 1 |
| `steer-wander-lines` | `ACreatureSteer::Imp_Command_WanderLines` | Chooses a place but never goes there |
| `unit-type-list` | `AUnitTypeList::Find` | Always gives null, so the lists stay empty. Nothing reads them |
| `animation-translation` | `AToshiAnimationSystem::OnUpdate` | The transform of a model keeps its old translation, which counts again once the model gets a rotation |
| `animation-libraries` | `AToshiAnimationSystem::OnDestroy` | Unloads only the first 13 libraries, not those of the vehicles and dinosaurs |

## Buildings and their components

| ID | Where | Flaw |
|---|---|---|
| `beacon-repaired` | `AAvoidBeaconComponent::SetDamageLevel` | A repaired beacon is off |
| `building-particle-defaults` | `ABuildingParticles` | The defaults of the type are only used if the start has a type too |
| `building-particle-start` | `ABuildingParticles::Create` | The effect starts at full strength, until the health changes |
| `building-particle-end` | `ABuildingParticles::SetRender` | Below the lowest health of its range the effect gets even stronger than there |
| `lure-gas-saved` | `ADinoLureComponent::PostDeserialiseLink` | Gas that was on when the game was saved can't be seen |
| `lure-month` | `ADinoLureComponent::CheckMonth` | In the same year any later month is enough. In the next year there is one month too few, so January doesn't count after December |
| `hatchery-refund` | `AHatcheryComponent::ResetDinoTime` | What was paid for dinosaurs that have hatched counts until none are left, so stopping earlier refunds it too |
| `hatchery-dead` | `AHatcheryComponent::UpdateDinoPopList` | The last dinosaur takes the place of a dead one and is only looked at the next time |
| `camera-height` | `ASecurityCameraComponent::AlertBreakout` | The height of the camera counts, but not that of the place it looks at |
| `camera-facing` | `ASecurityCameraComponent::CameraFacingRelativeToLocatorFacing` | The angle is only worked out once, for the first camera that asks |
| `camera-record-icon` | `ASecurityCameraState::OnUpdate` | The time of the icon isn't counted down, but begins again with each frame |
| `camera-start` | `ABuildingCamState::OnInsertion` | Always begins with the first camera; "StartCameraLocator" only changes which one is next |
| `shoot-reload` | `AShootingUnitComponent::SetWeapon` | Reloads the last weapon and not the new one |
| `shoot-magazine` | `AShootingUnitComponent::ReloadWeapon` | An ordinary shot fills the magazine again, so it is only ever empty without a weapon |
| `turret-reload` | `ATurretComponent::Update_UserControlled` | After the time for a new magazine it takes four more seconds to fill |
| `camera-icon-hidden` | `ASecurityCameraState::ToggleRecordIcon` | Only hides the icon, and nothing draws it |
| `enclosure-stars` | `AEnclosureAnalyser` | Uses the stars of the first four species for those of the four classes |
| `enclosure-herbivores` | `AEnclosureAnalyser` | What small herbivores add to the surroundings is forgotten |
| `safari-network-cells` | `ASafariNetworkManager::RemoveNetwork` | Cells that other networks share become free |
| `safari-point-corner` | `ASafariPoint` | A point doesn't take the cell at the corner |
| `analyser-off-island` | `ATerrainAnalyserComponent` | An end that is negative counts as a very large number |
| `analyser-sphere` | `ADinoAnalyserComponent` | Ignores the sphere's own place |
| `wall-addon-mirror` | `AWallAddonPlacementState` | For one direction only the row is mirrored |
| `staff-fire-half` | `AStaffController` | Only half of those that are too many go in one update |
| `staff-edges` | `AUnitStaff` | Nobody comes from two of the edges of the park, and the lengths are those of the first map |
| `wall-column` | `AWallManager` | Doesn't find a wall if its column of 32 has none, even if there is one next to it |

## HUD and dialogs

| ID | Where | Flaw |
|---|---|---|
| `float-pictures` | `AFloatHudElement::AddFloat` | The pictures are never drawn, but the last text that was in the same place is |
| `graph-texture` | `AGraphHudElement` destructor | The first texture of the GUI, 0, isn't destroyed |
| `graph-listener` | `AGraphHudElement::OnChangeVisibility` | All graphs share the listener, so only the last one that was shown is painted |
| `help-width` | `AHelpMessageHudElement::SetHudVisibility` | The neighbour it looks for is this element itself, so the width becomes 0 |
| `mode-changed` | `AMiniGameModeHudElement::Refresh` | What it hides and shows counts as a change, so it is done again in each frame |
| `message-changed` | `AMiniGameMsgHudElement::Imp_UpdateAesthetics` | Nothing resets the mark for a change, so the lines are arranged on every update |
| `minimap-blue` | `AMinimap` | The first number of a colour constant is taken for the blue part |
| `minimap-texture` | `AMinimap` destructor | The first texture of the GUI, 0, isn't destroyed |
| `minimap-rows` | `AMinimap::Refresh` | Some rows aren't turned around, so the coast is only right if the whole map is drawn |
| `album-count` | `APhotoAlbum::Deserialise` | Reads as many photos as this album has, not as many as the saved one |
| `album-score` | `APhotoAlbum::SetMaxPhotoCount` | The score isn't added up again |
| `album-reset-button` | `APhotoAlbumDialog::OnResetEvent` | The button that deletes all photos stays enabled |
| `toolbar-drinkable` | `AToolbarHudElement::DoMenuCommand` | Uses the flag for drinkable water to decide whether a unit takes an order |
| `selection-twice` | `AUnitSelectionHudElement` | The screen throws its event before and after its widgets, so everything is drawn twice |
| `selection-copy` | `AUnitSelectionHudElement` copy constructor | The copy has the links of the other one in the lists. Unused |
| `forecast-texts` | `AWeatherForecastPopup::OnDeactivate` | Only clears the texts of the first kind of weather |
| `locale-zero` | `ALocale::FormatDistanceLong` | A distance of 0 is shown as 1 |
| `album-first-state` | `APhotoAlbum::APhoto::HasDinosaur` | Counts only the dinosaurs in the first state that was seen |
| `selection-corner` | `AUnitSelectionHudElement` | The box is in the corner of the screen if the unit can't be seen |
| `summary-linked` | `AStructureSummaryDialog::SetRowData` | Adds the profit and the visitors of the first building again, not those of the linked one |
| `target-park-size` | `ATarget` | Uses the size of the first park for all |
| `icon-screen-edge` | `AUnitIcons` | No bubble if it is partly off the left or the upper edge of the screen |
| `selection-global` | `AUnitSelection::GetUnitGlobal` | Always gives the same unit |
| `list-first-selected` | `ADNAInventoryDialog`, `AFossilMarketDialog` | The first item stays selected together with the right one |
| `forecast-hidden` | `AWeatherHudElement` | Hides the forecast and never shows it |
| `dialog-other-unit` | `AFollowState::OnActivate`, `ADialogVisibleDinosField::Update` | When the window of another unit above it closes, such as the entrance's from the menu, a unit's window shows that unit with its own dialog. Crashes if the dialog counts dinosaurs. Differs: the numbers stay as they are |

## The map

| ID | Where | Flaw |
|---|---|---|
| `map-picture` | `ATacMapState::OnRemoval` | Deletes the picture of the map, but leaves it in the dialog, which reads it when it opens again |
| `map-water` | `ATacMapState::AddTerrain` | Water keeps the colour of the last land, but it is transparent |
| `map-muster-row` | `ATacMapState::AddMusterTriggers` | One row too low |
| `map-red-blue` | `ATacMapState::AddRed` | Red and blue are the wrong way around in all functions for colours |
| `map-blue` | `ATacMapState::AddBlue` | Writes the wrong part of the pixel |
| `map-repaired` | `ATacMapState::FindDamagedStructures` | What is repaired flashes until the map closes |
| `map-label-place` | `ATacMapState::RenderLabels` | Both texts are moved twice by the place of the map in its dialog, or that of the label |
| `map-here-fade` | `ATacMapState::RenderLabels` | Only uses the last eight bits of the opacity, so "You are here" fades out more than once |
| `map-label-corner` | `ATacMapState::IsClosestToCam` | The distance overflows for the first label, so in a corner there is none |
| `map-height` | `ATacMapState::AddTerrain` | Uses the width of the map as its height |
| `map-light-right` | `ATacMapState` | Lightens a pixel two rows away, not the one to the right |
| `map-light-left` | `ATacMapState` | Lightens a pixel one too far to the left |
| `map-corner` | `ATacMapState` | One of the pixels of each mark has the colour of visitors |

## Small games

| ID | Where | Flaw |
|---|---|---|
| `game-time-place` | `AMiniGameState::OnActivate` | The time is from the middle to the right, as the width is added |
| `game-view-state` | `AMiniGameState::Imp_SetState` | Doesn't know `STATE_VIEW` |
| `game-arrow-model` | `AMiniGameState` | Nothing loads the model of the arrow, so it is never seen |
| `game-target-distance` | `AMiniGameState::InitTargetFromUnitProxy` | The distance is a square, but that of other targets isn't |
| `game-target-fading` | `AMiniGameState::PrevVisibleTarget` | Also finds targets that fade out |
| `game-target-gone` | `AMiniGameState::GetCurrentTarget` | There is still a target if its unit is gone |
| `game-bullets-left` | `AMiniGameState::GetTotalBulletsLeft` | One too few if the extra ones have no end |
| `game-photo-kinds` | `AMiniGameState::ShowPhotoScores` | Writes behind the elements if there are more than 16 kinds of scores. Differs: leaves out the rest |
| `game-photo-four` | `AMiniGameState::ShowPhotoScores` | Shows no scores if their number can be divided by four |
| `rangers-avoid-sides` | `AMiniRgrAttackState::DoAvoidancePulse` | The two sides were to be 10 degrees to the left and to the right, but the first is turned twice, so both are ahead |
| `rangers-avoid-angle` | `AMiniRgrAttackState::DoAvoidancePulse` | Compares a length with a cosine |
| `safari-cars-place` | `AMiniSafariState::SetState_UserDriveVehicle` | Meant to be at the right, next to the cars that are left, but their width is taken as the position |
| `safari-empty-square` | `AMiniSafariState::FindEmptyUISquare` | Finds nothing within 80 of the first edges of the map, and gives its far corner if there are only nearer places |
| `scope-pitch` | `AScopeCamera::ConstMinPitch` | Only the pitch of the base is a sine; the bounds are angles |
| `scope-speeds` | `AScopeCamera::MoveAim` | The speeds for the two directions are mixed up |
| `game-zoom-scale` | `AMiniGameState` | The zoom ignores the scale of the view |
| `game-paint-height` | `AMiniGameState` | Centres a picture vertically with its width |
| `game-target-bone` | `AMiniGameState` | The mark of a target without the bone is at twice the position of the unit |
| `game-zoom-twice` | `AMiniGameState` | A key zooms when it is pressed and again when it is released |
| `safari-base-answer` | `AMiniSafariState::SetMiniGameParam` | Gives nothing back, also for what the base class knows |
| `safari-camera-distance` | `AMiniSafariState` | Always uses the distance that the camera had the first time |
| `safari-clear-shoot` | `AMiniSafariState::ClearState_Shoot` | Starts shooting when it should stop it |
| `safari-photos-left` | `AMiniSafariState` | Shows the photos that there are as those that are left, until the first update |
| `script-curve-start` | `AScriptMoveState` | A curve that starts where the camera is stays changed for the next time |
| `camera-pitch-sign` | `ACamera::GetPitch` | A pitch that comes from the orientation has the wrong sign |
| `debug-camera-speed` | `ADebugCamera` | Moving up has no lowest speed |
| `photo-corners` | `AMiniGameState::OnGUIPaint_TakePhoto` | The corners of the frame stay where they were the first time, also with another resolution |

## Missions

| ID | Where | Flaw |
|---|---|---|
| `mission-resumed` | `AMission::Deserialise` | Whether the mission was resumed is read, but not used |
| `mission-focus-dying` | `AMission::FocusRequirementsMet` | Buildings that are being destroyed count |
| `mission-target-distance` | `AMission::IsCurrentTarget` | The distance is a square |
| `mission-safari-open` | `AMissionController::SetMissionComplete` | Opens the last mission too when the fourth safari is set to not complete |
| `mission-sub-path` | `AMissionController::AddSubMission` | The script is only found if its name is the same as its path |
| `mission-trex` | `AMission::IsSpeciesInSet` | Looks for "TRex", but the species is called "trex", so a tyrannosaur is never in its own set |
| `mission-carnivore-types` | `AMission::GetCarnivoreTypeCount` | Counts all species in the game, not those in the park |
| `mission-unit-dying` | `AMission::UnitExists` | A unit that is dying exists |
| `mission-third-objective` | `AMissionController::SetObjectiveParameters`, `SetObjectiveStatus` | The script of the third ranger attack (`RgrAttk4.mis`) sets a third objective but has two, so it writes behind the list |
| `mission-texts` | `AMissionParser::ParseObjParam` | Sets only the first missing text, as often as there are missing ones |
| `mission-systems` | `AMissionParser::StringToGameSystem` | Two systems have the same name, so 0x40 is never found |
| `mission-building-dying` | `AMission::GetBuildingCount` | Buildings that are being destroyed count |
| `param-clear` | `AParam::Clear` | A value of 0, false or null keeps its type |
| `param-compare` | `AParam` comparisons | All of them, also `!=`, are false for different types and for vectors, unpooled strings and lists |
| `trigger-name` | `ATriggerManager::GetTriggerFromName` | Finds the first trigger with any other name, as it takes "not equal" for "equal". Nothing in the game uses names |
| `trigger-corners` | `ATriggerPlaceState::SetState_View` | A new trigger that already has three corners is kept, although it has no area |
| `mission-saving-off` | `AMission` | Saving stays off if there is no such way for the camera |
| `park-building-health` | `AParkInfo::UpdateAverageVisitorDrives` | The health of the buildings is that of the last one, divided by their number |
| `trigger-edges` | `AAreaTrigger::SetTriggerArea` | The new edges aren't shown, as it looks for the old ones after it removed them |
| `mission-radar` | `AMission::SetGenericDestRadarTarget` | Doesn't tell a running game, as it looks for it in the wrong object |
| `trigger-negative` | `ATriggerPlaceState` | Negative places are far away at the other side |
| `mission-dialog-twice` | `AMission::ShowPhotoAnalyserDialog`, `ShowPhotoAlbumDialog` | The listener isn't disconnected, so a script that shows them twice damages the list of listeners and hangs. The game's scripts show them once. Differs: disconnects it first |

## Weather

| ID | Where | Flaw |
|---|---|---|
| `water-height` | `AGameController::SetWaterHeight` | The height is ignored, so a drought doesn't lower the water |
| `environment-score` | `AEnvironmentManager::AddToTerrainScore` | Adds only 1/16384 of the best score for every 0.01 |
| `lightning-fence` | `AWeatherManager` | The chance to hit a fence only chooses which one |
| `tornado-once` | `AWeatherManager` | After a tornado that has gone there is no other one |

## Property files

| ID | Where | Flaw |
|---|---|---|
| `properties-order` | `PProperties` | A key without a sub-name sorts before every entry with the same name, so duplicates end up in reverse order |
| `properties-copy` | `PProperty` copy constructor | Copies the links of the list too |
| `properties-comment` | `PProperties::PutPropertyUnique` | The variants with a comment always append |
| `properties-nested` | `PPropertyReader::LoadProperty` | Only an assignment returns to the outer set; after "a.b", "a;" or a nested set the next property goes into the set last selected |
| `properties-braces` | `PPropertyReader::SkipBlock` | The depth of the braces carries over between statements |
| `properties-name-leak` | `PPropertyValue::Assign` | Assigning a name to a name leaks the old copy |
| `properties-array-count` | `PPropertyValueArray` constructor | The number of elements stays 0, so the values only become visible when more are added |
| `properties-unsigned` | `PPropertyWriter::Put` | Decimal values from 2^31 on are written as negative ones |
| `properties-high-characters` | `PPropertyWriter::BufferCChar` | Characters from 0x80 on are negative, which the callers take for a failure |

## Kernel

| ID | Where | Flaw |
|---|---|---|
| `kernel-locale-strings` | `TLocale` destructor | Deleting a string shifts the map it walks through, so every other string stays allocated, and the infos of the languages too |
| `kernel-string-pools` | `TCStringPool`, `TWStringPool` destructors | Removing a string shifts the array it walks through, so every other string stays allocated |
| `kernel-capsule` | `TMath::RayVsCapsule2D` | Hits at the side are accepted up to twice the length of the ray, and their `t` is only right for a unit direction |
| `kernel-pile-inside` | `TPile::RawIsInside` | The block is taken as four times as large as it is |
| `approx-pow` | `TMath::ApproxPow` | A result out of range is useless: for 0 and an exponent above 3 it is not a number, as in the middle of a new island |

## GUI library

| ID | Where | Flaw |
|---|---|---|
| `gui-line-break` | `TGUIFont` | A line after a line break starts with the break |
| `disc-half` | `PGUIDiscLayout` | Without a number of slots the widgets are only on one half of the ellipse |
| `slider-sounds` | `PGUISliderBar` | The sounds for more and for less are the wrong way round |
| `slider-icons` | `PGUISliderBar` | The icons are the other way round than in `PackComponents` |
| `toggle-icon` | `PGUIToggleButton` | Uses the size of the left icon for the right one too |
| `gui-edge-height` | `PGUITRDisplayContext` | The edge on the right has the wrong height of the picture if it is stretched |
| `pointer-threshold` | `TGUIScreen::SetPointerAccel` | Uses only the first threshold |
| `gui-texture-flag` | `PGUITRTextureFactory::Texture::SetFlag` | false clears all the other flags instead of the given one. Nothing in the game uses them |
| `gui-alpha-byte` | `TGUIComponent::ComputeAlphaFunction` | Only the lowest byte is kept before the limits, so values outside 0 to 1 give other alphas |
| `gui-delete-sku` | `TGUIInterface::DeleteSku` | Does nothing if there is such a SKU, and removes the first one if there isn't |
| `gui-unknown-name` | `TGUIStyle` | An unknown name of an enumerated property gives the widget -1 |
| `gui-default-focus` | `TGUIWindow::Val_default_focus_property` | Wants a number, so no name is valid |
| `gui-property-kind` | `TGUIPropertySpec::operator=` | The kind stays that of the old property. Differs: where the original would crash, it is the new one |
| `gui-property-sort` | `TGUIPropertySpec` copy constructor | Leaves the sort hint undefined. Differs: copies it |
| `menu-depth` | `PGUIMenuTree::SetSelectedItem` | A selection that is nested too deeply is counted for good, so each time allows one less |
| `disc-anticlockwise` | `PGUIDiscMenuDialog::OnAxisMove` | The numbers of the slots are negative for an anticlockwise layout, so only the first is found |

## Particles

| ID | Where | Flaw |
|---|---|---|
| `debris-bounce` | `ADebrisParticles` | Compares the speed with the height of the ground, so a piece nearly always bounces |
| `land-model-side` | `ALandModelParticles` | Starts at the same side for both directions |
| `particle-mesh-room` | `AParticleSystem` | Compares the free vertices with the number of indices |
| `particle-count` | `AParticleSystem` | An effect that ends is counted in the wrong list |
| `particle-up` | `AParticleSystem` | The direction up has the offset to the right too |
| `tornado-ring-height` | `ATornadoParticles` | Compares the height in the world, not that over the ground |
| `tornado-wall-height` | `ATornadoParticles` | The walls of the tornado ignore the height of the ground |
| `splash-loop` | `AAnimParticleLibrary` | Compares the type, not the value of "splashloop", so the splashes never loop |
| `cloud-speed` | `APuffCloudParticles` | The speed of clouds depends on the number of pictures per second |
| `cloud-turn` | `ACloudParticles` | Clouds only turn when the camera moves to one side |
| `effect-direction` | `AVisibleUnit` | Only the first part of a direction that is there counts; the others are 0 |
| `beacon-fade` | `AAvoidanceBeconParticles` | The strength jumps back at 0.7 of the life |

## Input

| ID | Where | Flaw |
|---|---|---|
| `stick-saturate` | `TInputDXDevice` | Subtracts the wrong limit of the stick |
| `input-unknown-key` | `AInputMap::DeserialiseOptions` | Compares with 0, so an unknown name of a key gives the command the doodad -1 |

## Making the island

| ID | Where | Flaw |
|---|---|---|
| `island-picture-red` | `ASimJPHeightFieldGeneration` | The grey of the picture is taken for a signed number |
| `island-slopes` | `ASimJPHeightFieldGeneration` | Rows and columns are swapped, so the slopes are mirrored |
| `island-smooth` | `ASimJPHeightFieldGeneration` | The sums aren't divided by the number of columns |
| `island-depth` | `ASimJPHeightFieldGeneration::LowerDepthResolution` | Doesn't round, so it changes next to nothing |
| `island-first-row` | `ASimJPHeightFieldGeneration` | Land in the first row doesn't count for the depth of the sea |
| `mountain-right` | `ASimJPHeightFieldGeneration` | Looks for room to the right twice and never to the left |
| `mountain-quarters` | `ASimJPHeightFieldGeneration` | Only looks at the lower quarters of the whole square |
| `cells-start` | `ASimJPTerrain` | Starts at `left` instead of `top` too |

## Renderer

| ID | Where | Flaw |
|---|---|---|
| `dump-modes` | `TRenderInterface` | Leaves out two values in the list of modes |
| `skeleton-weight` | `TSkeletonInstance` | The weight isn't reset for each bone |
| `keys-skipped` | `TDImp` | Deletes every other key and goes on from the start, so a few can be left |
| `context-dirty` | `TRenderContextD3D` | The dirty flag is never cleared, so everything is computed each time |
| `terrain-address-mode` | `TTerrainShaderHAL` | Takes the bits of the abilities for modes, so it is a border and not a clamp |
| `detail-weights` | `TTerrainShaderHAL` | The weights of x and y are swapped for the texture with alpha |
| `texture-size` | `TTextureResourceHAL` | The size of a texture from memory stays unknown if the number of levels isn't 0 |
| `device-black` | `TRenderD3DInterface::EndScene` | If Windows skips "lost" and says "not reset", the device is never reset and the window stays black |
| `skin-invalidate` | `TSkinShaderHAL::Invalidate` | Forgets the vertex shader for light scattering, and looks at whether the graphics card moves the vertices now, not whether it did |
| `terrain-invalidate` | `TTerrainShaderHAL::Invalidate` | Forgets the masks and the buffers of the sky |
| `sprite-no-material` | `TSpriteShaderHAL::Render` | Crashes if the library of a picture isn't loaded any more: the brackets around a unit when a window for the whole screen opens, such as the Dinopedia |
| `bone-box` | `TDImp::ComputeBoneBox` | The box of a bone only has its last vertex |
