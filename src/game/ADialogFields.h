#pragma once

#include "game/ADialogField.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"

#include <memory>

class PGUIButton;
class PGUIPanel;
class PGUISliderBar;

namespace Toshi
{
class TGUIActionEvent;
class TGUITextureSection;
class TGUIValueChangeEvent;
class TGUIWidget;
class TGUIWidgetInputEvent;
} // namespace Toshi

// The kinds of fields that the dialogs have (SimJP.exe). The `.gui` files name them by their class.

// Shows a text or a number: with a format, or a text for each number.
class ADialogLabelField : public ADialogField
{
public:
	ADialogLabelField();
	explicit ADialogLabelField(const char* name);
	ADialogLabelField(const char* name, ParamTransformFunction transform);
	ADialogLabelField(const char* name, int* labels, int labelCount); // the numbers of the texts
	ADialogLabelField(const char* name, int format);                  // the number of the text
	ADialogLabelField(const char* name, Toshi::TLString format);
	ADialogLabelField(const char* name, const unsigned short* format);
	ADialogLabelField(const char* name, const unsigned short* format, ParamTransformFunction transform);
	~ADialogLabelField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

	Toshi::TGUIWidget* m_pWidget = nullptr;
	std::unique_ptr<Toshi::TLString[]> m_aLabels;
	int m_iLabelCount = 0;
	Toshi::TLString m_sFormat;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ADialogLabelField, 0x30);

// A label whose value the player makes smaller or larger, with the keys or a slider that springs back.
class ADialogCycleField : public ADialogLabelField
{
public:
	ADialogCycleField();
	explicit ADialogCycleField(const char* name);
	ADialogCycleField(const char* name, ParamTransformFunction transform);
	ADialogCycleField(const char* name, int* labels, int labelCount);
	ADialogCycleField(const char* name, int format);
	ADialogCycleField(const char* name, const unsigned short* format);
	~ADialogCycleField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;

	static bool TSTDCALL OnInputEvent(ADialogCycleField* field, Toshi::TGUIWidget* widget,
	                                  Toshi::TGUIWidgetInputEvent* event);
	static bool TSTDCALL OnValueChange(ADialogCycleField* field, PGUISliderBar* slider,
	                                   Toshi::TGUIValueChangeEvent* event);

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TListener<ADialogCycleField, PGUISliderBar, Toshi::TGUIValueChangeEvent> m_oValueListener;
	Toshi::TListener<ADialogCycleField, Toshi::TGUIWidget, Toshi::TGUIWidgetInputEvent> m_oInputListener;
};

JPOG_ASSERT_SIZE(ADialogCycleField, 0x58);

// A button.
class ADialogCommandField : public ADialogField
{
public:
	ADialogCommandField();
	explicit ADialogCommandField(const char* name);
	~ADialogCommandField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;
	void Update(AUnit* unit) override; // it is only enabled if its value can change

	static bool TSTDCALL OnActionEvent(ADialogCommandField* field, PGUIButton* button, Toshi::TGUIActionEvent* event);

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TListener<ADialogCommandField, PGUIButton, Toshi::TGUIActionEvent> m_oActionListener;
	PGUIButton* m_pButton = nullptr;
};

JPOG_ASSERT_SIZE(ADialogCommandField, 0x38);

// A button that stays down: yes or no.
class ADialogToggleField : public ADialogField
{
public:
	ADialogToggleField();
	explicit ADialogToggleField(const char* name);
	~ADialogToggleField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;
	void Update(AUnit* unit) override;

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;
	static bool TSTDCALL OnActionEvent(ADialogToggleField* field, PGUIButton* button, Toshi::TGUIActionEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TListener<ADialogToggleField, PGUIButton, Toshi::TGUIActionEvent> m_oActionListener;
	PGUIButton* m_pButton = nullptr;
};

JPOG_ASSERT_SIZE(ADialogToggleField, 0x38);

// A slider.
class ADialogSliderField : public ADialogField
{
public:
	ADialogSliderField();
	ADialogSliderField(const char* name, float minimum, float maximum, float step, ParamTransformFunction transform);
	~ADialogSliderField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;
	static bool TSTDCALL OnSliderChange(ADialogSliderField* field, PGUISliderBar* slider,
	                                    Toshi::TGUIValueChangeEvent* event);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TListener<ADialogSliderField, PGUISliderBar, Toshi::TGUIValueChangeEvent> m_oValueListener;
	PGUISliderBar* m_pSlider = nullptr;
	float m_fMinimum = 0.0f; // the original leaves the three undefined
	float m_fMaximum = 0.0f;
	float m_fStep = 0.0f;
};

JPOG_ASSERT_SIZE(ADialogSliderField, 0x44);

// One of up to eight pictures, by a number, or by yes or no: with no there is none.
class ADialogPictureField : public ADialogField
{
public:
	ADialogPictureField();
	explicit ADialogPictureField(const char* name);
	~ADialogPictureField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;

	void AddPicture(const char* name);

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetPicture(const Toshi::TPCString& name);

	static constexpr int MAX_PICTURES = 8;

	Toshi::TGUIWidget* m_pWidget = nullptr;
	int m_iPicture = -2; // that is shown; -1 is none
	int m_iPictureCount = 0;
	Toshi::TPCString m_aPictures[MAX_PICTURES];
};

JPOG_ASSERT_SIZE(ADialogPictureField, 0x4C);

// The icon of an upgrade of a building, which is enabled once the building has it. Not in the files: dialogs create it.
class ADialogUpgradeField : public ADialogField
{
public:
	ADialogUpgradeField();
	explicit ADialogUpgradeField(const char* name);
	~ADialogUpgradeField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override; // false
	void Connect(AGameDialog* dialog) override;
	void Update(AUnit* unit) override;

	void Create(const Toshi::TPCString& name, Toshi::TGUITextureSection* icon);

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	PGUIPanel* m_pIcon = nullptr;
};

JPOG_ASSERT_SIZE(ADialogUpgradeField, 0x24);

// How many species and dinosaurs of each kind can be seen from a building.
class ADialogVisibleDinosField : public ADialogField
{
public:
	ADialogVisibleDinosField();
	~ADialogVisibleDinosField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;
	void Update(AUnit* unit) override;

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static constexpr int KIND_COUNT = 4;

	struct Widgets
	{
		Toshi::TGUIWidget* pIcon = nullptr;
		Toshi::TGUIWidget* pSpeciesCount = nullptr;
		Toshi::TGUIWidget* pDinoCount = nullptr;
	};
	Widgets m_aWidgets[KIND_COUNT];
};

JPOG_ASSERT_SIZE(ADialogVisibleDinosField, 0x50);

// A face that shows how content the visitors are, from 0 to 2.
class ADialogVisitorFeedbackField : public ADialogField
{
public:
	ADialogVisitorFeedbackField();
	~ADialogVisitorFeedbackField() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Deserialise(const char* name, const PProperties* properties) override;
	void Connect(AGameDialog* dialog) override;

protected:
	void UpdateImpl(const PPropertyValue& value, bool canDecrease, bool canIncrease) override;

	static Toshi::TGUITextureSection* ms_pFeedbackIcon[3];

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TGUIWidget* m_pWidget = nullptr;
};

JPOG_ASSERT_SIZE(ADialogVisitorFeedbackField, 0x24);
