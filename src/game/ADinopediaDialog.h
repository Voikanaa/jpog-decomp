#pragma once

#include "game/AFullScreenDialog.h"

#include <memory>

// A page of the Dinopedia (SimJP.exe), which ADinopediaState shows. Some lead to others.
class ADinopediaDialog : public AFullScreenDialog
{
	JPOG_DECLARE_GAME_CLASS()

public:
	// What ADinopediaState has buttons for. Our names.
	enum DINOPEDIA_TYPE : int
	{
		DINOPEDIA_OTHER = 0,
		DINOPEDIA_MAIN = 1,
		DINOPEDIA_MENU = 2,
		DINOPEDIA_PICTURE = 3,
		DINOPEDIA_TEXT = 4,
		DINOPEDIA_LIST = 5
	};

	ADinopediaDialog();
	explicit ADinopediaDialog(const char* name);
	~ADinopediaDialog() override;

	bool OnActivate() override;
	bool OnDeactivate() override;
	bool OnUpdate(float deltaTime) override;

	virtual DINOPEDIA_TYPE GetType() const;
	virtual const Toshi::TClass& GetNextDialog() const; // that the player chose; ADinopediaDialog itself for none
	virtual void Reset();
	// The keys, which choose one of the dialogs or turn the pages.
	virtual void HandleUp();
	virtual void HandleDown();
	virtual void HandleLeft();
	virtual void HandleRight();
	virtual void NextPage();
	virtual void PrevPage();
	virtual void UpdatePage();

protected:
	virtual void SetCurDialog(int index);
	int GetNumDialogs() const;

	int m_iCurDialog = 0;
	int m_iNumDialogs = 0;
	std::unique_ptr<const Toshi::TClass*[]> m_apDialogs; // that it leads to
};
