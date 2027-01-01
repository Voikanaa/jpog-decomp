#pragma once

#include "game/AFrontEndDialogState.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"

#include <memory>

class ASimJPTerrainPreview;
class PGUIButton;
class PGUIListBox;
class PGUISliderBar;

namespace Toshi
{
class PGUIItemChangeEvent;
class TGUIActionEvent;
class TGUIValueChangeEvent;
} // namespace Toshi

// The dialog "FrontEndNewGame" (SimJP.exe): the player chooses what the island of a new park is like, sees it, and
// starts the game.
class AFrontEndNewGameState : public AFrontEndDialogState
{
public:
	explicit AFrontEndNewGameState(
	    bool isSiteB = false); // the park of the last mission, on an island of the player's choice
	~AFrontEndNewGameState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	void Render() override;

	bool HasInitialized();
	void SetSiteB(bool isSiteB);

	static bool TSTDCALL OnFocusChange(AFrontEndNewGameState* state, Toshi::TGUIScreen* screen,
	                                   Toshi::TGUIFocusChangeEvent* event);
	static bool TSTDCALL OnStartEvent(AFrontEndNewGameState* state, PGUIButton* button, Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnGenerateEvent(AFrontEndNewGameState* state, PGUIButton* button,
	                                     Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnTerrainParamChange(AFrontEndNewGameState* state, PGUISliderBar* slider,
	                                          Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnTreeParamChange(AFrontEndNewGameState* state, PGUISliderBar* slider,
	                                       Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnRiverParamChange(AFrontEndNewGameState* state, PGUISliderBar* slider,
	                                        Toshi::TGUIValueChangeEvent* event);
	static bool TSTDCALL OnMountainParamChange(AFrontEndNewGameState* state, PGUISliderBar* slider,
	                                           Toshi::TGUIValueChangeEvent* event);
	// Unused: the dialog has no such list any more.
	static bool TSTDCALL OnDifficultyParamChange(AFrontEndNewGameState* state, PGUIListBox* list,
	                                             Toshi::PGUIItemChangeEvent* event);

protected:
	// From no trees (0) to many (3).
	void RecalcTreesFromSliderVal(float value);
	void SetDefaultGenerationValuesFromCurrent(); // for the game
	void ShowTrees(bool isShown);
	void GenTextureFromTerrain(bool isShown);
	void GenerateTrees(); // these two do nothing before the state is initialised
	void GenerateTerrain();

	JPOG_DECLARE_GAME_CLASS()

	using SliderListener = Toshi::TListener<AFrontEndNewGameState, PGUISliderBar, Toshi::TGUIValueChangeEvent>;
	using ButtonListener = Toshi::TListener<AFrontEndNewGameState, PGUIButton, Toshi::TGUIActionEvent>;

	using SliderCallback = bool(TSTDCALL*)(AFrontEndNewGameState*, PGUISliderBar*, Toshi::TGUIValueChangeEvent*);

	PGUISliderBar& SetUpSlider(const char* name, SliderListener& listener, SliderCallback callback, float maximum,
	                           float step);

	// Our names. See ASimJPHeightField and ATreeManager for the numbers.
	unsigned int m_uiSeed = 0;
	float m_fShapePower = 0.0f;
	unsigned char m_uiMountains = 0;
	unsigned char m_uiRivers = 0;
	unsigned char m_uiRiverJoins = 0;
	bool m_bTreesShown = true;
	int m_iClumpingPoints = 0;
	int m_iClumpingDistance = 0;
	float m_fChanceOutsideClump = 0.0f;
	float m_fChanceOnFlatGround = 0.0f;
	float m_fChanceOnSteepGround = 0.0f;
	float m_fNoise = 0.0f;
	float m_fChanceHigh = 0.0f;
	Toshi::TListener<AFrontEndNewGameState, Toshi::TGUIScreen, Toshi::TGUIFocusChangeEvent> m_oFocusListener;
	ButtonListener m_oGenerateListener;
	ButtonListener m_oStartListener;
	SliderListener m_oTerrainListener;
	SliderListener m_oTreeListener;
	SliderListener m_oRiverListener;
	SliderListener m_oMountainListener;
	bool m_bInitialized = false;
	int m_iLastShape = -1; // positions of the sliders
	int m_iLastRivers = -1;
	int m_iLastMountains = -1;
	float m_fTime = 0.0f; // unused
	std::unique_ptr<ASimJPTerrainPreview> m_pPreview;
	bool m_bSiteB;
};
