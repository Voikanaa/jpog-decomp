#pragma once

#include "common/layout.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TGenericPriList.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TViewport.h"

#include <memory>

class ACamera;
class AGUIRenderObject;
class AOptionLoadEvent;
class AOptions;
class ARenderer;

namespace Toshi
{
class TLString;
class TQuaternion;
class TRenderCapture;
class TRenderInterface;
class TScene;
class TTerrainSection;
class TVector2;
class TVector3;
class TWaterShader;
} // namespace Toshi

namespace jpog
{

class RenderObjectList : public Toshi::TGenericPriList
{
public:
	using TGenericPriList::Begin;
	using TGenericPriList::End;
	using TGenericPriList::Insert;
	static TNode* GetNext(const AGUIRenderObject& object);
	static void Remove(AGUIRenderObject& object);
};

// Parts of ARenderer::OnUpdate.
struct RendererPasses
{
	// Switches the shaders between the picture on the screen and the one that the water reflects.
	static void EnableReflection(Toshi::TRenderInterface& renderer, bool isEnabled);
	static void DrawReflection(ARenderer& renderer, const ACamera& camera, const Toshi::TMatrix44& transform,
	                           float deltaTime);
	static void DrawGUI(ARenderer& renderer, bool hasObjects, float deltaTime);
	static bool s_bIsReflection; // while the picture that the water reflects is drawn
};

} // namespace jpog

// The game's render task (SimJP.exe), under AApplication's render task: it draws each picture, which is the sky, the
// park and then the GUI, and what the water reflects before. A movie takes the place of the first two.
//
// Deviation: closing the window ends the game here. In the original, WM_CLOSE only calls
// TRenderD3DInterface::Exit (Update then returns false, which ARenderer::OnUpdate ignores); the
// game quits through its menu (AFrontEndMainMenuState::OnQuitResponse -> TApplication::Destroy).
class ARenderer : public Toshi::TTask
{
	friend struct jpog::RendererPasses;
	JPOG_DECLARE_GAME_CLASS()

public:
	// Before each picture.
	class PreRenderEvent
	{
	};

	ARenderer();
	ARenderer(const ARenderer&) = delete;
	ARenderer& operator=(const ARenderer&) = delete;
	~ARenderer() override;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	bool OnUpdateKernelPaused() override;
	void OnDestroy() override;

	void InitialiseWindow();                          // does nothing
	void LeaveInGameState();                          // when the park is deleted
	void SetLoadingMessage(Toshi::TLString message);  // shows it at once
	void UpdateMovie(float deltaTime);                // the next picture of the movie that is playing
	void RenderSea(Toshi::TTerrainSection* sections); // does nothing: the terrain draws it
	Toshi::TWaterShader* GetWaterShader();            // null
	Toshi::TViewport* GetViewport();                  // of the park
	Toshi::TEmitter<ARenderer, PreRenderEvent>& GetPreRenderEmitter();

	// Objects with a scene of their own, which are drawn on the GUI. Those with a smaller order come first.
	void AddRenderObject(AGUIRenderObject* object, int order);
	void RemoveRenderObject(AGUIRenderObject* object);

	float GetFarClip();
	float SetFarClip(float farClip); // returns the old one
	void SetBackgroundColour(unsigned char red, unsigned char green, unsigned char blue);

	// How long the last two pictures took to draw, in seconds.
	float GetLastRenderTime(); // the older one
	float GetCurrentRenderTime();

	// From a place in the park to one on the GUI's screen; (-100, -100) if it is behind the camera.
	void ConvertToScreenCoords(Toshi::TVector3& position);
	// To pixels, seen from any camera; false if it is too close, too far or behind.
	bool ConvertToScreenCoords(const ACamera* camera, const Toshi::TVector3& position, Toshi::TVector2& screen);
	// The square around a sphere.
	void ConvertBBoxToScreenCoords(const Toshi::TVector3& centre, float radius, float& left, float& top, float& width,
	                               float& height);
	// The line of sight through a pixel.
	void ConvertScreenCoordsToWorldCoords(const ACamera* camera, const Toshi::TVector2& screen, Toshi::TVector3& origin,
	                                      Toshi::TVector3& direction);
	void ConvertScreenCoordsToWorldCoords(const Toshi::TVector3& position, const Toshi::TQuaternion& orientation,
	                                      const Toshi::TVector2& screen, Toshi::TVector3& origin,
	                                      Toshi::TVector3& direction);

