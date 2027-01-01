#pragma once

#include "game/AModalDialogState.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/TRenderInterface.h"

#include <limits>
#include <memory>
#include <vector>

class APPMHandler;
class AUnit;
class AVisitorInterface;
class PGUIButton;

namespace Toshi
{
class TGUIActionEvent;
class TGUIFont;
class TGUIScreen;
class TGUIScreenPaintEvent;
class TGUITextureSection;
class TTextureResource;
} // namespace Toshi

// The map of the island (SimJP.exe): the ground, buildings, fences and roads, and what moves. The player chooses there
// where the camera goes.
class ATacMapState : public AModalDialogState
{
public:
	ATacMapState();
	~ATacMapState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;

	static void TSTDCALL CreateTextures(); // reads the pictures of the ground; once

	void InitStaticTexture();
	void SetGotoEnabled(bool isEnabled);       // whether a click moves the camera there
	void SetYouAreHereFadeTime(float seconds); // how long that text stays

	static bool TSTDCALL OnGUIPaintBorder(ATacMapState* state, Toshi::TGUIScreen* screen,
	                                      Toshi::TGUIScreenPaintEvent* event);
	static bool TSTDCALL OnGUIPaintRecticle(ATacMapState* state, Toshi::TGUIScreen* screen,
	                                        Toshi::TGUIScreenPaintEvent* event);
	static bool TSTDCALL OnWeatherAction(ATacMapState* state, PGUIButton* button, Toshi::TGUIActionEvent* event);
	// Does nothing.
	static bool TSTDCALL BeginSceneCallback(ATacMapState* state, Toshi::TRenderInterface* renderer,
	                                        Toshi::TRenderInterface::BeginSceneEvent* event);

private:
	using Pixel = unsigned short;                                    // A1R5G5B5
	static constexpr int NO_LABEL = std::numeric_limits<int>::max(); // our name

	struct Area // in pixels, from the bottom of the map up; our name
	{
		int iLeft;
		int iBottom;
		int iRight;
		int iTop;
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void UpdateContextButtons();
	void InitCameraInfo();
	void RefreshCamera();

	// The part that stays the same
	void AddTerrain();
	void AddStructures();
	void AddMusterTriggers();
	Pixel Get16BitColour(const Toshi::TVector3& colour, float alpha);
	unsigned int Get32BitColour(const Toshi::TVector3& colour, float alpha);
	// Make a pixel lighter in one colour or all of them; those outside the map are left out.
	void AddRed(unsigned int pixel);
	void AddGreen(unsigned int pixel);
	void AddBlue(unsigned int pixel);
	void AddWhite(unsigned int pixel, bool isBlack);
	void AddBlack(unsigned int pixel); // darker
	void SetMusterOrange(unsigned int pixel);

	// What changes, on a copy of that
	Pixel* LockTexture();
	void UnLockTexture();
	void CopyStaticTextureIntoDynamic(Pixel* pixels);
	void AddDynamicObjectsToTexture(Pixel* pixels);
	void AddDynamicUnits(Pixel* pixels);
	void AddDamageFlash(Pixel* pixels);
	void FindDamagedStructures(); // adds them to those it found before
	// These three do nothing.
	void AddCurrentPositionInMap(Pixel* pixels);
	void AddEvents(Pixel* pixels);
	void InitMaterial();

	void RenderLabels(Toshi::TGUIScreen* screen);
	void RenderIcon(Toshi::TGUIScreen* screen, Toshi::TGUITextureSection* icon, int x, int y);
	// Whether a pixel is near the chosen place, and nearer than the last one for which that was true.
	bool IsClosestToCam(int x, int y);

	// What the map shows
	bool m_bShowDinosaurs = true;
	bool m_bShowFences = true;
	bool m_bShowVisitors = true;
	bool m_bShowBuildings = true;
	bool m_bShowRoads = true;
	bool m_bShowVehicles = true;
	bool m_bShowMusterAreas = true;
	bool m_bShowSafariPoints = true;

	Toshi::TListener<ATacMapState, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oBorderListener;
	Toshi::TListener<ATacMapState, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oRecticleListener;
	Toshi::TListener<ATacMapState, PGUIButton, Toshi::TGUIActionEvent> m_oWeatherListener;
	Toshi::TListener<ATacMapState, Toshi::TRenderInterface, Toshi::TRenderInterface::BeginSceneEvent>
	    m_oBeginSceneListener;
	PGUIButton* m_pWeatherButton = nullptr;
	AGameDialog* m_pForecast = nullptr; // the GUI system keeps it
	Toshi::TGUIWidget* m_pMap = nullptr;

	// Where the camera goes
	float m_fViewSize = 120.0f; // computed from the camera but not used, up to the arrow
	Toshi::TVector3 m_avViewCorners[4];
	Toshi::TVector3 m_vArrowStart;
	Toshi::TVector3 m_avArrow[3];
	float m_fRotation = 0.0f;
	float m_fDistance = 0.0f;
	float m_fMaxDistance = 0.0f;
	float m_fMinDistance = 0.0f;
	Toshi::TVector3 m_vPosition;
	bool m_bIsPointerOnMap = true;
	bool m_bIsGotoEnabled = true;

	Pixel m_uiBuildingColour;
	Pixel m_uiCarnivoreColour;
	Pixel m_uiHerbivoreColour;
	Pixel m_uiVisitorColour;
	Pixel m_uiFenceColour;
	Pixel m_uiRoadColour;
	Pixel m_uiHelicopterColour;
	Pixel m_uiVehicleColour;
	Pixel m_uiTornadoColour;
	Pixel m_uiDamageColour;
	Pixel m_uiStrandedColour;
	Pixel m_uiSafariPointColour;

	// A pixel is a square of the terrain with this size, as a power of two.
	int m_iShift = 2;
	int m_iMapWidth;
	int m_iMapHeight;
	int m_iWidth; // of the texture: powers of two
	int m_iHeight;
	std::vector<Pixel> m_aPixels; // the part that stays the same; empty before OnInsertion
	Toshi::TTextureResource* m_pTexture = nullptr;
	short m_sTexture = -1;
	std::unique_ptr<Toshi::TGUITextureSection> m_pSection;

	float m_fUpdateInterval = 0.2f;
	float m_fTimeSinceUpdate = 0.0f;
	bool m_bIsFlashOn = false;
	float m_fFlashTime = 0.5f;
	float m_fTimeUntilFlash = 0.5f;
	std::vector<Area> m_aDamage;
	bool m_bHasTornado = false;
	int m_iTornadoX = 0;
	int m_iTornadoZ = 0;

	// The name of what is at the chosen place, and the pixel where that is
	bool m_bHasLabel = false;
	Toshi::TGUIFont* m_pFont;
	Toshi::TWString m_sLabel;
	Toshi::TGUIColour m_oLabelColour;
	int m_iLabelX = NO_LABEL;
	int m_iLabelY = NO_LABEL;

	// "You are here": where the camera was
	float m_fYouAreHereTime = 2.5f;
	bool m_bKnowsYouAreHere = false;
	float m_fYouAreHereX = 0.0f;
	float m_fYouAreHereY = 0.0f;
	float m_fBlink = 0.0f; // from 1 to 0 again and again

	Toshi::TGUITextureSection* m_pCursor = nullptr;
	Toshi::TGUITextureSection* m_pDirection = nullptr;
	Toshi::TGUITextureSection* m_pTornado = nullptr;
	Toshi::TGUITextureSection* m_pCircle = nullptr;

	static APPMHandler s_oGrass;
	static APPMHandler s_oRock;
};
