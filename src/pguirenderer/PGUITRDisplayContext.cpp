#include "pguirenderer/PGUITRDisplayContext.h"

#include "pguirenderer/PGUITRFontFactory.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TSpriteShader.h"

#include <cmath>

using namespace Toshi;

namespace
{

constexpr float NEAR_CLIP = -6553.5f;
constexpr int BACK_DEPTH = -15;
constexpr unsigned short DEFAULT_GLYPH = 0x2400; // for characters that the font doesn't have

// Pixels to texture coordinates, which are at the corners of the pixels.
constexpr float PIXEL_CENTRE = -0.5f;

TVector4 ToVector(const TGUIColour& colour)
{
	TVector4 vector;
	colour.Get(vector.w, vector.x, vector.y, vector.z);
	return vector;
}

int Limit(int index, int count)
{
	return index < count ? index : count - 1;
}

// Which quarter around the right, the bottom, the left or the top an angle is in.
int GetQuadrant(float angle)
{
	if (angle >= TMath::PI * 7.0f * 0.25f || angle <= TMath::PI * 0.25f)
		return 0;
	if (angle <= 3.0f * TMath::PI * 0.25f)
		return 1;
	return angle <= 5.0f * TMath::PI * 0.25f ? 2 : 3;
}

float MakePositive(float angle)
{
	return angle < 0.0f ? 2.0f * TMath::PI + angle : angle;
}

float Tan(float angle)
{
	return static_cast<float>(std::tan(static_cast<double>(angle)));
}

// Where a line at the angle meets the edge of a square from -1 to 1.
TVector2 GetEdge(int quadrant, float angle)
{
	switch (quadrant)
	{
	case 0:
		return TVector2(1.0f, Tan(angle));
	case 1:
		return TVector2(-Tan(angle - 0.5f * TMath::PI), 1.0f);
	case 2:
		return TVector2(-1.0f, -Tan(angle - TMath::PI));
	default:
		return TVector2(Tan(angle - 3.0f * TMath::PI * 0.5f), -1.0f);
	}
}

// Where copies of a picture go in one direction.
struct Tiles
{
	Tiles(int size, int tileSize, int offset) : iOffset(offset)
	{
		if (offset < 0)
		{
			iCount = 1;
			iOffset = 0;
			iRest = 0;
			iTileSize = size;
			return;
		}
		iCount = (size - offset) / tileSize;
		iRest = size - offset - tileSize * iCount;
		iTileSize = tileSize < size ? tileSize : size;
	}

	int iOffset; // the size of the part before the first whole one
	int iTileSize;
	int iCount; // of whole ones
	int iRest;  // the size of the part after the last whole one
};

int GetOffset(TGUIAlignment alignment, int size, int tileSize)
{
	const int rest = size % tileSize;
	switch (alignment)
	{
	case ALIGN_CENTRE:
	{
		// A picture is in the middle, not an edge between two.
		const int count = size / tileSize;
		return rest / 2 + (count > 0 && count % 2 == 0 ? tileSize / 2 : 0);
	}
	case ALIGN_END:
		return rest;
	case ALIGN_STRETCH:
		return -1;
	default:
		return 0;
	}
}

} // namespace

JPOG_DEFINE_CLASS(PGUITRDisplayContext, TGUIDisplayContext)

PGUITRDisplayContext::PGUITRDisplayContext()
{
	m_aTransforms[0] = TMatrix44::IDENTITY;
}

PGUITRDisplayContext::~PGUITRDisplayContext()
{
	delete m_pTextureFactory;
	delete m_pFontFactory;
}

void PGUITRDisplayContext::Create(TManagedPtr<TRenderInterface> renderer)
{
	Create(renderer, new PGUITRTextureFactory(), new PGUITRFontFactory());
}