	// A small copy of the next picture, without the GUI: wait until it is ready, use it and free it.
	bool RequestScreenCapture(unsigned int width, unsigned int height);
	bool IsScreenCaptureReady();
	bool DidScreenCaptureFail(); // never
	unsigned char* GetScreenCaptureBuffer();
	void FreeScreenCaptureBuffer();

	// Store the display and the graphics settings in the options and back. Quirk `options-resolution`: the
	// "ScreenResolution" option goes through AOptionLogic as a quality level, so only the width
	// is saved, and loading it sets the resolution to that width with no height or depth.
	bool SerialiseOptions(AOptions& options);
	bool DeserialiseOptions(AOptions& options);

	// Nothing uses these.
	static const float ms_fSkyZMax;
	static const float ms_fSkyZMin;
	static const float ms_fMainZMax;
	static const float ms_fMainZMin;
	// The light of what has no lights of its own.
	static const Toshi::TMatrix44 ms_mLightDir;
	static const Toshi::TMatrix44 ms_mLightCol;

private:
	enum MoviePlayerState // our names
	{
		MOVIE_STOPPED,
		MOVIE_PLAYING
	};
	enum CaptureState // our names
	{
		CAPTURE_NONE,
		CAPTURE_REQUESTED,
		CAPTURE_PENDING,
		CAPTURE_READY,
		CAPTURE_FAILED
	};

	virtual void Render(Toshi::TViewport* viewport, Toshi::TViewport::RenderEvent* event);
	virtual void RenderSky(Toshi::TViewport* viewport, Toshi::TViewport::RenderEvent* event);
	void RenderTerrain(bool isReflection); // and what grows and stands on it
	MoviePlayerState RenderMovie(float deltaTime);
	void CheckScreenCapture(Toshi::TRenderInterface* renderer);
	void ThrowPreRenderEvents();
	static bool TSTDCALL RenderHandler(ARenderer* renderer, Toshi::TViewport* viewport,
	                                   Toshi::TViewport::RenderEvent* event);
	static bool TSTDCALL RenderSkyHandler(ARenderer* renderer, Toshi::TViewport* viewport,
	                                      Toshi::TViewport::RenderEvent* event);
	static bool TSTDCALL OnOptionLoad(ARenderer* renderer, AOptions* options, AOptionLoadEvent* event);

	static Toshi::TTerrainSection* ms_pStartOfSectionList; // those that were drawn last, the farthest first

	float m_fLastRenderTime = 0.0f; // the original leaves these two unset
	float m_fCurrentRenderTime = 0.0f;
	Toshi::TViewport* m_pMainViewport = nullptr;
	Toshi::TScene* m_pSkyScene = nullptr;
	Toshi::TViewport* m_pSkyViewport = nullptr;
	float m_fFarClip = 160.0f;
	CaptureState m_eCaptureState = CAPTURE_NONE;
	Toshi::TRenderCapture* m_pCapture = nullptr;
	std::unique_ptr<unsigned char[]> m_pCaptureBuffer;
	unsigned int m_uiCaptureWidth = 0;
	unsigned int m_uiCaptureHeight = 0;
	Toshi::TWaterShader* m_pWaterShader = nullptr;
	Toshi::TListener<ARenderer, Toshi::TViewport, Toshi::TViewport::RenderEvent> m_oRenderListener;
	Toshi::TListener<ARenderer, Toshi::TViewport, Toshi::TViewport::RenderEvent> m_oRenderSkyListener;
	Toshi::TListener<ARenderer, AOptions, AOptionLoadEvent> m_oOptionLoadListener;
	Toshi::TEmitter<ARenderer, PreRenderEvent> m_oPreRenderEmitter{this};
	jpog::RenderObjectList m_oRenderObjects;
};
JPOG_ASSERT_SIZE(ARenderer, 0xA4);

namespace jpog
{

// Of the game's renderer. The original asks g_oTheApp for it (see GameKernel.h).
Toshi::TEmitter<ARenderer, ARenderer::PreRenderEvent>& GetPreRenderEmitter();

} // namespace jpog
