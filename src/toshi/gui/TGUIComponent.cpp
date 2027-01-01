#include "toshi/gui/TGUIComponent.h"

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIElement.h"
#include "toshi/gui/TGUIFunction.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <memory>

namespace Toshi
{

namespace
{

constexpr const char* FUNCTION_NAMES[] = {"alpha", "size"};

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

void ReadMargin(const PProperties& properties, const char* name, signed char& margin)
{
	if (const PPropertyValue* value = properties.GetOptionalProperty(Name(name), PPropertyValue::TYPE_INT))
		margin = static_cast<signed char>(value->GetInteger());
}

void WriteMargin(PProperties& properties, const char* name, int margin)
{
	if (margin != 0)
		properties.PutProperty(Name(name), PPropertyValue(margin));
}

// Makes the element show a parameter of the style, which is declared if it's new. False after an error.
bool ReadParameter(const PProperties& properties, TGUIStyle& style, TGUIElement& element)
{
	const PPropertyValue* name = properties.GetOptionalProperty(Name("param"), PPropertyValue::TYPE_TPCSTRING);
	if (name == nullptr)
		return true;
	const TPCString& parameter = name->GetTPCString();
	int index = style.FindParameter(parameter);
	if (index == -1 || style.GetParameterInfo(index)->GetType() == PPropertyValue::TYPE_UNDEF)
		index = style.DeclareParameter(parameter, element.GetParameterType());
	else if (style.GetParameterInfo(index)->GetType() != element.GetParameterType())
	{
		style.GetInterface()->Error(TCString("TGUIComponent: Element parameter '") + parameter.GetCString() +
		                            "' for element already declared in style with different type");
		return false;
	}
	element.SetParameter(index);
	return true;
}

// Null after an error.
TGUIFunction* ReadFunction(const PProperties& properties, const char* name, TGUIInterface& interface_)
{
	const PPropertyValue* type = properties.GetRequiredProperty(Name("type"), PPropertyValue::TYPE_TPCSTRING);
	if (type == nullptr)
	{
		interface_.Error(TCString("TGUIComponent: Unspecified type for function '") + name + "'");
		return nullptr;
	}
	const TCString& typeName = type->GetTPCString().GetCString();
	const TClass* functionClass = TClass::Find(typeName.GetString(0), &TGUIFunction::m_sClass);
	std::unique_ptr<TGUIFunction> function;
	if (functionClass != nullptr)
		function.reset(static_cast<TGUIFunction*>(functionClass->CreateObject()));
	if (function == nullptr) // the original crashes for TGUIFunction, which is abstract
	{
		interface_.Error(TCString("TGUIComponent: Unknown function type '") + typeName + "'");
		return nullptr;
	}
	return function->Deserialise(&properties) ? function.release() : nullptr;
}

} // namespace

// TGUIComponentInfo

TGUIComponentInfo::TGUIComponentInfo() : m_oElementNames(3, 0)
{
}

// The copy isn't in the list; the original copies the links too.
TGUIComponentInfo::TGUIComponentInfo(const TGUIComponentInfo& other) : TGUIComponentInfo()
{
	*this = other;
}

TGUIComponentInfo::~TGUIComponentInfo()
{
	if (List() != nullptr)
		List()->Remove(this);
}

TGUIComponentInfo& TGUIComponentInfo::operator=(const TGUIComponentInfo& other)
{
	m_oName = other.m_oName;
	m_oLabel = other.m_oLabel;
	m_pClass = other.m_pClass;
	m_oElementNames = other.m_oElementNames;
	m_iUnused = other.m_iUnused;
	return *this;
}

const TPCString& TGUIComponentInfo::GetComponentName() const
{
	return m_oName;
}

void TGUIComponentInfo::SetComponentName(const TPCString& name)
{
	m_oName = name;
	m_pClass = TClass::Find(name.GetCString().GetString(0), nullptr);
}

const TPCString& TGUIComponentInfo::GetComponentLabel() const
{
	return m_oLabel;
}

void TGUIComponentInfo::SetComponentLabel(const TPCString& label)
{
	m_oLabel = label;
}

const TClass* TGUIComponentInfo::GetTClass() const
{
	return m_pClass;
}

int TGUIComponentInfo::GetElementCount() const
{
	return m_oElementNames.GetNumElements();
}

const TPCString& TGUIComponentInfo::GetElementName(int index) const
{
	return m_oElementNames[index];
}

void TGUIComponentInfo::AddElementName(const TPCString& name)
{
	m_oElementNames.Push(name);
}

// TGUIComponentCache

TGUIComponentCache::TGUIComponentCache()
{
}

TGUIComponentCache::TGUIComponentCache(const TGUIComponentCache& other) : m_oBBox(other.m_oBBox)
{
}

TGUIComponentCache::~TGUIComponentCache()
{
	Invalidate();
}

TGUIComponentCache& TGUIComponentCache::operator=(const TGUIComponentCache& other)
{
	m_oBBox = other.m_oBBox;
	Invalidate();
	return *this;
}

const TGUIRectangle& TGUIComponentCache::GetBBox() const
{
	return m_oBBox;
}

void TGUIComponentCache::SetBBox(const TGUIRectangle& box, const TGUIComponent*)
{
	if (box.iWidth != m_oBBox.iWidth || box.iHeight != m_oBBox.iHeight)
		Invalidate();
	m_oBBox = box;
}

TGUIRectangle& TGUIComponentCache::ModifyBBox(const TGUIComponent*)
{
	Invalidate();
	return m_oBBox;
}

void* TGUIComponentCache::GetData(const TGUIComponent* component) const
{
	const Data* data = FindData(component);
	return data != nullptr ? data->m_pData : nullptr;
}

void TGUIComponentCache::SetData(const TGUIComponent* component, void* data)
{
	Data* entry = FindData(component);
	if (entry == nullptr)
	{
		entry = new Data();
		entry->m_pComponent = component;
		m_oData.InsertHead(entry);
	}
	else if (entry->m_pData != nullptr)
		component->DestroyCache(entry->m_pData);
	entry->m_pData = data;
}

void TGUIComponentCache::Invalidate()
{
	while (Data* entry = m_oData.Head())
	{
		entry->m_pComponent->DestroyCache(entry->m_pData);
		TDList<Data>::Remove(entry);
		delete entry;
	}
}

TGUIComponentCache::Data* TGUIComponentCache::FindData(const TGUIComponent* component) const
{
	for (Data* entry = m_oData.Head(); entry != nullptr; entry = m_oData.Next(entry))
	{
		if (entry->m_pComponent == component)
			return entry;
	}
	return nullptr;
}

// TGUIComponent

JPOG_DEFINE_CLASS_COMMON(TGUIComponent, TObject)

TObject* TGUIComponent::CreateObject()
{
	return nullptr;
}

TObject* TGUIComponent::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TGUIComponent::InitialiseStatic()
{
	TGUIElement::InitialiseStatic();
}

void TGUIComponent::DeinitialiseStatic()
{
	TGUIElement::DeinitialiseStatic();
}

TGUIComponent::TGUIComponent()
{
}

TGUIComponent::TGUIComponent(const TGUIComponent& other)
    : TObject(), TNode(), m_iMarginLeft(other.m_iMarginLeft), m_iMarginRight(other.m_iMarginRight),
      m_iMarginTop(other.m_iMarginTop), m_iMarginBottom(other.m_iMarginBottom)
{
	for (int i = 0; i < FUNCTION_COUNT; ++i)
	{
		if (other.m_apFunctions[i] != nullptr)
			m_apFunctions[i] = other.m_apFunctions[i]->Clone();
	}
}

TGUIComponent::~TGUIComponent()
{
	for (TGUIFunction* function : m_apFunctions)
		delete function;
}

void* TGUIComponent::operator new(std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void* TGUIComponent::operator new(std::size_t, void* place)
{
	return place;
}

void* TGUIComponent::operator new[](std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void TGUIComponent::operator delete(void* memory)
{
	TGUIDelete(memory);
}

void TGUIComponent::operator delete[](void* memory)
{
	TGUIDelete(memory);
}

bool TGUIComponent::Deserialise(const PProperties* properties, TGUIStyle* style)
{
	ReadMargin(*properties, "marginleft", m_iMarginLeft);
	ReadMargin(*properties, "marginright", m_iMarginRight);
	ReadMargin(*properties, "margintop", m_iMarginTop);
	ReadMargin(*properties, "marginbottom", m_iMarginBottom);

	const TGUIComponentInfo* info = GetComponentInfo();
	TGUIElement* elements = GetElements();
	for (int i = 0; i < info->GetElementCount(); ++i)
	{
		const PPropertyValue* value =
		    properties->GetOptionalProperty(Name("element"), info->GetElementName(i), PPropertyValue::TYPE_PROPS);
		if (value == nullptr)
			continue;
		const PProperties* elementProperties = value->GetProperties();
		// An element that is wrong has told so; the rest is still used.
		if (elements[i].Deserialise(style->GetInterface(), elementProperties) &&
		    !ReadParameter(*elementProperties, *style, elements[i]))
			return false;
	}

	for (int i = 0; i < FUNCTION_COUNT; ++i)
	{
		const PPropertyValue* value =
		    properties->GetOptionalProperty(Name("function"), Name(FUNCTION_NAMES[i]), PPropertyValue::TYPE_PROPS);
		if (value == nullptr)
			continue;
		TGUIFunction* function = ReadFunction(*value->GetProperties(), FUNCTION_NAMES[i], *style->GetInterface());
		if (function == nullptr)
			return false;
		delete m_apFunctions[i];
		m_apFunctions[i] = function;
	}
	return true;
}

bool TGUIComponent::Serialise(PProperties* properties, TGUIStyle* style)
{
	const TGUIComponentInfo* info = GetComponentInfo();
	properties->PutProperty(Name("type"), PPropertyValue(info->GetComponentName()));
	WriteMargin(*properties, "marginleft", m_iMarginLeft);
	WriteMargin(*properties, "marginright", m_iMarginRight);
	WriteMargin(*properties, "margintop", m_iMarginTop);
	WriteMargin(*properties, "marginbottom", m_iMarginBottom);

	TGUIElement* elements = GetElements();
	for (int i = 0; i < info->GetElementCount(); ++i)
	{
		TGUIElement& element = elements[i];
		if (element.GetElementType() == TGUIElement::ELEMENT_NONE)
			continue;
		auto* elementProperties = new PProperties();
		properties->PutProperty(Name("element"), info->GetElementName(i), PPropertyValue(elementProperties));
		if (!element.Serialise(elementProperties))
			return false;
		if (element.GetParameterID() >= 0)
			elementProperties->PutProperty(
			    Name("param"), PPropertyValue(style->GetParameterInfo(element.GetParameterID())->GetName()));
	}

	for (int i = 0; i < FUNCTION_COUNT; ++i)
	{
		TGUIFunction* function = m_apFunctions[i];
		if (function == nullptr)
			continue;
		auto* functionProperties = new PProperties();
		properties->PutProperty(Name("function"), Name(FUNCTION_NAMES[i]), PPropertyValue(functionProperties));
		functionProperties->PutProperty(Name("type"), PPropertyValue(Name(function->GetClass().GetName())));
		if (!function->Serialise(functionProperties))
			return false;
	}
	return true;
}

void TGUIComponent::NotifyElementsChanged()
{
}

void TGUIComponent::DestroyCache(void*) const
{
}

TGUIElement& TGUIComponent::GetElement(int index)
{
	return GetElements()[index];
}

TGUIElement& TGUIComponent::GetElement(const TPCString& name)
{
	return GetElement(FindElementName(name));
}

int TGUIComponent::FindElementName(const TPCString& name) const
{
	const TGUIComponentInfo* info = GetComponentInfo();
	for (int i = 0; i < info->GetElementCount(); ++i)
	{
		if (info->GetElementName(i) == name)
			return i;
	}
	return -1;
}

bool TGUIComponent::IsReferencingTextureSection(const TGUITextureSection* section) const
{
	const TGUIElement* elements = const_cast<TGUIComponent*>(this)->GetElements();
	for (int i = 0; i < GetComponentInfo()->GetElementCount(); ++i)
	{
		if (elements[i].GetElementType() == TGUIElement::ELEMENT_TEXTURE && elements[i].GetTextureSection() == section)
			return true;
	}
	return false;
}

bool TGUIComponent::IsReferencingFont(const TGUIFont* font) const
{
	const TGUIElement* elements = const_cast<TGUIComponent*>(this)->GetElements();
	for (int i = 0; i < GetComponentInfo()->GetElementCount(); ++i)
	{
		if (elements[i].GetElementType() == TGUIElement::ELEMENT_LABEL && elements[i].GetFont() == font)
			return true;
	}
	return false;
}

int TGUIComponent::GetMarginLeft() const
{
	return m_iMarginLeft;
}

int TGUIComponent::GetMarginRight() const
{
	return m_iMarginRight;
}

int TGUIComponent::GetMarginTop() const
{
	return m_iMarginTop;
}

int TGUIComponent::GetMarginBottom() const
{
	return m_iMarginBottom;
}

void TGUIComponent::GetMargins(int& left, int& right, int& top, int& bottom)
{
	left = m_iMarginLeft;
	right = m_iMarginRight;
	top = m_iMarginTop;
	bottom = m_iMarginBottom;
}

void TGUIComponent::SetMarginLeft(int margin)
{
	m_iMarginLeft = static_cast<signed char>(margin);
}

void TGUIComponent::SetMarginRight(int margin)
{
	m_iMarginRight = static_cast<signed char>(margin);
}

void TGUIComponent::SetMarginTop(int margin)
{
	m_iMarginTop = static_cast<signed char>(margin);
}

void TGUIComponent::SetMarginBottom(int margin)
{
	m_iMarginBottom = static_cast<signed char>(margin);
}

void TGUIComponent::SetMargins(int left, int right, int top, int bottom)
{
	SetMarginLeft(left);
	SetMarginRight(right);
	SetMarginTop(top);
	SetMarginBottom(bottom);
}

void TGUIComponent::CopyElements(TGUIElement* to, const TGUIElement* from, int count)
{
	for (int i = 0; i < count; ++i)
		to[i] = from[i];
}

int TGUIComponent::ComputeAlphaFunction(float time) const
{
	// Quirk `gui-alpha-byte`: only the lowest byte is kept before the limits, so values outside 0 to 1 give other
	// alphas.
	const auto whole = static_cast<std::int64_t>(m_apFunctions[FUNCTION_ALPHA]->Compute(time) * 255.0f);
	int alpha = static_cast<unsigned char>(whole);
	TMath::Clip(alpha, 0, 255);
	return alpha;
}

void TGUIComponent::ComputeSizeFunction(float time, TGUIRectangle& growth) const
{
	const int size = static_cast<int>(m_apFunctions[FUNCTION_SIZE]->Compute(time));
	growth.iX = -size / 2;
	growth.iY = -size / 2;
	growth.iWidth = size;
	growth.iHeight = size;
}

} // namespace Toshi