void PGUITRDisplayContext::Create(TManagedPtr<TRenderInterface> renderer, PGUITRTextureFactory* textures,
                                  PGUITRFontFactory* fonts)
{
	m_pTextureFactory = textures;
	m_pFontFactory = fonts;
	m_oRenderer = renderer;
	Create();
}

void PGUITRDisplayContext::Create()
{
	m_pTextureFactory->Create(this);
	m_pFontFactory->Create(this);
	m_pRoot = m_oRenderer->CreateResource(&TNullResource::m_sClass, "GUIRoot", nullptr);
	TResource* shaders = m_oRenderer->GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS);
	m_pShader = static_cast<TSpriteShader*>(m_oRenderer->FindResource("SHSPRITE", shaders));
}

void PGUITRDisplayContext::BeginScene()
{
	TRenderContext* context = m_oRenderer->GetCurrentRenderContext();
	context->SetProjType(TRenderContext::PROJTYPE_ORTHOGRAPHIC);
	context->SetProjectionParameters({0.0f, 0.0f, m_fScaleX, m_fScaleY, NEAR_CLIP, 0.0f});
	context->Update();
	context->SetModelViewMatrix(TMatrix44::IDENTITY);

	m_aTransforms[Limit(m_iTransform, MAX_TRANSFORMS)] = TMatrix44::IDENTITY;
	m_aModulateColours[Limit(m_iModulateColour, MAX_COLOURS)] = TGUIColour();
	m_aAdditiveColours[Limit(m_iAdditiveColour, MAX_COLOURS)] = TGUIColour(0, TGUIColour::FORMAT_ARGB);
	m_pShader->SetMaterial(nullptr);
	m_pShader->BeginMeshGeneration();
	m_iDepth = BACK_DEPTH;
}

void PGUITRDisplayContext::EndScene()
{
	m_pShader->EndMeshGeneration();
	m_oRenderer->FlushShaders();
}

void PGUITRDisplayContext::BeginPostpone()
{
}

void PGUITRDisplayContext::EndPostpone()
{
}

void PGUITRDisplayContext::DrawPostpone()
{
}

// The stacks below keep counting when they are full. The original then takes the values from beyond their ends.
void PGUITRDisplayContext::PushRotation(float angle, int x, int y)
{
	TMatrix44 matrix = m_aTransforms[Limit(m_iTransform, MAX_TRANSFORMS)];
	const TGUIRectangle& clip = m_aClips[Limit(m_iClip, MAX_CLIPS)];
	const float centreX = static_cast<float>(clip.iX + x);
	const float centreY = static_cast<float>(clip.iY + y);
	matrix.Translate(centreX, centreY, 0.0f);
	matrix.RotateZ(angle);
	matrix.Translate(-centreX, -centreY, 0.0f);
	if (++m_iTransform < MAX_TRANSFORMS)
		m_aTransforms[m_iTransform] = matrix;
	m_pShader->SetTransform(m_aTransforms[Limit(m_iTransform, MAX_TRANSFORMS)]);
}

void PGUITRDisplayContext::PushScale(float x, float y)
{
	TMatrix44 matrix = m_aTransforms[Limit(m_iTransform, MAX_TRANSFORMS)];
	matrix.Scale(x, y, 1.0f);
	if (++m_iTransform < MAX_TRANSFORMS)
		m_aTransforms[m_iTransform] = matrix;
	m_pShader->SetTransform(m_aTransforms[Limit(m_iTransform, MAX_TRANSFORMS)]);
}

void PGUITRDisplayContext::PopTransform()
{
	if (m_iTransform > 0)
		--m_iTransform;
	m_pShader->SetTransform(m_aTransforms[Limit(m_iTransform, MAX_TRANSFORMS)]);
}

void PGUITRDisplayContext::PushModulateColour(const TGUIColour& colour)
{
	if (++m_iModulateColour < MAX_COLOURS)
		m_aModulateColours[m_iModulateColour] = colour;
	m_pShader->SetColourScale(ToVector(colour));
}

