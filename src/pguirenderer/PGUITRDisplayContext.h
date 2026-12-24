#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "pguirenderer/PGUITRTextureFactory.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TRenderInterface.h"

class PGUITRFontFactory;

// Draws the GUI with the sprite shader (PGUIRenderer.dll).
class PGUITRDisplayContext final : public Toshi::TGUIDisplayContext
{
public:
	// Which way a row of rectangles goes. Nothing uses it.
	enum StripDirection : int
	{
		STRIP_RIGHT, // our names
		STRIP_DOWN,
	};

	PGUITRDisplayContext();
	~PGUITRDisplayContext() override;
	// Makes its own factories.
	void Create(Toshi::TManagedPtr<Toshi::TRenderInterface> renderer);
	// Owns the factories from now on.
	void Create(Toshi::TManagedPtr<Toshi::TRenderInterface> renderer, PGUITRTextureFactory* textures,
	            PGUITRFontFactory* fonts);

	Toshi::TClass& GetClass() const override;
	void PushRotation(float angle, int x, int y) override;
	using TGUIDisplayContext::PushRotation;
	void PushScale(float x, float y) override;
	void PopTransform() override;
	void PushModulateColour(const Toshi::TGUIColour& colour) override;
	void PopModulateColour() override;
	void PushAdditiveColour(const Toshi::TGUIColour& colour) override;
	void PopAdditiveColour() override;
	void BeginScene() override;
	void EndScene() override;
	// These three do nothing.
	void BeginPostpone() override;
	void EndPostpone() override;
	void DrawPostpone() override;
	void DrawLine(int x0, int y0, int x1, int y1, const Toshi::TGUIColour& colour) override;
	void DrawTexturePie(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour& colour, int x, int y,
	                    float start, float end) override;
	void DrawLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font, const Toshi::TGUIColour& colour,
	               const Toshi::TWString& text, bool temporary) override;
	void DrawLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font, const Toshi::TGUIColour& colour,
	               const Toshi::TLString& text) override;
	void DrawLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font, const Toshi::TGUIColour& colour,
	               const Toshi::TLString& text, const Toshi::TGUIRectangle* offset) override;

protected:
	void Imp_DrawTextureSection(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour& colour, int x, int y,
	                            int width, int height, Toshi::TGUIAlignment alignX,
	                            Toshi::TGUIAlignment alignY) override;
	void Imp_DrawFilledRectangle(int x0, int y0, int x1, int y1, const Toshi::TGUIColour& colour) override;
	void Imp_DrawOutlineRectangle(int x0, int y0, int x1, int y1, const Toshi::TGUIColour& colour) override;

public:
	// Everything drawn is a bit nearer than what was drawn before it.
	virtual float GetBackDepth();
	virtual float GetFrontDepth();
	virtual float GetDepthIncrement();

	// Both draw one rectangle in the current clip rectangle.
	void InsertRectIntoMesh(PGUITRTextureFactory::Texture* texture, const Toshi::TGUIColour& colour, float x0, float y0,
	                        float x1, float y1, float z, float u0, float v0, float u1, float v1,
	                        StripDirection direction);
	void FollowRectIntoMesh(PGUITRTextureFactory::Texture* texture, const Toshi::TGUIColour& colour, float x0, float y0,
	                        float x1, float y1, float z, float u0, float v0, float u1, float v1,
	                        StripDirection direction);

	Toshi::TRenderInterface* GetRenderInterface() const;
	Toshi::TSpriteShader* GetShader() const;
	PGUITRTextureFactory* GetTextureFactory();
	PGUITRFontFactory* GetFontFactory();
	// Pixels of the viewport for one of the screen.
	float GetScaleX() const;
	float GetScaleY() const;
	void SetScaleX(float scale);
	void SetScaleY(float scale);

	PGUIRENDERER_DATA static Toshi::TClass m_sClass;

protected:
	// Fills a rectangle with copies of the picture. The first whole one is at the offset; -1 stretches the picture.
	void RenderTexture(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour& colour, int x, int y,
	                   int width, int height, int offsetX, int offsetY);
	// The same if the pictures at the edges aren't whole.
	void RenderComplex(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour& colour, int x, int y,
	                   int width, int height, int offsetX, int offsetY);
	void MirrorUV(float& u0, float& v0, float& u1, float& v1, bool mirrorX, bool mirrorY);

private:
	static constexpr int MAX_TRANSFORMS = 32;
	static constexpr int MAX_COLOURS = 16;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void Create();

	Toshi::TManagedPtr<Toshi::TRenderInterface> m_oRenderer;
	PGUITRTextureFactory* m_pTextureFactory = nullptr;
	PGUITRFontFactory* m_pFontFactory = nullptr;
	Toshi::TSpriteShader* m_pShader = nullptr;
	Toshi::TResource* m_pRoot = nullptr;
	float m_fScaleX = 1.0f;
	float m_fScaleY = 1.0f;
	int m_iTransform = 0;
	Toshi::TMatrix44 m_aTransforms[MAX_TRANSFORMS];
	int m_iModulateColour = 0;
	Toshi::TGUIColour m_aModulateColours[MAX_COLOURS];
	int m_iAdditiveColour = 0;
	Toshi::TGUIColour m_aAdditiveColours[MAX_COLOURS];
	int m_iDepth = 0;
};

JPOG_ASSERT_SIZE(PGUITRDisplayContext, 0xABC);
