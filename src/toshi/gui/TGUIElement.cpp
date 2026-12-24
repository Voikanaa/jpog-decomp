#include "toshi/gui/TGUIElement.h"

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"

#include <iterator>

namespace Toshi
{

namespace
{

const char* ELEMENT_TYPE_NAMES[] = {"undefined", "texture", "label", "solid"};

// By their enumeration values.
constexpr const char* ALIGN_X_NAMES[] = {"center", "left", "right"};
constexpr const char* ALIGN_Y_NAMES[] = {"center", "top", "bottom"};
constexpr const char* FILL_NAMES[] = {"none", "repeat", "stretch"};

TPCString Name(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

// Leaves the value alone, with an error, if the property has none of the names.
template <class Enum>
void ReadEnum(TGUIInterface* interface_, const PProperties& properties, const char* property,
              const char* const (&names)[3], Enum& value)
{
	const PPropertyValue* name = properties.GetProperty(Name(property));
	if (name == nullptr)
		return;
	if (!name->IsType(PPropertyValue::TYPE_TPCSTRING))
	{
		interface_->Error(TCString("TGUIElement: Property '") + property + "' has incorrect type");
		return;
	}
	for (int i = 0; i < static_cast<int>(std::size(names)); ++i)
	{
		if (name->GetTPCString() == Name(names[i]))
		{
			value = static_cast<Enum>(i);
			return;
		}
	}
	interface_->Error(TCString("TGUIElement: Property '") + property + "' has illegal value");
}

// How far from its start something that is aligned in the space begins.
int GetAlignedOffset(TGUIAlignment alignment, int space, int size)
{
	switch (alignment)
	{
	case ALIGN_START:
		return 0;
	case ALIGN_END:
		return space - size;
	default:
		return (space - size) / 2;
	}
}

} // namespace

int TGUIElement::ms_iElementTypeCount = static_cast<int>(std::size(ELEMENT_TYPE_NAMES));
const char** TGUIElement::ms_csaElementTypeNameStr = ELEMENT_TYPE_NAMES;
TPCString* TGUIElement::ms_saElementTypeName = nullptr;

void TGUIElement::InitialiseStatic()
{
	// The interface and the components both call this. The original makes the names again and loses the first ones.
	if (ms_saElementTypeName != nullptr)
		return;
	ms_saElementTypeName = new TPCString[static_cast<std::size_t>(ms_iElementTypeCount)];
	for (int i = 0; i < ms_iElementTypeCount; ++i)
		ms_saElementTypeName[i] = Name(ms_csaElementTypeNameStr[i]);
}

void TGUIElement::DeinitialiseStatic()
{
	delete[] ms_saElementTypeName;
	ms_saElementTypeName = nullptr;
}

TGUIElement::TGUIElement()
{
}

TGUIElement::TGUIElement(const TGUIElement& other)
{
	Assign(other);
}

TGUIElement::~TGUIElement()
{
}

TGUIElement& TGUIElement::operator=(const TGUIElement& other)
{
	Assign(other);
	return *this;
}

void* TGUIElement::operator new(std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void* TGUIElement::operator new(std::size_t, void* place)
{
	return place;
}

void* TGUIElement::operator new[](std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void TGUIElement::operator delete(void* memory)
{
	TGUIDelete(memory);
}

void TGUIElement::operator delete[](void* memory)
{
	TGUIDelete(memory);
}

void TGUIElement::Assign(const TGUIElement& other)
{
	m_eType = other.m_eType;
	m_iParameter = other.m_iParameter;
	m_eAlignX = other.m_eAlignX;
	m_eFillX = other.m_eFillX;
	m_eAlignY = other.m_eAlignY;
	m_eFillY = other.m_eFillY;
	m_oColour = other.m_oColour;
	m_pTextureSection = other.m_pTextureSection;
	m_oLabel = other.m_oLabel;
}

TGUIElement& TGUIElement::Reset()
{
	*this = TGUIElement();
	return *this;
}

bool TGUIElement::Deserialise(TGUIInterface* interface_, const PProperties* properties)
{
	if (const PPropertyValue* colour = properties->GetProperty(Name("colour")))
	{
		if (colour->IsType(PPropertyValue::TYPE_UINT32))
			m_oColour = TGUIColour(colour->GetUINT32(), TGUIColour::FORMAT_ARGB);
		else
			interface_->Error(TCString("TGUIElement: Property 'colour' has incorrect type"));
	}
	ReadEnum(interface_, *properties, "alignx", ALIGN_X_NAMES, m_eAlignX);
	ReadEnum(interface_, *properties, "aligny", ALIGN_Y_NAMES, m_eAlignY);
	ReadEnum(interface_, *properties, "fillx", FILL_NAMES, m_eFillX);
	ReadEnum(interface_, *properties, "filly", FILL_NAMES, m_eFillY);

	using Read = bool (TGUIElement::*)(TGUIInterface*, const PProperties*);
	const struct
	{
		ElementType m_eType;
		Read m_fnRead;
	} types[] = {{ELEMENT_TEXTURE, &TGUIElement::DeserialiseTexture},
	             {ELEMENT_LABEL, &TGUIElement::DeserialiseLabel},
	             {ELEMENT_SOLID, &TGUIElement::DeserialiseSolid}};
	for (const auto& type : types)
	{
		const PPropertyValue* value =
		    properties->GetOptionalProperty(Name(ELEMENT_TYPE_NAMES[type.m_eType]), PPropertyValue::TYPE_PROPS);
		if (value == nullptr)
			continue;
		ChangeType(type.m_eType);
		const PProperties* typeProperties = value->GetProperties();
		// Without any, a parameter gives the picture or text.
		return typeProperties->GetPropertyCount() == 0 || (this->*type.m_fnRead)(interface_, typeProperties);
	}
	interface_->Error(TCString("TGUIElement: Invalid element type!"));
	return false;
}

bool TGUIElement::DeserialiseTexture(TGUIInterface* interface_, const PProperties* properties)
{
	const PPropertyValue* name = properties->GetProperty(Name("name"));
	if (name == nullptr)
	{
		interface_->Error(TCString("TGUIElement(Texture): Property 'name' not specified"));
		return false;
	}
	if (!name->IsType(PPropertyValue::TYPE_TPCSTRING))
	{
		interface_->Error(TCString("TGUIElement(Texture): Property 'name' has incorrect type"));
		return false;
	}
	const TGUITextureSection* section = interface_->FindTextureSection(name->GetTPCString());
	if (section == nullptr)
	{
		interface_->Error(TCString("TGUIElement(Texture): Couldn't find texture section '") +
		                  name->GetTPCString().GetCString() + "'");
		return false;
	}
	m_pTextureSection = section;
	return true;
}

bool TGUIElement::DeserialiseLabel(TGUIInterface* interface_, const PProperties* properties)
{
	const PPropertyValue* font = properties->GetProperty(Name("font"));
	if (font == nullptr)
		interface_->Error(TCString("TGUIElement(Label): Property 'font' not specified"));
	else if (!font->IsType(PPropertyValue::TYPE_TPCSTRING))
		interface_->Error(TCString("TGUIElement(Label): Property 'font' has incorrect type"));
	else
	{
		m_pFont = interface_->FindFont(font->GetTPCString());
		if (m_pFont == nullptr)
			interface_->Error(TCString("TGUIElement(Label): Couldn't find font '") + font->GetTPCString().GetCString() +
			                  "'");
	}

	if (const PPropertyValue* label = properties->GetProperty(Name("label")))
	{
		// The original takes a value of a wrong type for a text after the error.
		if (label->IsType(PPropertyValue::TYPE_TLSTRING))
			m_oLabel = label->GetTLString();
		else
			interface_->Error(TCString("TGUIElement(Label): Property 'label' has incorrect type"));
	}
	return true;
}

bool TGUIElement::DeserialiseSolid(TGUIInterface*, const PProperties*)
{
	return true;
}

bool TGUIElement::Serialise(PProperties* properties)
{
	const TGUIElement standard;
	if (m_oColour.GetARGB() != standard.m_oColour.GetARGB())
		properties->PutProperty(Name("colour"), PPropertyValue(m_oColour.GetARGB()));
	if (m_eAlignX != standard.m_eAlignX)
		properties->PutProperty(Name("alignx"), PPropertyValue(Name(ALIGN_X_NAMES[m_eAlignX])));
	if (m_eAlignY != standard.m_eAlignY)
		properties->PutProperty(Name("aligny"), PPropertyValue(Name(ALIGN_Y_NAMES[m_eAlignY])));
	if (m_eFillX != standard.m_eFillX)
		properties->PutProperty(Name("fillx"), PPropertyValue(Name(FILL_NAMES[m_eFillX])));
	if (m_eFillY != standard.m_eFillY)
		properties->PutProperty(Name("filly"), PPropertyValue(Name(FILL_NAMES[m_eFillY])));

	auto* typeProperties = new PProperties();
	properties->PutProperty(GetElementTypeName(m_eType), PPropertyValue(typeProperties));
	const bool hasParameter = m_iParameter != 0;
	if (m_eType == ELEMENT_TEXTURE)
	{
		if (!hasParameter && m_pTextureSection != nullptr)
			typeProperties->PutProperty(Name("name"), PPropertyValue(m_pTextureSection->GetName()));
	}
	else if (m_eType == ELEMENT_LABEL)
	{
		if (m_pFont != nullptr)
			typeProperties->PutProperty(Name("font"), PPropertyValue(m_pFont->GetName()));
		if (!hasParameter)
			typeProperties->PutProperty(Name("label"), PPropertyValue(m_oLabel));
	}
	return true;
}

namespace
{

// The widget's value for the element's parameter, or null to use the element's own.
const PPropertyValue* GetParameterValue(const TGUIElement& element, const PPropertyValue* values)
{
	const int parameter = element.GetParameterID();
	return parameter >= 0 && values[parameter].IsDefined() ? &values[parameter] : nullptr;
}

const TGUITextureSection* GetShownSection(const TGUIElement& element, const PPropertyValue* values)
{
	const PPropertyValue* value = GetParameterValue(element, values);
	return value != nullptr ? static_cast<const TGUITextureSection*>(value->GetTObject()) : element.GetTextureSection();
}

const TLString& GetShownLabel(const TGUIElement& element, const PPropertyValue* values)
{
	const PPropertyValue* value = GetParameterValue(element, values);
	return value != nullptr ? value->GetTLString() : element.GetLabel();
}

// Where the label is, on a single line.
TGUIRectangle GetLabelRectangle(const TGUIElement& element, const TLString& label, const TGUIRectangle& space)
{
	TGUIRectangle rectangle;
	element.GetFont()->GetStringDimensions(label.GetLocalisedString(), rectangle.iWidth, rectangle.iHeight);
	rectangle.iX = space.iX + GetAlignedOffset(element.GetAlignX(), space.iWidth, rectangle.iWidth);
	rectangle.iY = space.iY + GetAlignedOffset(element.GetAlignY(), space.iHeight, rectangle.iHeight);
	return rectangle;
}

// How one axis of a picture is drawn: a picture that fills nothing gets its own size.
TGUIAlignment AlignSection(TGUIAlignment alignment, TGUIElement::Fill fill, int sectionSize, int& position, int& size)
{
	switch (fill)
	{
	case TGUIElement::FILL_NONE:
		position += GetAlignedOffset(alignment, size, sectionSize);
		size = sectionSize;
		return ALIGN_START;
	case TGUIElement::FILL_REPEAT:
		return alignment;
	default:
		return ALIGN_STRETCH;
	}
}

} // namespace

bool TGUIElement::IsDefined() const
{
	switch (m_eType)
	{
	case ELEMENT_TEXTURE:
		return m_iParameter > 0 || m_pTextureSection != nullptr;
	case ELEMENT_LABEL:
		return m_iParameter > 0 || m_pFont != nullptr;
	default:
		return false;
	}
}

void TGUIElement::GetPreferredSize(PPropertyValue* values, int& width, int& height) const
{
	width = 0; // the original leaves them undefined for a solid
	height = 0;
	if (m_eType == ELEMENT_TEXTURE)
	{
		const TGUITextureSection* section = GetShownSection(*this, values);
		if (section != nullptr)
		{
			width = section->GetWidth();
			height = section->GetHeight();
		}
	}
	else if (m_eType == ELEMENT_LABEL && m_pFont != nullptr)
		m_pFont->GetStringDimensions(GetShownLabel(*this, values).GetLocalisedString(), width, height);
}

void TGUIElement::FormatText(PPropertyValue* values, int& width, int& height, int maxWidth, int maxHeight,
                             TGUIFormattedText* text) const
{
	if (m_eType != ELEMENT_LABEL || m_pFont == nullptr)
		return;
	const TLString& label = GetShownLabel(*this, values);
	m_pFont->BreakString(label.GetLocalisedString(), text, m_eAlignX, m_oColour, width, height, maxWidth, maxHeight);
	if (text != nullptr)
		text->SetTemporaryString(label.IsTemporary());
}

void TGUIElement::Paint(TGUIDisplayContext* context, const PPropertyValue* values, const TGUIRectangle* rectangle) const
{
	if (m_eType == ELEMENT_TEXTURE)
	{
		const TGUITextureSection* section = GetShownSection(*this, values);
		if (section != nullptr)
			PaintTextureSection(context, section, rectangle, m_oColour);
	}
	else if (m_eType == ELEMENT_LABEL && m_pFont != nullptr)
	{
		const TLString& label = GetShownLabel(*this, values);
		const TGUIRectangle position = GetLabelRectangle(*this, label, *rectangle);
		context->DrawLabel(&position, m_pFont, m_oColour, label);
	}
}

void TGUIElement::Paint(TGUIDisplayContext* context, const PPropertyValue* values, const TGUIRectangle* rectangle,
                        const TGUIRectangle* offset, const TGUIColour& colour) const
{
	TGUIColour product = colour;
	product *= m_oColour;
	if (m_eType == ELEMENT_TEXTURE)
	{
		const TGUITextureSection* section = GetShownSection(*this, values);
		if (section == nullptr)
			return;
		TGUIRectangle sum;
		sum.iX = rectangle->iX + offset->iX;
		sum.iY = rectangle->iY + offset->iY;
		sum.iWidth = rectangle->iWidth + offset->iWidth;
		sum.iHeight = rectangle->iHeight + offset->iHeight;
		PaintTextureSection(context, section, &sum, product);
	}
	else if (m_eType == ELEMENT_LABEL && m_pFont != nullptr)
	{
		const TLString& label = GetShownLabel(*this, values);
		const TGUIRectangle position = GetLabelRectangle(*this, label, *rectangle);
		context->DrawLabel(&position, m_pFont, product, label, offset);
	}
}

void TGUIElement::PaintTextureSection(TGUIDisplayContext* context, const TGUITextureSection* section,
                                      const TGUIRectangle* rectangle, const TGUIColour& colour) const
{
	const bool turned = section->GetRotation() % 2 != 0;
	const int sectionWidth = turned ? section->GetHeight() : section->GetWidth();
	const int sectionHeight = turned ? section->GetWidth() : section->GetHeight();
	TGUIRectangle position = *rectangle;
	const TGUIAlignment alignX = AlignSection(m_eAlignX, m_eFillX, sectionWidth, position.iX, position.iWidth);
	const TGUIAlignment alignY = AlignSection(m_eAlignY, m_eFillY, sectionHeight, position.iY, position.iHeight);
	context->DrawTextureSection(section, colour, position.iX, position.iY, position.iWidth, position.iHeight, alignX,
	                            alignY);
}

TGUIElement::ElementType TGUIElement::GetElementType() const
{
	return m_eType;
}

void TGUIElement::ChangeType(ElementType type)
{
	if (type == m_eType)
		return;
	m_eType = type;
	m_pTextureSection = nullptr;
	m_oLabel = TLString();
}

int TGUIElement::GetElementTypeCount()
{
	return ms_iElementTypeCount;
}

const TPCString& TGUIElement::GetElementTypeName(ElementType type)
{
	return ms_saElementTypeName[type];
}

int TGUIElement::GetParameterID() const
{
	return m_iParameter - 1;
}

const TClass* TGUIElement::GetParameterType() const
{
	switch (m_eType)
	{
	case ELEMENT_TEXTURE:
		return &TGUITextureSection::m_sClass;
	case ELEMENT_LABEL:
		return PPropertyValue::TYPE_TLSTRING;
	default:
		return PPropertyValue::TYPE_UNDEF;
	}
}

TGUIElement& TGUIElement::SetParameter(int parameter)
{
	m_iParameter = parameter + 1;
	return *this;
}

const TGUITextureSection* TGUIElement::GetTextureSection() const
{
	return m_pTextureSection;
}

const TLString& TGUIElement::GetLabel() const
{
	return m_oLabel;
}

TLString& TGUIElement::GetLabelInternal()
{
	return m_oLabel;
}

const TGUIFont* TGUIElement::GetFont() const
{
	return m_pFont;
}

const TGUIColour& TGUIElement::GetColour() const
{
	return m_oColour;
}

TGUIAlignment TGUIElement::GetAlignX() const
{
	return m_eAlignX;
}

TGUIAlignment TGUIElement::GetAlignY() const
{
	return m_eAlignY;
}

TGUIElement::Fill TGUIElement::GetFillX() const
{
	return m_eFillX;
}

TGUIElement::Fill TGUIElement::GetFillY() const
{
	return m_eFillY;
}

TGUIElement& TGUIElement::SetTextureSection()
{
	ChangeType(ELEMENT_TEXTURE);
	return *this;
}

TGUIElement& TGUIElement::SetTextureSection(const TGUITextureSection* section)
{
	ChangeType(ELEMENT_TEXTURE);
	m_pTextureSection = section;
	return *this;
}

TGUIElement& TGUIElement::SetLabel(const TLString& label)
{
	ChangeType(ELEMENT_LABEL);
	m_oLabel = label;
	return *this;
}

TGUIElement& TGUIElement::SetFont(const TGUIFont* font)
{
	ChangeType(ELEMENT_LABEL);
	m_pFont = font;
	return *this;
}

TGUIElement& TGUIElement::SetColour(const TGUIColour& colour)
{
	m_oColour = colour;
	return *this;
}

TGUIElement& TGUIElement::SetAlignX(TGUIAlignment alignment)
{
	m_eAlignX = alignment;
	return *this;
}

TGUIElement& TGUIElement::SetAlignY(TGUIAlignment alignment)
{
	m_eAlignY = alignment;
	return *this;
}

TGUIElement& TGUIElement::SetFillX(Fill fill)
{
	m_eFillX = fill;
	return *this;
}

TGUIElement& TGUIElement::SetFillY(Fill fill)
{
	m_eFillY = fill;
	return *this;
}

} // namespace Toshi