void PGUITRDisplayContext::PopModulateColour()
{
	if (m_iModulateColour > 0)
		--m_iModulateColour;
	m_pShader->SetColourScale(ToVector(m_aModulateColours[Limit(m_iModulateColour, MAX_COLOURS)]));
}

void PGUITRDisplayContext::PushAdditiveColour(const TGUIColour& colour)
{
	if (++m_iAdditiveColour < MAX_COLOURS)
		m_aAdditiveColours[m_iAdditiveColour] = colour;
	m_pShader->SetColourOffset(ToVector(colour));
}

void PGUITRDisplayContext::PopAdditiveColour()
{
	if (m_iAdditiveColour > 0)
		--m_iAdditiveColour;
	m_pShader->SetColourOffset(ToVector(m_aAdditiveColours[Limit(m_iAdditiveColour, MAX_COLOURS)]));
}

void PGUITRDisplayContext::DrawLine(int x0, int y0, int x1, int y1, const TGUIColour& colour)
{
	const TGUIRectangle& clip = m_aClips[Limit(m_iClip, MAX_CLIPS)];
	m_pShader->SetColour(colour);
	m_pShader->RenderLine(TVector2(static_cast<float>(x0) + PIXEL_CENTRE + static_cast<float>(clip.iX),
	                               static_cast<float>(y0) + PIXEL_CENTRE + static_cast<float>(clip.iY)),
	                      TVector2(static_cast<float>(x1) + PIXEL_CENTRE + static_cast<float>(clip.iX),
	                               static_cast<float>(y1) + PIXEL_CENTRE + static_cast<float>(clip.iY)),
	                      static_cast<float>(m_iDepth));
	--m_iDepth;
}

void PGUITRDisplayContext::Imp_DrawOutlineRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour)
{
	const TGUIRectangle& clip = m_aClips[Limit(m_iClip, MAX_CLIPS)];
	m_pShader->SetColour(colour);
	m_pShader->RenderOutline(TVector2(static_cast<float>(x0) + PIXEL_CENTRE + static_cast<float>(clip.iX),
	                                  static_cast<float>(y0) + PIXEL_CENTRE + static_cast<float>(clip.iY)),
	                         TVector2(static_cast<float>(x1) + PIXEL_CENTRE + static_cast<float>(clip.iX),
	                                  static_cast<float>(y1) + PIXEL_CENTRE + static_cast<float>(clip.iY)),
	                         static_cast<float>(m_iDepth));
	--m_iDepth;
}

void PGUITRDisplayContext::Imp_DrawFilledRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour)
{
	const TGUIRectangle& clip = m_aClips[Limit(m_iClip, MAX_CLIPS)];
	m_pShader->SetColour(colour);
	m_pShader->RenderFilledRectangle(TVector2(static_cast<float>(x0) + PIXEL_CENTRE + static_cast<float>(clip.iX),
	                                          static_cast<float>(y0) + PIXEL_CENTRE + static_cast<float>(clip.iY)),
	                                 TVector2(static_cast<float>(x1) + PIXEL_CENTRE + static_cast<float>(clip.iX),
	                                          static_cast<float>(y1) + PIXEL_CENTRE + static_cast<float>(clip.iY)),
	                                 static_cast<float>(m_iDepth));
	--m_iDepth;
}

