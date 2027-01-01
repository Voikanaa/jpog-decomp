# Bugs and flaws of the original game

Our code keeps the behaviour of the original, bugs included. This list is the base for fixes that the player can switch on
later ([#179](https://github.com/Voikanaa/jpog-decomp/issues/179)). Each flaw has an ID that never changes. "Differs" marks
those where our code can't follow the original, as it would crash or be undefined behaviour.

**Incomplete:** only the front end, the saved games, the root task, the unused movie player and the building and drawing of the terrain are listed so far. The others are comments in the code, most of them
with the word "Quirk" (`grep -rn Quirk src`); they still have to be moved here, and the comments have to get the IDs.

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

## Movie player for CRI movies (unused)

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

## Building and drawing the terrain

| ID | Where | Flaw |
|---|---|---|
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
