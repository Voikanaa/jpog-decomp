#pragma once

#include "common/abi.h"
#include "game/ARootState.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/strings/TCString.h"

class PGUIDialog;

// The credits (SimJP.exe): the slides of `Credits.ini`, one after the other. Each names a dialog of `main.gui`, a
// picture and the texts of the dialog's widgets "Title1", "Person1" and so on.
class ACreditsState : public ARootState
{
public:
	explicit ACreditsState(const char* dialog = nullptr);
	~ACreditsState() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	virtual bool ShowSlide();

	bool Load(const char* file);
	bool FindSlide(int slide); // from 1; fills the dialog
	void SetDialog();          // adds it to the screen

private:
	static constexpr int MAX_TITLES = 9;
	static constexpr int MAX_PERSONS = 11;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Our names.

	static bool firstUpdate; // of the first slide

	PGUIDialog* m_pDialog; // the GUI interface owns it
	PProperties m_oSlides;
	Toshi::TCString m_oBackground;
	float m_fSlideLength = 5.0f;
	float m_fTime = 0.0f; // that the slide has been there
	int m_iSlideCount = 0;
	int m_iSlide = 1;
	Toshi::TGUIWidget* m_apTitles[MAX_TITLES] = {};
	Toshi::TGUIWidget* m_apPersons[MAX_PERSONS] = {};
};