void PGUITRDisplayContext::DrawLabel(const TGUIRectangle* rectangle, const TGUIFont* font, const TGUIColour& colour,
                                     const TWString& text, bool)
{
	const TGUIFontGlyph* unknown = font->GetGlyph(DEFAULT_GLYPH);
	const float z = static_cast<float>(m_iDepth - 1);
	int x = rectangle->iX;
	for (int i = 0; i < text.Length(); ++i)
	{
		const unsigned short character = text[i];
		const TGUIFontGlyph* glyph = font->IsCharacterDefined(character)        ? font->GetGlyph(character)
		                             : character == u'\r' || character == u'\n' ? nullptr
		                                                                        : unknown;
		if (glyph == nullptr)
			continue;
		const int width = glyph->GetWidth();
		const int height = glyph->GetHeight();
		// The original reads beyond the textures if there is none.
		if (m_pTextureFactory->IsTextureIDValid(glyph->GetTexture()))
		{
			PGUITRTextureFactory::Texture* texture = m_pTextureFactory->GetTexture(glyph->GetTexture());
			const float scaleU = 1.0f / static_cast<float>(texture->GetWidth());
			const float scaleV = 1.0f / static_cast<float>(texture->GetHeight());
			const float x0 = static_cast<float>(x);
			const float y0 = static_cast<float>(font->GetFontHeight()) + static_cast<float>(rectangle->iY) -
			                 static_cast<float>(height) + static_cast<float>(glyph->GetBaseline());
			InsertRectIntoMesh(texture, colour, x0, y0, static_cast<float>(width) + x0, static_cast<float>(height) + y0,
			                   z, static_cast<float>(glyph->GetX()) * scaleU,
			                   static_cast<float>(glyph->GetY()) * scaleV,
			                   static_cast<float>(glyph->GetX() + 1 + width) * scaleU,
			                   static_cast<float>(glyph->GetY() + 1 + height) * scaleV, STRIP_RIGHT);
		}
		x += width + font->GetSpacing() + glyph->GetKerningLeft() + glyph->GetKerningRight();
	}
	m_iDepth -= 2;
}

void PGUITRDisplayContext::DrawLabel(const TGUIRectangle* rectangle, const TGUIFont* font, const TGUIColour& colour,
                                     const TLString& text)
{
	DrawLabel(rectangle, font, colour, text.GetLocalisedString(), text.IsTemporary());
}

void PGUITRDisplayContext::DrawLabel(const TGUIRectangle* rectangle, const TGUIFont* font, const TGUIColour& colour,
                                     const TLString& text, const TGUIRectangle* offset)
{
	const TWString& string = text.GetLocalisedString();
	const TGUIFontGlyph* unknown = font->GetGlyph(DEFAULT_GLYPH);
	const float z = static_cast<float>(m_iDepth - 1);
	int x = rectangle->iX;
	for (int i = 0; i < string.Length(); ++i)
	{
		const unsigned short character = string[i];
		const TGUIFontGlyph* glyph = font->IsCharacterDefined(character)        ? font->GetGlyph(character)
		                             : character == u'\r' || character == u'\n' ? nullptr
		                                                                        : unknown;
		if (glyph == nullptr)
			continue;
		const int width = glyph->GetWidth();
		const int height = glyph->GetHeight();
		if (m_pTextureFactory->IsTextureIDValid(glyph->GetTexture()))
		{
			PGUITRTextureFactory::Texture* texture = m_pTextureFactory->GetTexture(glyph->GetTexture());
			const float scaleU = 1.0f / static_cast<float>(texture->GetWidth());
			const float scaleV = 1.0f / static_cast<float>(texture->GetHeight());
			const float x0 = static_cast<float>(x) + static_cast<float>(offset->iX);
			const float y0 = static_cast<float>(offset->iY + font->GetFontHeight()) +
			                 static_cast<float>(rectangle->iY) - static_cast<float>(height) +
			                 static_cast<float>(glyph->GetBaseline());
			const float x1 = static_cast<float>(width) + static_cast<float>(offset->iWidth) + static_cast<float>(x) +
			                 static_cast<float>(offset->iX);
			const float y1 = static_cast<float>(offset->iHeight) + static_cast<float>(height) + y0;
			InsertRectIntoMesh(texture, colour, x0, y0, x1, y1, z, static_cast<float>(glyph->GetX()) * scaleU,
			                   static_cast<float>(glyph->GetY()) * scaleV,
			                   static_cast<float>(glyph->GetX() + 1 + width) * scaleU,
			                   static_cast<float>(glyph->GetY() + 1 + height) * scaleV, STRIP_RIGHT);
		}
		x += width + font->GetSpacing() + glyph->GetKerningLeft() + glyph->GetKerningRight();
	}
	m_iDepth -= 2;
}

