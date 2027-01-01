#include "game/AUnitIcons.h"

#include "game/AConstants.h"
#include "game/ASaveData.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "game/GameKernel.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIColour;
using Toshi::TGUIDisplayContext;
using Toshi::TGUIScreen;
using Toshi::TGUIScreenPaintEvent;
using Toshi::TGUITextureSection;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr unsigned int FLAG_INFO_MODE = 1;
constexpr int THOUGHT_BUBBLE = 17; // the index of its picture
constexpr float SIZE_PER_SECOND = 5.0f;
constexpr float OPACITY = 0.7f;

bool IsOfUnit(const AUnitIconNode& icon, unsigned int id)
{
	return icon.m_pUnit->GetUnit() && icon.m_pUnit->GetUnit()->GetUID() == id;
}

void DeleteIcon(TNodeList<AUnitIconNode>& icons, AUnitIconNode* icon)
{
	icons.Remove(icon);
	if (icon->m_uiFlags & AUnitIconNode::FLAG_ANIMATED)
		delete static_cast<AUnitAnimIconNode*>(icon);
	else
		delete icon;
}

void SetUnit(AUnitIconNode& icon, unsigned int id, unsigned int flags)
{
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(id, icon.m_pUnit);
	icon.m_uiFlags = flags;
	icon.m_uiIcon = 0;
	icon.m_iX = 0;
	icon.m_iY = 0;
	icon.m_fSize = 0.0f;
}

void DrawBubble(TGUIDisplayContext& context, const TGUITextureSection& bubble, const AUnitIconNode& icon,
                const TGUIColour& colour)
{
	const int width = bubble.GetWidth();
	const int height = bubble.GetHeight();
	if (!(icon.m_uiFlags & AUnitIconNode::FLAG_GROWN_BUBBLE))
	{
		context.DrawTextureSection(&bubble, colour, icon.m_iX - width / 2, icon.m_iY - height / 2, width, height,
		                           Toshi::ALIGN_STRETCH, Toshi::ALIGN_STRETCH);
		return;
	}
	// Quirk `icon-screen-edge`: the original takes both as unsigned, which leaves the bubble out when they are off the
	// screen on these sides.
	const int bottom = icon.m_iY + height / 2;
	if (icon.m_iX < 0 || bottom < 0)
		return;
	const auto middle = static_cast<float>(icon.m_iX);
	const float halfWidth = static_cast<float>(width / 2) * icon.m_fSize;
	const int left = static_cast<int>(middle - halfWidth);
	const int right = static_cast<int>(middle + halfWidth);
	const int top = static_cast<int>(static_cast<float>(bottom) - icon.m_fSize * static_cast<float>(height));
	context.DrawTextureSection(&bubble, colour, left, top, right - left, bottom - top, Toshi::ALIGN_STRETCH,
	                           Toshi::ALIGN_STRETCH);
}

} // namespace

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitIcons, TObject, 0x20000)

const char* AUnitIcons::sm_szIconNames[ICON_COUNT] = {"",
                                                      "icon_bubble_hunger",
                                                      "icon_bubble_waste",
                                                      "icon_bubble_fatigue",
                                                      "icon_bubble_dino",
                                                      "icon_bubble_sat1",
                                                      "icon_bubble_sat2",
                                                      "icon_bubble_sat5",
                                                      "icon_bubble_sat6",
                                                      "icon_bubble_security",
                                                      "icon_bubble_health",
                                                      "icon_bubble_thirst",
                                                      "icon_bubble_cleanliness",
                                                      "icon_bubble_energylevel",
                                                      "icon_bubble_deadlygene",
                                                      "icon_bubble_disease",
                                                      "RageState",
                                                      "thought_bubble",
                                                      "icon_bubble_hunt",
                                                      "Sedated",
                                                      "Comatose"};
unsigned int AUnitIcons::sm_fFlags = 0;
TGUITextureSection* AUnitIcons::sm_aUnitIconTextures[ICON_COUNT];
Toshi::TListener<AUnitIcons, TGUIScreen, TGUIScreenPaintEvent> AUnitIcons::sm_oGUIPaintListener;
AUnitIcons::AUnitIconAnim AUnitIcons::sm_aUnitIconAnims[ICON_ANIM_COUNT];
TNodeList<AUnitIconNode> AUnitIcons::sm_oUnitIconsAnimating;
TNodeList<AUnitIconNode> AUnitIcons::sm_oUnitIcons;

AUnitIcons::AUnitIcons()
{
	SetupDefaultAnims();
}

AUnitIcons::~AUnitIcons()
{
	for (auto* icons : {&sm_oUnitIcons, &sm_oUnitIconsAnimating})
	{
		while (!icons->IsEmpty())
			DeleteIcon(*icons, icons->Begin());
	}
	DestroyIcons();
}

