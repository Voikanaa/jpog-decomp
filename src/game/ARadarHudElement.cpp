#include "game/ARadarHudElement.h"

#include "game/AGUISystem.h"
#include "game/GameKernel.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_MINI_GAME = 0x20000;
constexpr int ID_NORTH = -1;
constexpr float DEFAULT_RANGE = 20.0f;
constexpr int CROSS_SIZE = 10;

const char* const PICTURES[] = {"radar_plus_small",  "radar_circle_small", "radar_tri_small",   "radar_square_small",
                                "radar_cross_small", "radar_plus_big",     "radar_circle_big",  "radar_tri_big",
                                "radar_square_big",  "radar_cross_big",    "radar_sel_corner1", "radar_sel_corner2",
                                "radar_sel_corner3", "radar_sel_corner4",  "radar_helipad",     "RadarMuster",
                                "radar_home",        "radar_north",        "radar_map_alpha"};
constexpr int PICTURE_CORNERS = 10;
constexpr int PICTURE_NONE = 19;
constexpr int SYMBOL_PICTURES[] = {PICTURE_NONE, 3, 1, 0, 2, 4, 8, 6, 5, 7, 9, 14, 15, 16, 17};
static_assert(std::size(SYMBOL_PICTURES) == ARadarHudElement::Target::NUM_SYMBOLS);

int GetFrame()
{
	return static_cast<int>(jpog::GetGameKernel()->GetScheduler()->GetFrameCount());
}

} // namespace

JPOG_DEFINE_CLASS(ARadarHudElement, AWidgetHudElement)

ARadarHudElement::ARadarHudElement() : m_aTargets(MAX_TARGETS)
{
	for (Target& target : m_aTargets)
		m_oFreeTargets.InsertTail(&target);

	static_assert(std::size(PICTURES) == NUM_PICTURES);
	const TManagedPtr<TGUIInterface> gui = AGUISystem::GetGUISystem()->GetGUIInterface();
	TCStringPool* names = TSystem::GetCStringPool();
	for (int i = 0; i < NUM_PICTURES; ++i)
		m_apPictures[i] = gui->FindTextureSection(names->Get(PICTURES[i]));

	Target* north = AddTarget(ID_NORTH, TVector3(0.0f, 0.0f, 3.0e10f), Target::SYMBOL_NORTH, TGUIColour());
	north->SetFlags(Target::FLAG_PERMANENT);
	north->m_iOrder = 0;
}

ARadarHudElement::~ARadarHudElement()
{
	while (!m_oFreeTargets.IsEmpty())
		m_oFreeTargets.Remove(m_oFreeTargets.Begin());
}

bool ARadarHudElement::Init()
{
	AWidgetHudElement::Init();
	LoadWidget(TCString("RadarHUD"));
	TGUIWidget* widget = GetWidget();
	m_pRadar = widget->FindNamedChild("Radar");
	m_pRadar->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	SetPosition(AGUISystem::SCREEN_MARGIN_LEFT, AGUISystem::SCREEN_MARGIN_TOP);
	SetRange(DEFAULT_RANGE);
	m_oPaintListener.Connect(m_pRadar->GetPaintEmitter(), this, OnPaint, 0);
	// What is between these two turns with the viewer.
	m_oBeforeListener.Connect(widget->FindNamedChild("PreRadarImg")->GetPaintEmitter(), this, OnPaintBefore, 0);
	m_oAfterListener.Connect(widget->FindNamedChild("PostRadarImg")->GetPaintEmitter(), this, OnPaintAfter, 0);
	return true;
}

void ARadarHudElement::SetPosition(int x, int y)
{
	GetWidget()->SetPosition(x, y);
	m_iCentreX = m_pRadar->GetWidth() / 2;
	m_iCentreY = m_pRadar->GetHeight() / 2;
}

void ARadarHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_MINI_GAME) != 0);
}

void ARadarHudElement::SetViewer(const TVector3& position, const TVector3& facing, float range)
{
	m_oViewer = TVector3(position.x, 0.0f, position.z);
	m_oFacing = TVector2(facing.x, facing.z);
	m_oFacing.Normalise();
	const float cosine = TVector2::DotProduct(m_oFacing, TVector2::VEC_POSY);
	const float sine = TVector2::CrossProduct(TVector2::VEC_POSY, m_oFacing);
	m_fAngle = static_cast<float>(std::atan2(static_cast<double>(sine), static_cast<double>(cosine)));
	if (m_fRange != range)
		SetRange(range);
}

void ARadarHudElement::SetRange(float range)
{
	m_fRange = range;
	m_fInverseRange = 1.0f / range;
	m_fScale = static_cast<float>(std::min(m_pRadar->GetWidth(), m_pRadar->GetHeight()) / 2) / range;
}

ARadarHudElement::Target* ARadarHudElement::FindTarget(int id) const
{
	Target* const* target = m_oTargets.Find(id);
	return target == nullptr ? nullptr : *target;
}

ARadarHudElement::Target* ARadarHudElement::AddTarget(int id, const TVector3& position, Target::Symbol symbol,
                                                      const TGUIColour& colour)
{
	Target* target = FindTarget(id);
	if (target == nullptr)
	{
		if (m_oFreeTargets.IsEmpty())
			return nullptr;
		target = m_oFreeTargets.Begin();
		m_oFreeTargets.Remove(target);
		*target = Target();
		target->m_iID = id;
		m_oTargets.Insert(id, target);
	}
	target->m_eSymbol = symbol;
	target->m_oColour = colour;
	target->m_iFrame = GetFrame();
	target->m_oPosition = position;
	return target;
}