// The picture is a square around the middle, cut into one triangle for each edge the pie touches.
void PGUITRDisplayContext::DrawTexturePie(const TGUITextureSection* section, const TGUIColour& colour, int x, int y,
                                          float start, float end)
{
	TMath::NormaliseAngle(start);
	TMath::NormaliseAngle(end);
	start = MakePositive(start);
	end = MakePositive(end);
	const int startQuadrant = GetQuadrant(start);
	int endQuadrant = GetQuadrant(end);
	if (end < start)
		endQuadrant += 4;
	if (!m_pTextureFactory->IsTextureIDValid(section->GetTexture()))
		return;
	PGUITRTextureFactory::Texture* texture = m_pTextureFactory->GetTexture(section->GetTexture());
	unsigned short textureX, textureY, width, height;
	section->GetBBox(textureX, textureY, width, height, m_fCurrentTime);

	m_pShader->SetColour(colour);
	m_pShader->SetMaterial(texture->GetMaterial());
	const TGUIRectangle& clip = m_aClips[Limit(m_iClip, MAX_CLIPS)];
	const float centreX = static_cast<float>(x) + PIXEL_CENTRE + static_cast<float>(clip.iX);
	const float centreY = static_cast<float>(y) + PIXEL_CENTRE + static_cast<float>(clip.iY);
	const float radiusX = static_cast<float>(width) * 0.5f;
	const float radiusY = static_cast<float>(height) * 0.5f;
	const float centreU = radiusX + static_cast<float>(textureX);
	const float centreV = radiusY + static_cast<float>(textureY);
	const float scaleU = 1.0f / static_cast<float>(texture->GetWidth());
	const float scaleV = 1.0f / static_cast<float>(texture->GetHeight());
	const float z = static_cast<float>(m_iDepth);
	const auto drawSlice = [&](int quadrant, float from, float to)
	{
		const TVector2 first = GetEdge(quadrant, MakePositive(to));
		const TVector2 second = GetEdge(quadrant, MakePositive(from));
		m_pShader->RenderTexturedTriangle(
		    centreX, centreY, first.x * radiusX + centreX, first.y * radiusY + centreY, second.x * radiusX + centreX,
		    second.y * radiusY + centreY, z, centreU * scaleU, centreV * scaleV, (first.x * radiusX + centreU) * scaleU,
		    (first.y * radiusY + centreV) * scaleV, (second.x * radiusX + centreU) * scaleU,
		    (second.y * radiusY + centreV) * scaleV);
	};
	// An odd number of eighths of a circle.
	const auto getCorner = [](int eighths) { return static_cast<float>(eighths) * TMath::PI * 0.25f; };

	if (endQuadrant == startQuadrant)
	{
		// The whole turn changes nothing but the rounding.
		drawSlice(startQuadrant, start, startQuadrant == 0 ? 2.0f * TMath::PI + end : end);
	}
	else
	{
		drawSlice(startQuadrant, start, getCorner(startQuadrant * 2 + 1));
		const int last = endQuadrant % 4;
		drawSlice(last, getCorner(last * 2 - 1), end);
		for (int i = startQuadrant + 1; i < endQuadrant; ++i)
		{
			// The tangent makes the same triangle of the next quarter, but the other way round.
			const int quadrant = i % 4;
			drawSlice(quadrant, getCorner(quadrant * 2 + 1), getCorner(quadrant * 2 + 3));
		}
	}
	--m_iDepth;
}