bool AUnitIcons::Create()
{
	CreateIcons();
	return true;
}

bool AUnitIcons::Serialise(ASaveData&)
{
	return true;
}

bool AUnitIcons::Deserialise(ASaveData& data)
{
	if (data.GetClassVersionMajor(m_sClass) >= 2)
		return true;

	int number = 0;
	int count = 0;
	data.GetValue("Flags", number);
	data.GetValue("NumItems", count);
	for (int i = 0; i < count; ++i)
	{
		Toshi::TManagedPtr<AUnitProxy> unit;
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, unit);
		data.GetValue("NodeFlags", number);
		data.GetValue("NodeScreenX", number);
		data.GetValue("NodeScreenY", number);
		data.GetValue("NodeIconID", number);
	}
	return true;
}

bool AUnitIcons::SetupDefaultAnims()
{
	sm_aUnitIconAnims[ICON_ANIM_NONE] = {0, nullptr};
	return true;
}

void AUnitIcons::CreateIcons()
{
	for (int i = 0; i < ICON_COUNT; ++i)
	{
		sm_aUnitIconTextures[i] =
		    *sm_szIconNames[i] ? jpog::FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(sm_szIconNames[i]))
		                       : nullptr;
	}
	sm_oGUIPaintListener.Connect(jpog::GetGUIScreen()->GetPaintEmitter(), nullptr, RenderIcons, 0);
}

void AUnitIcons::DestroyIcons()
{
	sm_oGUIPaintListener.Disconnect();
}

bool AUnitIcons::UpdateIcons()
{
	const float sizeChange = static_cast<float>(jpog::GetGameKernel()->GetSystemTimer()->GetDelta() * SIZE_PER_SECOND);
	for (AUnitIconNode* icon = sm_oUnitIcons.Begin(); icon != sm_oUnitIcons.End(); icon = icon->Next())
	{
		icon->m_uiFlags &= ~(AUnitIconNode::FLAG_VISIBLE | AUnitIconNode::FLAG_GROWN_BUBBLE);
		AUnit* unit = icon->m_pUnit ? icon->m_pUnit->GetUnit() : nullptr;
		TVector3 position;
		int x = AConstants::GetIntConstant(AConstantTypes::DefaultIconXScreenOffset);
		int y = AConstants::GetIntConstant(AConstantTypes::DefaultIconYScreenOffset);
		if (!unit || !unit->IsAesthetics() || !unit->GetIconType(icon->m_uiIcon, position, x, y, *icon))
		{
			icon->m_fSize = 0.0f;
			continue;
		}

		jpog::ConvertToScreenCoords(position);
		icon->m_iX = x + TMath::RoundToInt(position.x);
		icon->m_iY = y + TMath::RoundToInt(position.y);
		if (!(icon->m_uiFlags & AUnitIconNode::FLAG_ONLY_IN_INFO_MODE) || GetShowInfoMode())
		{
			icon->m_fSize = TMath::IncrMaxf(icon->m_fSize, sizeChange, 1.0f);
			icon->m_uiFlags |= AUnitIconNode::FLAG_VISIBLE | AUnitIconNode::FLAG_GROWN_BUBBLE;
		}
		else if (icon->m_fSize > 0.0f)
		{
			// Fades out at its full size.
			icon->m_fSize = TMath::DecrMinf(icon->m_fSize, sizeChange, 0.0f);
			icon->m_uiFlags |= AUnitIconNode::FLAG_VISIBLE;
		}
	}
	return true;
}

bool AUnitIcons::RenderIcons(AUnitIcons*, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != TGUIScreenPaintEvent::PHASE_BEGIN || !jpog::AreUnitIconsShown())
		return true;

	TGUIDisplayContext& context = *screen->GetDisplayContext();
	for (const AUnitIconNode* icon = sm_oUnitIcons.Begin(); icon != sm_oUnitIcons.End(); icon = icon->Next())
	{
		if (!(icon->m_uiFlags & AUnitIconNode::FLAG_VISIBLE))
			continue;
		const float opacity = icon->m_fSize * OPACITY;
		const TGUIColour colour(0xFF, 0xFF, 0xFF, static_cast<unsigned char>(static_cast<int>(opacity * 255.0f)));
		DrawBubble(context, *sm_aUnitIconTextures[THOUGHT_BUBBLE], *icon, colour);
		if ((icon->m_uiFlags & AUnitIconNode::FLAG_GROWN_BUBBLE) && !(icon->m_fSize > 0.99f))
			continue;
		const TGUITextureSection& picture = *sm_aUnitIconTextures[icon->m_uiIcon];
		const int width = picture.GetWidth();
		const int height = picture.GetHeight();
		context.DrawTextureSection(&picture, colour, icon->m_iX - width / 2 - 2, icon->m_iY - height / 2 - 6, width,
		                           height, Toshi::ALIGN_CENTRE, Toshi::ALIGN_CENTRE);
	}
	return true;
}

