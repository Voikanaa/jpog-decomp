#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/render/TResource.h"

// The sprite shader, which draws the GUI, pictures and movies (TSpriteShaderHAL in
// TSpriteShaderD3D.dll). Declarations only; the virtual order matches the original vtables
// (symbols/vtables.csv). UnknownN slots have no name in the original.
namespace Toshi
{

class TTextureResource;
class TVector2;

class TGUIColour
{
public:
	unsigned int m_uiARGB;
};

class TMaterial : public TResource
{
public:
	virtual void PreRender();
	virtual void PostRender();

private:
	unsigned char m_aUnknown30[0x10];
};

class TSpriteMaterial : public TMaterial
{
public:
	static constexpr int BLEND_OPAQUE = 6; // our name

	virtual void SetBlendMode(int mode) = 0; // our names, as the slots have none
	virtual int GetBlendMode() = 0;

	TTextureResource* m_pTexture; // the game writes it directly
};

JPOG_ASSERT_SIZE(TSpriteMaterial, 0x44); // up to the last member we use

class TSpriteShader : public TShader
{
public:
	enum BlendMode : int;
	enum BlendOp : int;
	enum CompareFunction : int;

	virtual TSpriteMaterial* CreateMaterial(const char* name) = 0;
	virtual class TSpriteMesh* CreateMesh13(int a, int& b) = 0;    // overloads of CreateMesh, numbered to keep
	virtual class TSpriteMesh* CreateMesh14(const char* name) = 0; // the compiler from reordering them
	virtual void SetAlphaTestEnabled(bool enable) = 0;
	virtual void SetAlphaBlendEnabled(bool enable) = 0;
	virtual void SetDepthWriteEnabled(bool enable) = 0;
	virtual void SetDepthReadEnabled(bool enable) = 0;
	virtual void SetClipEnabled(bool enable) = 0;
	virtual void Unknown20() = 0;
	virtual void SetAlphaTest(CompareFunction function, float reference) = 0;
	virtual void SetAlphaBlendMode(BlendMode source, BlendMode destination) = 0;
	virtual void SetAlphaBlendOp(BlendOp op) = 0;
	virtual void SetDepthTest(CompareFunction function) = 0;
	virtual void SetMaterial(TSpriteMaterial* material) = 0;
	virtual void SetColour(const TGUIColour& colour) = 0;
	virtual void SetFont(class TGUIFont* font) = 0;
	virtual void SetClip(TVector2 min, TVector2 max) = 0;
	virtual void Unknown29() = 0;
	virtual void Unknown30() = 0;
	virtual void Unknown31() = 0;
	virtual void Unknown32() = 0;
	virtual void Unknown33() = 0;
	virtual void RenderRectangle(const TVector2& a, const TVector2& b, const TVector2& c, const TVector2& d,
	                             float z) = 0;
	// Our name: the slot has none. Draws the material from (x0, y0) to (x1, y1) in screen pixels.
	virtual void RenderTexturedRectangle(float x0, float y0, float x1, float y1, float z, float u0, float v0, float u1,
	                                     float v1) = 0;
};

} // namespace Toshi