void PGUITRDisplayContext::InsertRectIntoMesh(PGUITRTextureFactory::Texture* texture, const TGUIColour& colour,
                                              float x0, float y0, float x1, float y1, float z, float u0, float v0,
                                              float u1, float v1, StripDirection)
{
	const TGUIRectangle& clip = m_aClips[Limit(m_iClip, MAX_CLIPS)];
	const float clipX = static_cast<float>(clip.iX);
	const float clipY = static_cast<float>(clip.iY);
	m_pShader->SetColour(colour);
	m_pShader->SetMaterial(texture->GetMaterial());
	m_pShader->RenderTexturedRectangle(x0 + PIXEL_CENTRE + clipX, y0 + PIXEL_CENTRE + clipY, x1 + PIXEL_CENTRE + clipX,
	                                   y1 + PIXEL_CENTRE + clipY, z, u0, v0, u1, v1);
}

void PGUITRDisplayContext::FollowRectIntoMesh(PGUITRTextureFactory::Texture* texture, const TGUIColour& colour,
                                              float x0, float y0, float x1, float y1, float z, float u0, float v0,
                                              float u1, float v1, StripDirection direction)
{
	InsertRectIntoMesh(texture, colour, x0, y0, x1, y1, z, u0, v0, u1, v1, direction);
}

void PGUITRDisplayContext::Imp_DrawTextureSection(const TGUITextureSection* section, const TGUIColour& colour, int x,
                                                  int y, int width, int height, TGUIAlignment alignX,
                                                  TGUIAlignment alignY)
{
	unsigned short textureX, textureY, tileWidth, tileHeight;
	section->GetBBox(textureX, textureY, tileWidth, tileHeight, m_fCurrentTime);
	// The original divides by 0.
	if (tileWidth == 0 || tileHeight == 0)
		return;
	RenderTexture(section, colour, x, y, width, height, GetOffset(alignX, width, tileWidth),
	              GetOffset(alignY, height, tileHeight));
	--m_iDepth;
}

void PGUITRDisplayContext::RenderTexture(const TGUITextureSection* section, const TGUIColour& colour, int x, int y,
                                         int width, int height, int offsetX, int offsetY)
{
	if (section == nullptr)
		return;
	unsigned short textureX, textureY, tileWidth, tileHeight;
	section->GetBBox(textureX, textureY, tileWidth, tileHeight, m_fCurrentTime);
	if (tileWidth == 0 || tileHeight == 0 || !m_pTextureFactory->IsTextureIDValid(section->GetTexture()))
		return;
	if (width % tileWidth != 0 || height % tileHeight != 0)
	{
		RenderComplex(section, colour, x, y, width, height, offsetX, offsetY);
		return;
	}

	PGUITRTextureFactory::Texture* texture = m_pTextureFactory->GetTexture(section->GetTexture());
	const float scaleU = 1.0f / static_cast<float>(texture->GetWidth());
	const float scaleV = 1.0f / static_cast<float>(texture->GetHeight());
	float u0 = static_cast<float>(textureX) * scaleU;
	float v0 = static_cast<float>(textureY) * scaleV;
	float u1 = static_cast<float>(textureX + tileWidth) * scaleU;
	float v1 = static_cast<float>(textureY + tileHeight) * scaleV;
	MirrorUV(u0, v0, u1, v1, section->GetMirrorX(), section->GetMirrorY());

	const int columns = offsetX == -1 ? 1 : width / tileWidth;
	const int rows = offsetY == -1 ? 1 : height / tileHeight;
	const int stepX = offsetX == -1 ? width : tileWidth;
	const int stepY = offsetY == -1 ? height : tileHeight;
	const float z = static_cast<float>(m_iDepth);
	const auto draw = [&](int column, int row, StripDirection direction)
	{
		const int left = x + column * stepX;
		const int top = y + row * stepY;
		InsertRectIntoMesh(texture, colour, static_cast<float>(left), static_cast<float>(top),
		                   static_cast<float>(left + stepX), static_cast<float>(top + stepY), z, u0, v0, u1, v1,
		                   direction);
	};
	if (columns < rows)
	{
		for (int column = 0; column < columns; ++column)
		{
			for (int row = 0; row < rows; ++row)
				draw(column, row, STRIP_DOWN);
		}
		return;
	}
	for (int row = 0; row < rows; ++row)
	{
		for (int column = 0; column < columns; ++column)
			draw(column, row, STRIP_RIGHT);
	}
}