void AUnitIcons::SetShowInfoMode(bool isOn)
{
	sm_fFlags = isOn ? sm_fFlags | FLAG_INFO_MODE : sm_fFlags & ~FLAG_INFO_MODE;
}

bool AUnitIcons::GetShowInfoMode()
{
	return (sm_fFlags & FLAG_INFO_MODE) != 0;
}

bool AUnitIcons::AddIcon(unsigned int unit, bool isOnlyInInfoMode)
{
	RemoveIcon(unit);
	auto* icon = new AUnitIconNode;
	SetUnit(*icon, unit, isOnlyInInfoMode ? AUnitIconNode::FLAG_ONLY_IN_INFO_MODE : 0u);
	sm_oUnitIcons.InsertTail(icon);
	return true;
}

AUnitAnimIconNode& AUnitIcons::AddAnimIcon(unsigned int unit, unsigned int flags)
{
	RemoveIcon(unit);
	auto* icon = new AUnitAnimIconNode;
	SetUnit(*icon, unit, flags | AUnitIconNode::FLAG_ANIMATED);
	sm_oUnitIconsAnimating.InsertTail(icon);
	return *icon;
}

void AUnitIcons::RemoveIcon(unsigned int unit)
{
	for (auto* icons : {&sm_oUnitIcons, &sm_oUnitIconsAnimating})
	{
		for (AUnitIconNode* icon = icons->Begin(); icon != icons->End();)
		{
			AUnitIconNode* next = icon->Next();
			if (!icon->m_pUnit || IsOfUnit(*icon, unit))
				DeleteIcon(*icons, icon);
			icon = next;
		}
	}
}

AUnitIconNode* AUnitIcons::FindIcon(unsigned int unit)
{
	for (auto* icons : {&sm_oUnitIcons, &sm_oUnitIconsAnimating})
	{
		for (AUnitIconNode* icon = icons->Begin(); icon != icons->End();)
		{
			AUnitIconNode* next = icon->Next();
			if (!icon->m_pUnit)
				DeleteIcon(*icons, icon);
			else if (IsOfUnit(*icon, unit))
				return icon;
			icon = next;
		}
	}
	return nullptr;
}

bool AUnitIcons::AddIcon(AUnit* unit, bool isOnlyInInfoMode)
{
	return AddIcon(unit->GetUID(), isOnlyInInfoMode);
}

void AUnitIcons::RemoveIcon(AUnit* unit)
{
	RemoveIcon(unit->GetUID());
}

bool AUnitIcons::UpdateIcon(AUnit* unit, bool isOnlyInInfoMode)
{
	AUnitIconNode* icon = FindIcon(unit->GetUID());
	if (!icon)
	{
		icon = new AUnitIconNode;
		sm_oUnitIcons.InsertTail(icon);
	}
	SetUnit(*icon, unit->GetUID(), isOnlyInInfoMode ? AUnitIconNode::FLAG_ONLY_IN_INFO_MODE : 0u);
	return true;
}

bool AUnitIcons::SetIconShowInfoMode(AUnitIconNode& icon, bool isOnlyInInfoMode)
{
	if (isOnlyInInfoMode)
		icon.m_uiFlags |= AUnitIconNode::FLAG_ONLY_IN_INFO_MODE;
	else
		icon.m_uiFlags &= ~AUnitIconNode::FLAG_ONLY_IN_INFO_MODE;
	return true;
}

bool AUnitIcons::IsAnimated(AUnitIconNode& icon)
{
	return (icon.m_uiFlags & AUnitIconNode::FLAG_ANIMATED) != 0;
}

bool AUnitIcons::SetIconAnim(AUnitAnimIconNode& icon, EIconAnims anim)
{
	icon.m_uiFrame = 0;
	icon.m_iAnim = anim;
	const unsigned int* frames = sm_aUnitIconAnims[anim].m_pFrames;
	icon.m_uiIcon = frames ? frames[0] : 0; // the original crashes: its only animation has no frames
	return true;
}

bool AUnitIcons::SetAnimColor(AUnitAnimIconNode& icon, TGUIColour& colour)
{
	icon.m_oColour = colour;
	return true;
}

bool AUnitIcons::SetAnimSpeed(AUnitAnimIconNode& icon, float framesPerSecond)
{
	icon.m_fFrameTime = 1.0f / framesPerSecond;
	icon.m_fFrameTimeLeft = icon.m_fFrameTime;
	return true;
}
