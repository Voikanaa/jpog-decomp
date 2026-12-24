#pragma once

#include "toshi/gui/TGUIComponent.h"
#include "toshi/gui/TGUIElement.h"

// The components a style can use (TGuiInterface.dll).
namespace Toshi
{

class TGUIFormattedText;

// Corners that keep their size, and sides and a middle that fill the rest.
class TGUIFrameComponent : public TGUIComponent
{
public:
	TGUIFrameComponent();
	~TGUIFrameComponent() override;

	TClass& GetClass() const override;
	TGUIFrameComponent* Clone() const override;
	bool GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
	                      short maxHeight) const override;
	TGUIElement* GetElements() override;
	void DestroyCache(void* data) const override;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIFrameComponent(const TGUIFrameComponent& other);

	const TGUIComponentInfo* GetComponentInfo() const override;
	void Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
	           TGUIComponentCache* cache) const override;

	struct Cache
	{
		unsigned short m_uiTop = 0;
		unsigned short m_uiBottom = 0;
		unsigned short m_uiLeft = 0;
		unsigned short m_uiRight = 0;
		short m_iMiddleWidth = 0; // for the size it is drawn in
		short m_iMiddleHeight = 0;
	};

	void CalculateDimensions(PPropertyValue* values, Cache* cache) const; // without the middle

	TGUI_DATA static TGUIComponentInfo ms_component_info;

private:
	enum Element
	{
		ELEMENT_TOP_LEFT,
		ELEMENT_TOP_RIGHT,
		ELEMENT_BOTTOM_LEFT,
		ELEMENT_BOTTOM_RIGHT,
		ELEMENT_TOP,
		ELEMENT_BOTTOM,
		ELEMENT_LEFT,
		ELEMENT_RIGHT,
		ELEMENT_MIDDLE,
		ELEMENT_COUNT,
	};

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIElement m_aElements[ELEMENT_COUNT];
};

JPOG_ASSERT_SIZE(TGUIFrameComponent, 0x160);

// Two ends that keep their width, and a middle that fills the rest.
class TGUIHorizontalTripletComponent : public TGUIComponent
{
public:
	TGUIHorizontalTripletComponent();
	~TGUIHorizontalTripletComponent() override;

	TClass& GetClass() const override;
	TGUIHorizontalTripletComponent* Clone() const override;
	bool GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
	                      short maxHeight) const override;
	TGUIElement* GetElements() override;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIHorizontalTripletComponent(const TGUIHorizontalTripletComponent& other);

	const TGUIComponentInfo* GetComponentInfo() const override;
	void Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
	           TGUIComponentCache* cache) const override;

	void CalculateDimensions(PPropertyValue* values, int& height, int& left, int& middle, int& right) const;

	TGUI_DATA static TGUIComponentInfo ms_component_info;

private:
	enum Element
	{
		ELEMENT_LEFT,
		ELEMENT_MIDDLE,
		ELEMENT_RIGHT,
		ELEMENT_COUNT,
	};

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIElement m_aElements[ELEMENT_COUNT];
};

JPOG_ASSERT_SIZE(TGUIHorizontalTripletComponent, 0x88);

// A single element.
class TGUIIconComponent : public TGUIComponent
{
public:
	TGUIIconComponent();
	~TGUIIconComponent() override;

	TClass& GetClass() const override;
	TGUIIconComponent* Clone() const override;
	bool GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
	                      short maxHeight) const override;
	TGUIElement* GetElements() override;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIIconComponent(const TGUIIconComponent& other);

	const TGUIComponentInfo* GetComponentInfo() const override;
	void Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
	           TGUIComponentCache* cache) const override;

	TGUI_DATA static TGUIComponentInfo ms_component_info;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIElement m_oElement;
};

JPOG_ASSERT_SIZE(TGUIIconComponent, 0x40);

// Text of several lines.
class TGUITextComponent : public TGUIComponent
{
public:
	TGUITextComponent();
	~TGUITextComponent() override;

	TClass& GetClass() const override;
	TGUITextComponent* Clone() const override;
	bool GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
	                      short maxHeight) const override;
	TGUIElement* GetElements() override;
	void DestroyCache(void* data) const override;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUITextComponent(const TGUITextComponent& other);

	const TGUIComponentInfo* GetComponentInfo() const override;
	void Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
	           TGUIComponentCache* cache) const override;

	TGUIFormattedText* BuildCache(PPropertyValue* values, const TGUIRectangle& rectangle) const;

	TGUI_DATA static TGUIComponentInfo ms_component_info;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIElement m_oElement;
};

JPOG_ASSERT_SIZE(TGUITextComponent, 0x40);

// Two ends that keep their height, and a middle that fills the rest. It has no margins and no functions.
class TGUIVerticalTripletComponent : public TGUIComponent
{
public:
	TGUIVerticalTripletComponent();
	~TGUIVerticalTripletComponent() override;

	TClass& GetClass() const override;
	TGUIVerticalTripletComponent* Clone() const override;
	bool GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
	                      short maxHeight) const override;
	TGUIElement* GetElements() override;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIVerticalTripletComponent(const TGUIVerticalTripletComponent& other);

	const TGUIComponentInfo* GetComponentInfo() const override;
	void Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
	           TGUIComponentCache* cache) const override;

	virtual void CalculateDimensions(PPropertyValue* values, int& width, int& top, int& middle, int& bottom) const;

	TGUI_DATA static TGUIComponentInfo ms_component_info;

private:
	enum Element
	{
		ELEMENT_TOP,
		ELEMENT_MIDDLE,
		ELEMENT_BOTTOM,
		ELEMENT_COUNT,
	};

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIElement m_aElements[ELEMENT_COUNT];
};

JPOG_ASSERT_SIZE(TGUIVerticalTripletComponent, 0x88);

} // namespace Toshi