void PGUITRDisplayContext::RenderComplex(const TGUITextureSection* section, const TGUIColour& colour, int x, int y,
                                         int width, int height, int offsetX, int offsetY)
{
	if (!m_pTextureFactory->IsTextureIDValid(section->GetTexture()))
		return;
	PGUITRTextureFactory::Texture* texture = m_pTextureFactory->GetTexture(section->GetTexture());
	unsigned short textureX, textureY, tileWidth, tileHeight;
	section->GetBBox(textureX, textureY, tileWidth, tileHeight, m_fCurrentTime);
	if (tileWidth == 0 || tileHeight == 0)
		return;

	const float scaleU = 1.0f / static_cast<float>(texture->GetWidth());
	const float scaleV = 1.0f / static_cast<float>(texture->GetHeight());
	const float z = static_cast<float>(m_iDepth);
	const Tiles across(width, tileWidth, offsetX);
	const Tiles down(height, tileHeight, offsetY);
	const int right = x + width - across.iRest; // where the parts at the end begin
	const int bottom = y + height - down.iRest;
	// The parts of the picture.
	const int textureRight = textureX + tileWidth;
	const int textureBottom = textureY + tileHeight;

	struct Rectangle
	{
		int iLeft, iTop, iRight, iBottom;
	};
	const auto draw = [&](const Rectangle& target, const Rectangle& source, StripDirection direction)
	{
		float u0 = static_cast<float>(source.iLeft) * scaleU;
		float v0 = static_cast<float>(source.iTop) * scaleV;
		float u1 = static_cast<float>(source.iRight) * scaleU;
		float v1 = static_cast<float>(source.iBottom) * scaleV;
		MirrorUV(u0, v0, u1, v1, section->GetMirrorX(), section->GetMirrorY());
		InsertRectIntoMesh(texture, colour, static_cast<float>(target.iLeft), static_cast<float>(target.iTop),
		                   static_cast<float>(target.iRight), static_cast<float>(target.iBottom), z, u0, v0, u1, v1,
		                   direction);
	};
	// Whole pictures one after another. There is always one, which may be cut off at `end`.
	const auto drawColumn = [&](int left, int columnWidth, const Rectangle& source)
	{
		int top = y + down.iOffset;
		int end = top + down.iTileSize < bottom ? top + down.iTileSize : bottom;
		draw({left, top, left + columnWidth, end}, source, STRIP_DOWN);
		for (int row = 1; row < down.iCount; ++row)
		{
			top += down.iTileSize;
			end += down.iTileSize;
			draw({left, top, left + columnWidth, end}, source, STRIP_DOWN);
		}
	};
	const auto drawRow = [&](int top, int rowHeight, const Rectangle& source)
	{
		int left = x + across.iOffset;
		int end = left + across.iTileSize < right ? left + across.iTileSize : right;
		draw({left, top, end, top + rowHeight}, source, STRIP_RIGHT);
		for (int column = 1; column < across.iCount; ++column)
		{
			left += across.iTileSize;
			end += across.iTileSize;
			draw({left, top, end, top + rowHeight}, source, STRIP_RIGHT);
		}
	};

	// The whole pictures in the middle.
	const auto drawWhole = [&](int column, int row, StripDirection direction)
	{
		const int left = x + across.iOffset + column * across.iTileSize;
		const int top = y + down.iOffset + row * down.iTileSize;
		draw({left, top, left + across.iTileSize, top + down.iTileSize},
		     {textureX, textureY, textureRight, textureBottom}, direction);
	};
	if (across.iCount < down.iCount)
	{
		for (int column = 0; column < across.iCount; ++column)
		{
			for (int row = 0; row < down.iCount; ++row)
				drawWhole(column, row, STRIP_DOWN);
		}
	}
	else
	{
		for (int row = 0; row < down.iCount; ++row)
		{
			for (int column = 0; column < across.iCount; ++column)
				drawWhole(column, row, STRIP_RIGHT);
		}
	}

	// The edges. Quirk `gui-edge-height`: the one on the right has the wrong height of the picture if it is stretched,
	// as the original.
	if (across.iOffset > 0)
		drawColumn(x, across.iOffset, {textureRight - across.iOffset, textureY, textureRight, textureBottom});
	if (across.iRest > 0)
		drawColumn(right, across.iRest, {textureX, textureY, textureX + across.iRest, textureY + down.iTileSize});
	if (down.iOffset > 0)
		drawRow(y, down.iOffset, {textureX, textureBottom - down.iOffset, textureRight, textureBottom});
	if (down.iRest > 0)
		drawRow(bottom, down.iRest, {textureX, textureY, textureRight, textureY + down.iRest});

	// The corners.
	if (across.iOffset > 0 && down.iOffset > 0)
	{
		draw({x, y, x + across.iOffset, y + down.iOffset},
		     {textureRight - across.iOffset, textureBottom - down.iOffset, textureRight, textureBottom}, STRIP_RIGHT);
	}
	if (across.iOffset > 0 && down.iRest > 0)
	{
		draw({x, bottom, x + across.iOffset, y + height},
		     {textureRight - across.iOffset, textureY, textureRight, textureY + down.iRest}, STRIP_RIGHT);
	}
	if (across.iRest > 0 && down.iRest > 0)
	{
		draw({right, bottom, x + width, y + height},
		     {textureX, textureY, textureX + across.iRest, textureY + down.iRest}, STRIP_RIGHT);
	}
	if (across.iRest > 0 && down.iOffset > 0)
	{
		draw({right, y, x + width, y + down.iOffset},
		     {textureX, textureBottom - down.iOffset, textureX + across.iRest, textureBottom}, STRIP_RIGHT);
	}
}

