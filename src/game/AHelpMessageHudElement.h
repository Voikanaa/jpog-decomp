#pragma once

#include "game/AHudElement.h"

namespace Toshi
{
class TLString;
} // namespace Toshi

// The hint at the bottom of the screen (SimJP.exe).
class AHelpMessageHudElement : public AWidgetHudElement
{
public:
	AHelpMessageHudElement() = default;
	~AHelpMessageHudElement() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Init() override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetText(const Toshi::TLString& text); // an empty one hides the element

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);

	Toshi::TGUIWidget* m_pMessage = nullptr;
	AHudElement* m_pNeighbour = nullptr; // it ends where this one begins, with some states
};
