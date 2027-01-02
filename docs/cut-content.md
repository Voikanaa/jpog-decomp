# Cut and unused content (PC version)

What the released PC game still contains of features that it doesn't have. Checked on 2027-01-02 against the files in `Data/`,
the original program and our reimplementation of it. "Text" means an entry in `Data/GUI/Locales/Eng.txt`.

How sure each finding is:

- **Files**: seen in the game's files or code.
- **Developer**: said by Blue Tongue in the [postmortem](https://www.gamedeveloper.com/business/postmortem-blue-tongue-software-s-i-jurassic-park-operation-genesis-i-)
  (Kevin Chan, 2003). Its part about lost features was only read through a summary, which Wikipedia's citations of it agree with.
- **Fans**: only on fan pages, mostly the [JPOG archive](https://lucca2951.wixsite.com/jp-genesis-archives); not confirmed here.

## Dinosaurs

| Content | What is left | Sure |
|---|---|---|
| Alioramus, Apatosaurus, Baryonyx, Deinonychus, Diplodocus, Iguanodon, Maiasaura, Ornithomimus, Panoplosaurus, Tenontosaurus, Thescelosaurus, Wuerhosaurus, Yangchuanosaurus | 13 names as text. Iguanodon also has `Iguan.ini` and `Iguan.nwt`. No models | Files |
| Compsognathus | Nothing. Left out because of its size | Developer |
| Chasmosaurus | Nothing | Fans |
| 40 species, flying and sea reptiles | Nothing | Developer |
| Baby dinosaurs | The age class `AGE_JUVENILE`; `UpdateDinoSize`, called as dinosaurs age, is empty. Scaled adults looked wrong | Files, Developer |
| Other skins (green T. rex, white raptor), differences of the sexes | Nothing: each of the 25 species has one texture name | Fans |
| Five diseases: Arthritis, Common Cold, Foot and Mouth, Skin Mites, Stomach Worms | Research texts | Files |
| Six serums: Tranquillizer, Energizer, Appetite Suppressant, Fear, Playful, Rage | Research texts, messages, the class `AResearchSerumFoundEffect` | Files |
| Chew Toys, Fun Ball | Research texts; `AArtifactPlacementState` still has `DeployArtifact_DinoChewToy` and `DeployArtifact_DinoFunBall`, both empty | Files |
| Triassic, Omnivore | Text | Files |

## Buildings, units and upgrades

| Content | What is left | Sure |
|---|---|---|
| Hunting Platform | Textured model in an older format that the game can't read, unit files, icon, texts, `AMiniHuntingState` (empty functions, never created). Missing from the build menu and from `Research.ini`, where a comment still makes the Viewing Dome depend on it | Files, Developer |
| Dino-Vet Station, its helicopter and staff | Unit files without models, texts, `ADinoVetControllerList` (its functions do nothing) | Files, Developer |
| Super Healing Compound | Research text | Files |
| Petting Zoo | `PetZoo.ini`, text | Files, Developer |
| Jurassic Park Institute | `JPI.ini`, texts, Education Tour; the code allows one per park (`AParkInfo::CanBuildType`) | Files |
| Stadium | `Stadium.ini` | Files |
| Hotel | Nothing | Developer |
| Fence gates | Three models, unit files, texts, building code that nothing starts. "A gate in a fence allows you to send a Safari Ride through an enclosure." `GateM90` shows in the preview of the Safari Depot | Files |
| 45° fences, gates and vents | Names as text, no models | Files |
| Electric Fences as research | Research text | Files |
| Dome Feeder | Texts and the upgrade in the code (`AFoodDispComp`); not in `Research.ini`. Whether it works when put back wasn't tried | Files |
| Hatchery Tour | Text: "not really possible, as visitors cannot get to the Hatchery" | Files |
| Vending Machines, Sprinkler System; helicopter Auto Pilot and Spray System | Research texts; some names in the code | Files |
| Main Gates, Visitor Heliport | Names as text | Files |
| Tombstone | `Tombst.tmd`, which nothing names. What it was for is unknown | Files |
| Older sentry turret, grass patch, vent path, terrain cursor | `STurret`, `GrassPW`, `VentP90`, `CurTerr1`: models that nothing uses | Files |
| Medic Station and helicopter, vehicle depot, concrete walls, diagonal paths | Nothing. The text of Prima's guide doesn't mention the Medic Station; its pictures weren't checked | Fans |
| Trees: Acacia (3 sizes), Ash, Monkey Puzzle, Magnolia, Pine, `spheno`, `bennett`, `paleoben`, `Fern4` | Unit files without models | Files |

## Disasters, visitors, missions

| Content | What is left | Sure |
|---|---|---|
| Spreading forest fire | `AFireDisasterParticles`: 50 fires that spread for a minute, faster through trees, which they burn. Nothing starts it | Files |
| Children | The name `childm01`, shown as "Visitor" | Files |
| Three missions | Texts: "Let me out of here!", "Muster Maze 1", "Hold on to your butts" | Files |
| Exercises | Texts: "Disease Control" (one line) and the titles of five islands. Also older versions of Dinosaur Origins, What Visitors Want, and Safe and Secure | Files |
| Six of 11 awards | Commented out in `Awards.ini`: Dinosaur Keeper, Park of the Future, Bronze Star, World Safari League, Seal of Jurassic Authenticity, Gore Score. The texts of all 11 are empty | Files |
| Site B demo mission | `SiteBDemo.mis`, which no data file or string names | Files |
| Tazer and missile | Settings in `Constant.ini` and code; no model | Files |
| 59 voice recordings | In `Sound/Voice`, not in `Sound.ini`, so the game can't play them: `AG1Ba`-`Bd`, `AG2l`, `ES1Ba`-`Bh`, `HW3i`-`j`, `JH5f`-`i`, `JH8a`-`e`, `JH9a`-`e`, `PM1f`, `PM1i`-`l`, `RA1Ba`-`Bd`, `RH3h`, `RH4o`, `RM1Ba`-`Bd`, `RM6a`-`o`. Nobody has listened to them here | Files |
| Day and night | Nothing but music called Night, Dusk, Twilight and Sunrise, which `Music.ini` lists | Files |
| Difficulty of islands | "Difficulty" in the new game dialog, which only switches cheats | Files |
| Breeding, holidays | Nothing. The word "breeding" is only in mission texts about hatching | - |

## Only on consoles

- **35 loading tips**: texts 20480 to 20514. The PC code never asks for them (`ARootTask::ShowLoadTip` only sets a flag that nothing reads); while it loads it shows one fixed text.
  That the consoles show them is from fans.
- Messages for PlayStation 2 and Xbox memory cards, and light settings for PlayStation 2, Xbox and the cancelled GameCube version (`Weather.ini`).
- Water ripples, and shadows on PlayStation 2 (fans).
