#include "toshi/renderd3d/DebugText.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

namespace jpog
{

namespace
{

constexpr int TEXTURE_SIZE = 256;
constexpr int FIRST_CHARACTER = ' ';
constexpr int LAST_CHARACTER = '~';
constexpr int FONT_POINTS = 10;
constexpr int LINE_HEIGHT = 11;
constexpr std::size_t HEADER_SIZE = offsetof(Toshi::TDebugText::String, szText);

struct Vertex
{
	float fX, fY, fZ, fReciprocalW;
	D3DCOLOR uiColour;
	float fU, fV;
};
constexpr DWORD VERTEX_FORMAT = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

class DebugText final : public Toshi::TDebugText
{
public:
	explicit DebugText(Toshi::TRenderD3DInterface& renderer)
	{
		m_pRenderer = &renderer;
		m_uiBufferSize = sizeof(m_aBuffer);
		m_pBufferEnd = m_aBuffer;
	}

	void Clear() override { m_pBufferEnd = m_aBuffer; }

	void Destroy() override
	{
		if (m_pTexture != nullptr)
			m_pTexture->Release();
		m_pTexture = nullptr;
		TDebugText::Destroy();
	}

	void Render() override
	{
		auto* renderer = static_cast<Toshi::TRenderD3DInterface*>(m_pRenderer);
		// The font is made when text is drawn for the first time.
		if (m_pBufferEnd != m_aBuffer && !renderer->IsDeviceLost() &&
		    (m_pTexture != nullptr || CreateFontTexture(renderer->GetD3DDevice())))
			Draw(renderer->GetD3DDevice());
		Clear();
	}

	String* CreateString(unsigned short length) override
	{
		// The original forgets the header, so that the last string can be written over the end.
		const std::size_t used = static_cast<std::size_t>(m_pBufferEnd - m_aBuffer);
		if (used + HEADER_SIZE + length > m_uiBufferSize)
			return nullptr;
		auto* string = reinterpret_cast<String*>(m_pBufferEnd);
		m_pBufferEnd += HEADER_SIZE + length;
		return string;
	}

private:
	struct Glyph
	{
		int iX, iY, iWidth;
	};

	// Lets Windows write the characters to a bitmap and copies it.
	bool CreateFontTexture(IDirect3DDevice8* device)
	{
		BITMAPINFO info = {};
		info.bmiHeader.biSize = sizeof(info.bmiHeader);
		info.bmiHeader.biWidth = TEXTURE_SIZE;
		info.bmiHeader.biHeight = -TEXTURE_SIZE; // from the top
		info.bmiHeader.biPlanes = 1;
		info.bmiHeader.biBitCount = 32;
		HDC dc = CreateCompatibleDC(nullptr);
		void* bits = nullptr;
		HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
		HFONT font = CreateFontA(-MulDiv(FONT_POINTS, GetDeviceCaps(dc, LOGPIXELSY), 72), 0, 0, 0, FW_NORMAL, FALSE,
		                         FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		                         ANTIALIASED_QUALITY, VARIABLE_PITCH, "Arial");
		bool created = false;
		if (bitmap != nullptr && font != nullptr)
		{
			HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
			HGDIOBJ oldFont = SelectObject(dc, font);
			SetTextColor(dc, RGB(255, 255, 255));
			SetBkColor(dc, RGB(0, 0, 0));
			WriteCharacters(dc);
			GdiFlush();
			created = CopyToTexture(device, static_cast<const std::uint32_t*>(bits));
			SelectObject(dc, oldFont);
			SelectObject(dc, oldBitmap);
		}
		DeleteObject(font);
		DeleteObject(bitmap);
		DeleteDC(dc);
		return created;
	}

	void WriteCharacters(HDC dc)
	{
		int x = 0;
		int y = 0;
		for (int i = FIRST_CHARACTER; i <= LAST_CHARACTER; ++i)
		{
			const char character = static_cast<char>(i);
			SIZE size = {};
			GetTextExtentPoint32A(dc, &character, 1, &size);
			m_iGlyphHeight = size.cy;
			if (x + size.cx + 1 > TEXTURE_SIZE)
			{
				x = 0;
				y += size.cy + 1;
			}
			TextOutA(dc, x, y, &character, 1);
			m_aGlyphs[i - FIRST_CHARACTER] = {x, y, size.cx};
			x += size.cx + 1;
		}
	}

