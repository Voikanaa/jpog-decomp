#pragma once

#include "game/ADinopediaDialog.h"
#include "game/PushButtonListener.h"

namespace Toshi
{
class TGUITextureSection;
class TGUIWidget;
} // namespace Toshi

namespace jpog
{
struct DinopediaText;
}

// Pages of text about a subject, with two pictures (SimJP.exe).
class ADinopediaTextDialog : public ADinopediaDialog
{
	JPOG_DECLARE_GAME_CLASS()

	friend struct jpog::DinopediaText;

public:
	ADinopediaTextDialog();
	explicit ADinopediaTextDialog(const char* name); // not used
	~ADinopediaTextDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;
	void HandleUp() override;
	void HandleDown() override;
	void NextPage() override;
	void PrevPage() override;
	void UpdatePage() override; // the pictures; the subclasses set the texts

	static bool TSTDCALL OnScrollDown(ADinopediaTextDialog* dialog, PGUIPushButton* button,
	                                  Toshi::TGUIActionEvent* event);
	static bool TSTDCALL OnScrollUp(ADinopediaTextDialog* dialog, PGUIPushButton* button,
	                                Toshi::TGUIActionEvent* event);

protected:
	jpog::PushButtonListener<ADinopediaTextDialog> m_oScrollUpListener;
	jpog::PushButtonListener<ADinopediaTextDialog> m_oScrollDownListener;
	Toshi::TGUIWidget* m_pHeading = nullptr; // of the subject
	Toshi::TGUIWidget* m_pPageHeading = nullptr;
	Toshi::TGUIWidget* m_pText = nullptr;
	Toshi::TGUIWidget* m_pIcon1 = nullptr;
	Toshi::TGUIWidget* m_pIcon2 = nullptr;
	Toshi::TGUIWidget* m_pScrollUp = nullptr;
	Toshi::TGUIWidget* m_pScrollDown = nullptr;
	Toshi::TGUITextureSection* m_pPicture1 = nullptr;
	Toshi::TGUITextureSection* m_pPicture2 = nullptr;
	int m_iPage = 0;
	int m_iPageCount = 0;
};

// How dinosaurs are made.
class ADinopediaDNADialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaDNADialog();
	~ADinopediaDNADialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// Which species get on.
class ADinopediaCompanionsDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaCompanionsDialog();
	~ADinopediaCompanionsDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// What dinosaurs eat.
class ADinopediaDietDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaDietDialog();
	~ADinopediaDietDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// The diseases, and how to treat them. Each page has its own picture.
class ADinopediaDiseasesDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaDiseasesDialog();
	~ADinopediaDiseasesDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// The weather, the ground and keeping the park clean.
class ADinopediaEnvironmentDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaEnvironmentDialog();
	~ADinopediaEnvironmentDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// When the dinosaurs lived.
class ADinopediaErasDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaErasDialog();
	~ADinopediaErasDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// What visitors want to see.
class ADinopediaExperienceDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaExperienceDialog();
	~ADinopediaExperienceDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// Not used: its page shows only the heading.
class ADinopediaSecurityDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaSecurityDialog();
	~ADinopediaSecurityDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// Storms and escaped dinosaurs.
class ADinopediaSecurityMeasuresDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaSecurityMeasuresDialog();
	~ADinopediaSecurityMeasuresDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};

// What visitors need.
class ADinopediaVisitorDialog : public ADinopediaTextDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ADinopediaVisitorDialog();
	~ADinopediaVisitorDialog() override;

	DINOPEDIA_TYPE GetType() const override;
	void UpdatePage() override;
};
