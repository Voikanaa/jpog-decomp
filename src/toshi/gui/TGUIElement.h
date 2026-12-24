#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <cstddef>

class PProperties;
class PPropertyValue;

namespace Toshi
{

class TClass;
class TGUIDisplayContext;
class TGUIFont;
class TGUIFormattedText;
class TGUIInterface;
class TGUITextureSection;

// What one part of a component shows: a picture or a text (TGuiInterface.dll). A parameter of the style can take the
// place of the picture or the text; `values` are the widget's values for the parameters.
class TGUIElement
{
public:
	enum ElementType
	{
		ELEMENT_NONE,
		ELEMENT_TEXTURE,
		ELEMENT_LABEL,
		ELEMENT_SOLID, // nothing draws it
	};
	enum Fill
	{
		FILL_NONE,
		FILL_REPEAT,
		FILL_STRETCH,
	};

	TGUIElement();
	TGUIElement(const TGUIElement& other);
	~TGUIElement();
	TGUIElement& operator=(const TGUIElement& other);

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void* TSTDCALL operator new[](std::size_t size);
	static void TSTDCALL operator delete(void* memory);
	static void TSTDCALL operator delete[](void* memory);

	// TGUIComponent calls them.
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIElement& Reset();
	bool Deserialise(TGUIInterface* interface_, const PProperties* properties);
	bool DeserialiseTexture(TGUIInterface* interface_, const PProperties* properties);
	bool DeserialiseLabel(TGUIInterface* interface_, const PProperties* properties);
	bool DeserialiseSolid(TGUIInterface* interface_, const PProperties* properties);
	bool Serialise(PProperties* properties);

	bool IsDefined() const; // whether there is something to show
	void GetPreferredSize(PPropertyValue* values, int& width, int& height) const;
	// Breaks the label into lines that fit; `text` can be null.
	void FormatText(PPropertyValue* values, int& width, int& height, int maxWidth, int maxHeight,
	                TGUIFormattedText* text) const;
	void Paint(TGUIDisplayContext* context, const PPropertyValue* values, const TGUIRectangle* rectangle) const;
	// Moved and enlarged by `offset`, and multiplied by the colour.
	void Paint(TGUIDisplayContext* context, const PPropertyValue* values, const TGUIRectangle* rectangle,
	           const TGUIRectangle* offset, const TGUIColour& colour) const;

	ElementType GetElementType() const;
	void ChangeType(ElementType type);
	static int TSTDCALL GetElementTypeCount();
	static const TPCString& TSTDCALL GetElementTypeName(ElementType type);

	// The style's parameter, or -1.
	int GetParameterID() const;
	const TClass* GetParameterType() const;
	TGUIElement& SetParameter(int parameter);

	const TGUITextureSection* GetTextureSection() const;
	const TLString& GetLabel() const;
	const TGUIFont* GetFont() const;
	const TGUIColour& GetColour() const;
	TGUIAlignment GetAlignX() const;
	TGUIAlignment GetAlignY() const;
	Fill GetFillX() const;
	Fill GetFillY() const;
	TGUIElement& SetTextureSection(); // none yet
	TGUIElement& SetTextureSection(const TGUITextureSection* section);
	TGUIElement& SetLabel(const TLString& label);
	TGUIElement& SetFont(const TGUIFont* font);
	TGUIElement& SetColour(const TGUIColour& colour);
	TGUIElement& SetAlignX(TGUIAlignment alignment);
	TGUIElement& SetAlignY(TGUIAlignment alignment);
	TGUIElement& SetFillX(Fill fill);
	TGUIElement& SetFillY(Fill fill);

protected:
	void Assign(const TGUIElement& other);
	TLString& GetLabelInternal();
	void PaintTextureSection(TGUIDisplayContext* context, const TGUITextureSection* section,
	                         const TGUIRectangle* rectangle, const TGUIColour& colour) const;

	TGUI_DATA static int ms_iElementTypeCount;
	TGUI_DATA static const char** ms_csaElementTypeNameStr;
	TGUI_DATA static TPCString* ms_saElementTypeName;

private:
	ElementType m_eType = ELEMENT_NONE;
	int m_iParameter = 0; // from 1, 0 is none
	TGUIAlignment m_eAlignX = ALIGN_CENTRE;
	Fill m_eFillX = FILL_REPEAT;
	TGUIAlignment m_eAlignY = ALIGN_CENTRE;
	Fill m_eFillY = FILL_REPEAT;
	TGUIColour m_oColour;
	union
	{
		const TGUITextureSection* m_pTextureSection = nullptr; // of a picture
		const TGUIFont* m_pFont;                               // of a label
	};
	TLString m_oLabel;
};

JPOG_ASSERT_SIZE(TGUIElement, 0x24);

} // namespace Toshi