void PGUITRDisplayContext::MirrorUV(float& u0, float& v0, float& u1, float& v1, bool mirrorX, bool mirrorY)
{
	if (mirrorX)
	{
		const float u = u0;
		u0 = u1;
		u1 = u;
	}
	if (mirrorY)
	{
		const float v = v0;
		v0 = v1;
		v1 = v;
	}
}

float PGUITRDisplayContext::GetBackDepth()
{
	return static_cast<float>(BACK_DEPTH);
}

float PGUITRDisplayContext::GetFrontDepth()
{
	return -6551.5f;
}

float PGUITRDisplayContext::GetDepthIncrement()
{
	return -1.0f;
}

TRenderInterface* PGUITRDisplayContext::GetRenderInterface() const
{
	return m_oRenderer.Get();
}

TSpriteShader* PGUITRDisplayContext::GetShader() const
{
	return m_pShader;
}

PGUITRTextureFactory* PGUITRDisplayContext::GetTextureFactory()
{
	return m_pTextureFactory;
}

PGUITRFontFactory* PGUITRDisplayContext::GetFontFactory()
{
	return m_pFontFactory;
}

float PGUITRDisplayContext::GetScaleX() const
{
	return m_fScaleX;
}

float PGUITRDisplayContext::GetScaleY() const
{
	return m_fScaleY;
}

void PGUITRDisplayContext::SetScaleX(float scale)
{
	m_fScaleX = scale;
}

void PGUITRDisplayContext::SetScaleY(float scale)
{
	m_fScaleY = scale;
}
