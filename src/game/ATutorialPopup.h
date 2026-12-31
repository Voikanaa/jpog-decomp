#pragma once

#include "common/layout.h"
#include "game/AMessagePopup.h"

// A message of a mission or the tutorial (SimJP.exe): with the face of the one who speaks, up to three pictures that
// show where to click, and a panel that says whether the mission is won.
class ATutorialPopup : public AMessagePopup
{
public:
	ATutorialPopup();
	~ATutorialPopup() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool OnDeactivate() override; // back to how it was made

	// Of the texture sections; no name hides a picture, and the arrow before it.
	void SetHelperIcons(const Toshi::TPCString& icon1, const Toshi::TPCString& icon2, const Toshi::TPCString& icon3);
	void SetFace(const Toshi::TCString& picture);
	void SetVictoryPanelEnabled(const bool& isEnabled, const bool& isVictory);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Null if the dialog has no box for them.
	Toshi::TGUIWidget* m_apIcons[3] = {};
	Toshi::TGUIWidget* m_apArrows[2] = {};
};

JPOG_ASSERT_SIZE(ATutorialPopup, 0x110);
