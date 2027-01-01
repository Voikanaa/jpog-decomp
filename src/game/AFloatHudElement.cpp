#include "game/AFloatHudElement.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUISystem.h"
#include "game/AParkManager.h"
#include "game/GameKernel.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

JPOG_DEFINE_CLASS(AFloatHudElement, AHudElement)

namespace
{

constexpr unsigned int COMPONENT_FLOATS = 0x40000;

// Whether a place is in front of the camera and near enough to be drawn.
bool CanBeSeen(const TVector3& position, float& distanceSq)
{
	const ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	TVector3 facing;
	camera.GetFacing(facing);
	TVector3 offset = position;
	offset.Subtract(camera.GetPosition());
	distanceSq = offset.MagnitudeSq();
	return distanceSq <= jpog::GetFarClip() * jpog::GetFarClip() && TVector3::DotProduct(facing, offset) > 0.0f;
}

// Texts far away are more transparent.
void Place(AFloat& item, const TVector3& position, float distanceSq)
{
	TVector3 place = position;
	jpog::ConvertToScreenCoords(place);
	item.m_fDistanceSq = distanceSq;
	item.m_iX = static_cast<short>(TMath::RoundToInt(place.x));
	item.m_iY = static_cast<short>(TMath::RoundToInt(place.y));
	const float opacity = 1.0f - distanceSq / (jpog::GetFarClip() * jpog::GetFarClip());
	item.m_oColour.m_uiAlpha = static_cast<unsigned char>(static_cast<int>(opacity * 255.0f));
}

} // namespace

int AFloat::Compare(const AFloat* a, const AFloat* b)
{
	const float difference = a->m_fDistanceSq - b->m_fDistanceSq;
	if (difference < -TMath::FLOATEPSILON)
		return -1;
	return difference > TMath::FLOATEPSILON ? 1 : 0;
}

AFloatHudElement::AFloatHudElement()
{
	AGUISystem* system = AGUISystem::GetGUISystem();
	m_oPaintListener.Connect(system->GetScreen()->GetPaintEmitter(), this, OnGUIPaint, 0);
	for (int i = 0; i < MAX_FLOATS; ++i)
		m_oFreeTimedFloats.InsertHead(new ATimedFloat());
	SetVisible(true);
	m_pFont = system->GetGUIInterface()->FindFont(TSystem::GetCStringPool()->Get("Jungle14"));
}

AFloatHudElement::~AFloatHudElement() = default;

int AFloatHudElement::GetWidth() const
{
	return AGUISystem::GetGUISystem()->GetScreen()->GetWidth();
}

int AFloatHudElement::GetHeight() const
{
	return AGUISystem::GetGUISystem()->GetScreen()->GetHeight();
}

void AFloatHudElement::GetPosition(int& x, int& y) const
{
	x = 0;
	y = 0;
}

void AFloatHudElement::GetBBox(TGUIRectangle& rectangle) const
{
	rectangle.iX = 0;
	rectangle.iY = 0;
	rectangle.iWidth = GetWidth();
	rectangle.iHeight = GetHeight();
}

void AFloatHudElement::SetPosition(int, int)
{
}

void AFloatHudElement::SetSize(int, int)
{
}

void AFloatHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_FLOATS) != 0);
}

void AFloatHudElement::Imp_Update(float)
{
}

void AFloatHudElement::Imp_UpdateAesthetics(float)
{
}

void AFloatHudElement::OnChangeVisibility(bool)
{
}

void AFloatHudElement::AddFloat(const TLString& text, const TGUIColour& colour, const TVector3& position)
{
	if (AFloat* item = AddFloat(colour, position))
		item->m_sText = text;
}

void AFloatHudElement::AddFloat(TGUITextureSection* picture1, TGUITextureSection* picture2, const TGUIColour& colour,
                                const TVector3& position)
{
	if (AFloat* item = AddFloat(colour, position))
	{
		item->m_apPictures[0] = picture1;
		item->m_apPictures[1] = picture2;
	}
}

bool AFloatHudElement::AddTimedFloat(const TLString& text, const TGUIColour& colour, const TVector3& position,
                                     float duration, float speed)
{
	if (m_oFreeTimedFloats.IsEmpty())
		return false;
	ATimedFloat* item = m_oFreeTimedFloats.Begin();
	m_oFreeTimedFloats.Remove(item);
	item->m_oColour = colour;
	item->m_sText = text;
	item->m_vPosition = position;
	item->m_fTime = duration;
	item->m_fSpeed = speed;
	m_oTimedFloats.InsertTail(item);
	return true;
}

// Draws the farthest first.
bool AFloatHudElement::GUIPaintHandler(TGUIScreen* screen)
{
	SortTimedFloats();
	if (IsShown())
	{
		int timed = m_iNumTimedFloats - 1;
		int single = m_iNumFloats - 1;
		while (timed >= 0 || single >= 0)
		{
			const bool isSingle = timed < 0 || (single >= 0 && m_oSortedFloats[single]->m_fDistanceSq >
			                                                       m_oSortedTimedFloats[timed]->m_fDistanceSq);
			const AFloat& item = isSingle ? *m_oSortedFloats[single--] : *m_oSortedTimedFloats[timed--];
			TGUIRectangle rectangle;
			rectangle.iX = item.m_iX;
			rectangle.iY = item.m_iY;
			screen->GetDisplayContext()->DrawLabel(&rectangle, m_pFont, item.m_oColour, item.m_sText);
		}
	}
	m_oSortedFloats.Clear();
	m_iNumFloats = 0;
	return true;
}

bool AFloatHudElement::OnGUIPaint(AFloatHudElement* element, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_BEGIN || AParkManager::GetParkManager()->IsTimeCritical())
		return true;
	return element->GUIPaintHandler(screen);
}

AFloat* AFloatHudElement::AddFloat(const TGUIColour& colour, const TVector3& position)
{
	float distanceSq;
	if (!CanBeSeen(position, distanceSq))
		return nullptr;
	AFloat* item;
	if (m_iNumFloats < MAX_FLOATS)
		item = &m_aFloats[m_iNumFloats++];
	else
	{
		item = m_oSortedFloats[m_iNumFloats - 1]; // the farthest gives way
		if (item->m_fDistanceSq <= distanceSq)
			return nullptr;
		m_oSortedFloats.RemoveLast();
	}
	item->m_oColour = colour;
	Place(*item, position, distanceSq);
	m_oSortedFloats.Insert(item);
	return item;
}

void AFloatHudElement::SortTimedFloats()
{
	const float deltaTime = AParkManager::GetParkManager()->IsPaused()
	                            ? 0.0f
	                            : jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	m_oSortedTimedFloats.Clear();
	m_iNumTimedFloats = 0;
	for (ATimedFloat* item = m_oTimedFloats.Begin(); item != m_oTimedFloats.End();)
	{
		ATimedFloat* next = item->Next();
		item->m_vPosition.y = deltaTime * item->m_fSpeed + item->m_vPosition.y;
		item->m_fTime -= deltaTime;
		float distanceSq;
		if (item->m_fTime <= 0.0f)
		{
			m_oTimedFloats.Remove(item);
			m_oFreeTimedFloats.InsertHead(item);
		}
		else if (CanBeSeen(item->m_vPosition, distanceSq))
		{
			// The original also makes room if there are MAX_FLOATS already, which can't happen.
			Place(*item, item->m_vPosition, distanceSq);
			m_oSortedTimedFloats.Insert(item);
			++m_iNumTimedFloats;
		}
		item = next;
	}
}
