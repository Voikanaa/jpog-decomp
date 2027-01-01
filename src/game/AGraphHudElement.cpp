#include "game/AGraphHudElement.h"

#include "game/AGUISystem.h"
#include "game/StateLink.h"
#include "pguirenderer/PGUITRTextureFactory.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTextureResource.h"

#include <algorithm>
#include <bit>
#include <cstddef>

using namespace Toshi;

namespace
{

constexpr auto TEXTURE_FACTORY = static_cast<TRenderInterface::SYSRESOURCES>(0x12);
constexpr unsigned int CREATE_FLAGS = 2;
constexpr unsigned int MEMORY_FLAGS = 0x20;

TTextureFactory* GetTextures()
{
	return static_cast<TTextureFactory*>(jpog::GetRenderInterface()->GetSystemResource(TEXTURE_FACTORY));
}

// fistp with truncation, whose result for NaN and for values out of range is the lowest integer.
int Truncate(float value)
{
	return value > -2147483648.0f && value < 2147483648.0f ? static_cast<int>(value) : -2147483647 - 1;
}

} // namespace

JPOG_DEFINE_CLASS(AGraphHudElement, AHudElement)

TListener<AGraphHudElement, TGUIScreen, TGUIScreenPaintEvent> AGraphHudElement::sm_oGUIPaintListener;

AGraphHudElement::AGraphHudElement() = default;

// Quirk `graph-texture`: the first texture of the GUI, 0, isn't destroyed.
AGraphHudElement::~AGraphHudElement()
{
	AGraphHudElement::OnChangeVisibility(false);
	m_pSection.reset();
	if (m_sTexture != 0)
		AGUISystem::GetGUISystem()->GetTextureFactory()->DestroyTexture(m_sTexture);
	if (m_pTexture != nullptr)
		m_pTexture->DestroyResource();
}

bool AGraphHudElement::Init()
{
	CreateTexture();
	SetVisible(true);
	return true;
}

int AGraphHudElement::GetWidth() const
{
	return m_iWidth;
}

int AGraphHudElement::GetHeight() const
{
	return m_iHeight;
}

void AGraphHudElement::GetPosition(int& x, int& y) const
{
	x = m_iX;
	y = m_iY;
}

void AGraphHudElement::GetBBox(TGUIRectangle& rectangle) const
{
	rectangle.iX = m_iX;
	rectangle.iY = m_iY;
	rectangle.iWidth = m_iWidth;
	rectangle.iHeight = m_iHeight;
}

void AGraphHudElement::SetPosition(int x, int y)
{
	m_iX = x;
	m_iY = y;
}

void AGraphHudElement::SetSize(int, int)
{
}

void AGraphHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents)
{
	SetEnabled(true);
}

// One sample for each column.
void AGraphHudElement::SetSamples(int count)
{
	const int samples = static_cast<int>(std::bit_ceil(static_cast<unsigned int>(count)));
	m_aSamples.Resize(0);
	m_aSamples.Resize(samples);
	for (int i = 0; i < samples; ++i)
		m_aSamples.Push(0.0f); // the original leaves them undefined
	m_iWidth = samples;
}

void AGraphHudElement::SetRange(float low, float high)
{
	m_fLow = low;
	m_fHigh = high;
}

void AGraphHudElement::PushSample(float sample)
{
	if (m_aSamples.GetNumElements() == 0)
		return; // the original writes in front of the array
	m_aSamples.RemoveAt(0);
	m_aSamples.Push(sample);
}

void AGraphHudElement::Refresh()
{
	std::fill_n(m_aPixels.get(), m_iWidth * m_iHeight, m_uiBackground);
	std::fill_n(m_aPixels.get(), m_iWidth, m_uiFrame);
	std::fill_n(m_aPixels.get() + static_cast<std::ptrdiff_t>(m_iWidth) * (m_iHeight - 1), m_iWidth, m_uiFrame);

	const float scale = static_cast<float>(m_iHeight) / (m_fHigh - m_fLow);
	// The original reads beyond the array without SetSamples.
	for (int x = 0; x < std::min(m_iWidth, m_aSamples.GetNumElements()); ++x)
	{
		const auto height = static_cast<unsigned int>(Truncate((m_aSamples[x] - m_fLow) * scale));
		const int y = std::clamp(static_cast<int>(static_cast<unsigned int>(m_iHeight) - height - 1), 0, m_iHeight - 1);
		m_aPixels[static_cast<std::size_t>(y * m_iWidth + x)] = m_uiCurve;
	}

	if (m_pTexture == nullptr)
	{
		m_pTexture = GetTextures()->CreateTextureFromMemory(
		    m_aPixels.get(), static_cast<unsigned int>(2 * m_iWidth * m_iHeight), MEMORY_FLAGS,
		    static_cast<unsigned int>(m_iWidth), static_cast<unsigned int>(m_iHeight));
		AGUISystem::GetGUISystem()->GetTextureFactory()->ReplaceTexture(m_sTexture, m_pTexture);
		return;
	}
	TTextureResource::LOCKSTATE state;
	if (!m_pTexture->Lock(state))
		return;
	for (int y = 0; y < m_iHeight; ++y)
	{
		TSystem::MemCopy(static_cast<unsigned char*>(state.pBits) + static_cast<std::ptrdiff_t>(state.iPitch) * y,
		                 m_aPixels.get() + static_cast<std::ptrdiff_t>(m_iWidth) * y,
		                 static_cast<unsigned int>(m_iWidth) * sizeof(unsigned int));
	}
	m_pTexture->Unlock();
}

// Quirk `graph-listener`: all graphs share the listener, so only the last one that was shown is painted.
void AGraphHudElement::OnChangeVisibility(bool isShown)
{
	if (isShown == m_bPaints)
		return;
	if (isShown)
	{
		TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
		sm_oGUIPaintListener.Connect(screen->GetPaintEmitter(), this, OnGUIPaint, 0);
	}
	else
		sm_oGUIPaintListener.Disconnect();
	m_bPaints = isShown;
}

void AGraphHudElement::CreateTexture()
{
	const int count = m_iWidth * m_iHeight;
	m_aPixels = std::make_unique<unsigned int[]>(static_cast<std::size_t>(count));
	std::fill_n(m_aPixels.get(), count, m_uiBackground);
	m_pTexture = GetTextures()->CreateEx(m_aPixels.get(), static_cast<unsigned int>(count) * sizeof(unsigned int),
	                                     static_cast<unsigned int>(m_iWidth), static_cast<unsigned int>(m_iHeight), 0,
	                                     TEXTUREFORMAT_A8R8G8B8, CREATE_FLAGS);
	m_pTexture->SetAddressModeMode(TTextureResource::ADDRESSMODE_CLAMP);
	m_sTexture = AGUISystem::GetGUISystem()->GetTextureFactory()->GetTextureID(m_pTexture);
	m_pSection = std::make_unique<TGUITextureSection>(m_sTexture, TSystem::GetCStringPool()->Get("AMiniMap"), 0, 0,
	                                                  m_iWidth, m_iHeight, 0, false, false, false);
	Refresh();
}

// On top of everything else.
bool TSTDCALL AGraphHudElement::OnGUIPaint(AGraphHudElement* graph, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_BEGIN && graph->IsShown())
		screen->GetDisplayContext()->DrawTextureSection(graph->m_pSection.get(), TGUIColour(), graph->m_iX, graph->m_iY,
		                                                graph->m_iWidth, graph->m_iHeight, ALIGN_START, ALIGN_START);
	return true;
}