void ARadarHudElement::RemoveTarget(Target& target)
{
	m_oTargets.Remove(target.m_iID);
	m_oFreeTargets.InsertTail(&target);
}

void ARadarHudElement::Imp_UpdateAesthetics(float deltaTime)
{
	const int frame = GetFrame();
	std::vector<Target*> oldTargets;
	m_oTargets.ForEach(
	    [&](int, Target* target)
	    {
		    if (!target->HasFlags(Target::FLAG_PERMANENT) && frame - 1 > target->m_iFrame)
			    oldTargets.push_back(target);
		    else
			    target->m_fAge += deltaTime;
	    });
	for (Target* target : oldTargets)
		RemoveTarget(*target);
}

// Painting

bool ARadarHudElement::OnPaint(ARadarHudElement* element, TGUIWidget* widget, TGUIWidgetPaintEvent* event)
{
	return element->OnPaintRadar(widget, event);
}

bool ARadarHudElement::OnPaintBefore(ARadarHudElement* element, TGUIWidget*, TGUIWidgetPaintEvent* event)
{
	event->m_pContext->PushRotation(element->m_fAngle, element->m_iCentreX, element->m_iCentreY);
	return true;
}

bool ARadarHudElement::OnPaintAfter(ARadarHudElement*, TGUIWidget*, TGUIWidgetPaintEvent* event)
{
	event->m_pContext->PopTransform();
	return true;
}

bool ARadarHudElement::OnPaintRadar(TGUIWidget*, TGUIWidgetPaintEvent* event)
{
	TGUIDisplayContext& context = *event->m_pContext;
	const TGUIColour crossColour(1.0f, 1.0f, 1.0f, 0.6f);
	const int x = m_iCentreX;
	const int y = m_iCentreY;
	context.DrawFilledRectangle(x, y - CROSS_SIZE, x + 1, y + CROSS_SIZE + 1, crossColour);
	context.DrawFilledRectangle(x - CROSS_SIZE, y, x + CROSS_SIZE + 1, y + 1, crossColour);

	std::vector<const Target*> targets;
	m_oTargets.ForEach([&](int, const Target* target) { targets.push_back(target); });
	std::stable_sort(targets.begin(), targets.end(),
	                 [](const Target* a, const Target* b) { return a->m_iOrder < b->m_iOrder; });
	for (const Target* target : targets)
		DrawTarget(context, *target);
	return true;
}

TVector2 ARadarHudElement::GetPlace(const TVector3& position) const
{
	TVector2 offset(position.x - m_oViewer.x, position.z - m_oViewer.z);
	offset.Multiply(m_fInverseRange);
	const float distanceSq = offset.MagnitudeSq();
	if (distanceSq > 1.0f)
		offset.Multiply(1.0f / static_cast<float>(std::sqrt(static_cast<double>(distanceSq))));
	return {-TVector2::CrossProduct(m_oFacing, offset), -TVector2::DotProduct(m_oFacing, offset)};
}

void ARadarHudElement::DrawTarget(TGUIDisplayContext& context, const Target& target) const
{
	const int picture = SYMBOL_PICTURES[target.m_eSymbol];
	if (picture == PICTURE_NONE || m_apPictures[picture] == nullptr)
		return;
	const TGUITextureSection* section = m_apPictures[picture];
	const int width = section->GetWidth();
	const int height = section->GetHeight();
	const TVector2 place = GetPlace(target.m_oPosition);
	const int x = static_cast<int>(place.x * m_fRange * m_fScale + static_cast<float>(m_iCentreX)) - width / 2;
	const int y = static_cast<int>(m_fRange * place.y * m_fScale + static_cast<float>(m_iCentreY)) - height / 2;

	TGUIColour colour = target.m_oColour;
	if (target.HasFlags(Target::FLAG_BLINKING))
	{
		const float wave =
		    (static_cast<float>(std::cos(static_cast<double>(TMath::PI * 2.0f * target.m_fAge))) + 1.0f) / 2.0f;
		colour.m_uiAlpha = static_cast<unsigned char>(
		    static_cast<int>(0.55f * wave * static_cast<float>(colour.m_uiAlpha) + 0.45f * 255.0f));
	}
	context.DrawTextureSection(section, colour, x, y, width, height, ALIGN_START, ALIGN_START);
	if (target.HasFlags(Target::FLAG_SELECTED))
		DrawCorners(context, target.m_fAge, x, y, width, height);
}

// The distance of the corners from the symbol changes once a second.
void ARadarHudElement::DrawCorners(TGUIDisplayContext& context, float age, int x, int y, int width, int height) const
{
	const TGUIColour colour(0.2f, 0.2f, 0.2f, 1.0f);
	const TGUITextureSection* const* corners = m_apPictures + PICTURE_CORNERS;
	const int cornerWidth = corners[0]->GetWidth();
	const int cornerHeight = corners[0]->GetHeight();
	const int distance =
	    TMath::RoundToInt(static_cast<float>(std::sin(static_cast<double>(TMath::TWO_PI * age))) * 2.0f) + 5;
	const int left = x - distance;
	const int top = y - distance;
	const int right = left + std::max(width + 2 * distance, 0) - cornerWidth;
	const int bottom = top + std::max(height + 2 * distance, 0) - cornerHeight;
	const int places[][2] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
	for (int i = 0; i < 4; ++i)
	{
		context.DrawTextureSection(corners[i], colour, places[i][0], places[i][1], cornerWidth, cornerHeight,
		                           ALIGN_START, ALIGN_START);
	}
}