	// White, with the brightness of the bitmap as its opacity.
	bool CopyToTexture(IDirect3DDevice8* device, const std::uint32_t* pixels)
	{
		if (FAILED(
		        device->CreateTexture(TEXTURE_SIZE, TEXTURE_SIZE, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &m_pTexture)))
			return false;
		D3DLOCKED_RECT locked;
		if (FAILED(m_pTexture->LockRect(0, &locked, nullptr, 0)))
		{
			m_pTexture->Release();
			m_pTexture = nullptr;
			return false;
		}
		for (int y = 0; y < TEXTURE_SIZE; ++y)
		{
			auto* row = reinterpret_cast<std::uint32_t*>(static_cast<BYTE*>(locked.pBits) + y * locked.Pitch);
			for (int x = 0; x < TEXTURE_SIZE; ++x)
				row[x] = (pixels[y * TEXTURE_SIZE + x] & 0xFF) << 24 | 0xFFFFFF;
		}
		m_pTexture->UnlockRect(0);
		return true;
	}

	void AddVertices(std::vector<Vertex>& vertices, float x, float y, const char* text) const
	{
		constexpr float scale = 1.0f / TEXTURE_SIZE;
		const float height = static_cast<float>(m_iGlyphHeight);
		const float left = x;
		for (; *text != '\0'; ++text)
		{
			if (*text == '\n')
			{
				x = left;
				y += height;
			}
			if (*text < FIRST_CHARACTER || *text > LAST_CHARACTER)
				continue;
			const Glyph& glyph = m_aGlyphs[*text - FIRST_CHARACTER];
			const float width = static_cast<float>(glyph.iWidth);
			const auto corner = [&](float right, float bottom)
			{
				vertices.push_back({x + right * width - 0.5f, y + bottom * height - 0.5f, 0.0f, 1.0f, 0xFFFFFFFF,
				                    (static_cast<float>(glyph.iX) + right * width) * scale,
				                    (static_cast<float>(glyph.iY) + bottom * height) * scale});
			};
			corner(0, 0);
			corner(1, 0);
			corner(0, 1);
			corner(1, 0);
			corner(1, 1);
			corner(0, 1);
			x += width;
		}
	}

	void Draw(IDirect3DDevice8* device)
	{
		std::vector<Vertex> vertices;
		float listY = 0.0f;
		for (const char* next = m_aBuffer; next != m_pBufferEnd;)
		{
			const auto* string = reinterpret_cast<const String*>(next);
			if ((string->uiFlags & 1) != 0)
			{
				AddVertices(vertices, 0.0f, listY, string->szText);
				listY += LINE_HEIGHT;
			}
			else
				AddVertices(vertices, string->uiX, string->uiY, string->szText);
			next += HEADER_SIZE + string->uiLength + 1;
		}
		if (vertices.empty())
			return;

		constexpr DWORD allStates = 1; // D3DSBT_ALL
		DWORD oldStates = 0;
		if (FAILED(device->CreateStateBlock(allStates, &oldStates)))
			return;
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
		device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
		device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
		device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
		device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
		device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
		device->SetTextureStageState(0, D3D8TSS_MINFILTER, D3DTEXF_POINT);
		device->SetTextureStageState(0, D3D8TSS_MAGFILTER, D3DTEXF_POINT);
		device->SetTextureStageState(0, D3D8TSS_MIPFILTER, D3DTEXF_NONE);
		device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
		device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
		device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
		device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
		device->SetTexture(0, m_pTexture);
		device->SetPixelShader(0);
		device->SetVertexShader(VERTEX_FORMAT);
		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, static_cast<UINT>(vertices.size() / 3), vertices.data(),
		                        sizeof(Vertex));
		device->ApplyStateBlock(oldStates);
		device->DeleteStateBlock(oldStates);
	}

	alignas(2) char m_aBuffer[0x1400];
	IDirect3DTexture8* m_pTexture = nullptr;
	Glyph m_aGlyphs[LAST_CHARACTER - FIRST_CHARACTER + 1] = {};
	int m_iGlyphHeight = 0;
};

} // namespace

Toshi::TDebugText* CreateDebugText(Toshi::TRenderD3DInterface& renderer)
{
	// TDebugText::Destroy gives it back to the kernel's heap.
	void* memory = tmalloc(sizeof(DebugText), nullptr, -1);
	return memory != nullptr ? new (memory) DebugText(renderer) : nullptr;
}

} // namespace jpog
