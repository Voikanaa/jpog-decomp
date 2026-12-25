#pragma once

#include "game/AHudElement.h"
#include "game/AParkManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

// A picture for the state of the park, of which only the emergency has one (SimJP.exe).
class AParkStatusHudElement : public AWidgetHudElement
{
public:
	AParkStatusHudElement();
	~AParkStatusHudElement() override;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	Toshi::TListener<AParkStatusHudElement, AParkManager, AParkManager::ParkStateEvent>& GetStateChangeListener();
	static bool TSTDCALL OnStateChange(AParkStatusHudElement* element, AParkManager* manager,
	                                   AParkManager::ParkStateEvent* event);

protected:
	void Imp_Update(float deltaTime) override;
	void Imp_UpdateAesthetics(float deltaTime) override;

	JPOG_DECLARE_GAME_CLASS()

	static constexpr int STATE_COUNT = AParkManager::PARK_EMERGENCY + 1;

	Toshi::TGUIWidget* m_pIcon = nullptr;
	Toshi::TGUITextureSection* m_apPictures[STATE_COUNT] = {};
	Toshi::TListener<AParkStatusHudElement, AParkManager, AParkManager::ParkStateEvent> m_oStateChangeListener;
};

JPOG_ASSERT_SIZE(AParkStatusHudElement, 0x48);
