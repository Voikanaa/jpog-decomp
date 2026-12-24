#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <cstddef>

class PProperties;
class PPropertyValue;

namespace Toshi
{

class TGUIComponent;
class TGUIDisplayContext;
class TGUIElement;
class TGUIFont;
class TGUIFunction;
class TGUIStyle;
class TGUITextureSection;

// Describes a class of components (TGuiInterface.dll). TGUIInterface lists them.
class TGUIComponentInfo : public TNodeList<TGUIComponentInfo>::TNode
{
public:
	TGUIComponentInfo();
	TGUIComponentInfo(const TGUIComponentInfo& other);
	~TGUIComponentInfo();
	TGUIComponentInfo& operator=(const TGUIComponentInfo& other);

	const TPCString& GetComponentName() const;
	void SetComponentName(const TPCString& name); // of the class
	const TPCString& GetComponentLabel() const;
	void SetComponentLabel(const TPCString& label); // for people
	const TClass* GetTClass() const;
	int GetElementCount() const;
	const TPCString& GetElementName(int index) const;
	void AddElementName(const TPCString& name);

private:
	TPCString m_oName;
	TPCString m_oLabel;
	const TClass* m_pClass = nullptr;
	TArray<TPCString> m_oElementNames;
	int m_iUnused = 0;
};

JPOG_ASSERT_SIZE(TGUIComponentInfo, 0x2C);

// What a widget keeps for one of its components: where it is, and what the style's components have worked out for that
// size.
class TGUIComponentCache
{
public:
	TGUIComponentCache();
	TGUIComponentCache(const TGUIComponentCache& other); // only where it is
	~TGUIComponentCache();
	TGUIComponentCache& operator=(const TGUIComponentCache& other); // likewise

	const TGUIRectangle& GetBBox() const;
	void SetBBox(const TGUIRectangle& box, const TGUIComponent* component);
	TGUIRectangle& ModifyBBox(const TGUIComponent* component);

	void* GetData(const TGUIComponent* component) const; // null if there is none
	// `component` destroys the data when it is no longer needed.
	void SetData(const TGUIComponent* component, void* data);
	void Invalidate(); // forgets all data

protected:
	class Data : public TDList<Data>::Node
	{
	public:
		const TGUIComponent* m_pComponent = nullptr;
		void* m_pData = nullptr;
	};

	Data* FindData(const TGUIComponent* component) const;

private:
	TGUIRectangle m_oBBox;
	TDList<Data> m_oData;
};

JPOG_ASSERT_SIZE(TGUIComponentCache, 0x18);

// Draws a part of a widget from a few elements, such as a frame from its corners and sides (TGuiInterface.dll). The
// virtual order matches the original vtables (symbols/vtables.csv).
class TGUIComponent : public TObject, public TNodeList<TGUIComponent>::TNode
{
public:
	TGUIComponent();
	~TGUIComponent() override;
	TGUIComponent& operator=(const TGUIComponent&) = delete;

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void* TSTDCALL operator new[](std::size_t size);
	static void TSTDCALL operator delete(void* memory);
	static void TSTDCALL operator delete[](void* memory);

	TClass& GetClass() const override;
	virtual TGUIComponent* Clone() const = 0;
	// The elements' parameters become parameters of the style.
	virtual bool Deserialise(const PProperties* properties, TGUIStyle* style);
	virtual bool Serialise(PProperties* properties, TGUIStyle* style);
	// `values` are the widget's values for the style's parameters. False if the size depends on a maximum width that
	// isn't known (-1).
	virtual bool GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
	                              short maxHeight) const = 0;

protected:
	friend class TGUIStyle;

	virtual const TGUIComponentInfo* GetComponentInfo() const = 0;

public:
	virtual TGUIElement* GetElements() = 0; // as many as the info has names

protected:
	virtual void Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
	                   TGUIComponentCache* cache) const = 0;

public:
	virtual void NotifyElementsChanged();
	virtual void DestroyCache(void* data) const; // from TGUIComponentCache

	TGUIElement& GetElement(int index);
	TGUIElement& GetElement(const TPCString& name);
	int FindElementName(const TPCString& name) const; // -1 if there is none
	bool IsReferencingTextureSection(const TGUITextureSection* section) const;
	bool IsReferencingFont(const TGUIFont* font) const;

	int GetMarginLeft() const;
	int GetMarginRight() const;
	int GetMarginTop() const;
	int GetMarginBottom() const;
	void GetMargins(int& left, int& right, int& top, int& bottom);
	// From -128 to 127.
	void SetMarginLeft(int margin);
	void SetMarginRight(int margin);
	void SetMarginTop(int margin);
	void SetMarginBottom(int margin);
	void SetMargins(int left, int right, int top, int bottom);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIComponent(const TGUIComponent& other);

	void CopyElements(TGUIElement* to, const TGUIElement* from, int count);
	// Only with a function.
	int ComputeAlphaFunction(float time) const;
	void ComputeSizeFunction(float time, TGUIRectangle& growth) const; // larger on all sides

	enum Function
	{
		FUNCTION_ALPHA,
		FUNCTION_SIZE,
		FUNCTION_COUNT,
	};

	signed char m_iMarginLeft = 0;
	signed char m_iMarginRight = 0;
	signed char m_iMarginTop = 0;
	signed char m_iMarginBottom = 0;
	TGUIFunction* m_apFunctions[FUNCTION_COUNT] = {}; // null for none

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUIComponent, 0x1C);

} // namespace Toshi
