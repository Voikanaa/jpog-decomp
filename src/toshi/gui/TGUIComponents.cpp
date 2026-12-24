#include "toshi/gui/TGUIComponents.h"

#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <initializer_list>

namespace Toshi
{

namespace
{

void DescribeClass(TGUIComponentInfo& info, const char* name, const char* label,
                   std::initializer_list<const char*> elements)
{
	TCStringPool* pool = TSystem::GetCStringPool();
	for (const char* element : elements)
		info.AddElementName(pool->Get(element));
	info.SetComponentName(pool->Get(name));
	info.SetComponentLabel(pool->Get(label));
	TGUIInterface::AddComponentClass(&info);
}

// Draws elements, with what a component's functions change.
class ElementPainter
{
public:
	ElementPainter(TGUIDisplayContext* context, const PPropertyValue* values) : m_pContext(context), m_pValues(values)
	{
	}

	void SetAlpha(int alpha)
	{
		m_oColour.m_uiAlpha = static_cast<unsigned char>(alpha);
		m_bChanged = true;
	}
	void SetGrowth(const TGUIRectangle& growth)
	{
		m_oGrowth = growth;
		m_bChanged = true;
	}
	bool IsChanged() const { return m_bChanged; }
	int GetGrowth() const { return m_oGrowth.iWidth; }

	void Paint(const TGUIElement& element, int x, int y, int width, int height) const
	{
		TGUIRectangle rectangle;
		rectangle.iX = x;
		rectangle.iY = y;
		rectangle.iWidth = width;
		rectangle.iHeight = height;
		if (m_bChanged)
			element.Paint(m_pContext, m_pValues, &rectangle, &m_oGrowth, m_oColour);
		else
			element.Paint(m_pContext, m_pValues, &rectangle);
	}

private:
	TGUIDisplayContext* m_pContext;
	const PPropertyValue* m_pValues;
	TGUIRectangle m_oGrowth;
	TGUIColour m_oColour;
	bool m_bChanged = false;
};

} // namespace

// TGUIFrameComponent

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIFrameComponent, TGUIComponent)

TGUIComponentInfo TGUIFrameComponent::ms_component_info;

void TGUIFrameComponent::InitialiseStatic()
{
	DescribeClass(ms_component_info, "TGUIFrameComponent", "3x3 Frame",
	              {"topleft", "topright", "bottomleft", "bottomright", "top", "bottom", "left", "right", "middle"});
}

void TGUIFrameComponent::DeinitialiseStatic()
{
}

TGUIFrameComponent::TGUIFrameComponent()
{
}

TGUIFrameComponent::TGUIFrameComponent(const TGUIFrameComponent& other) : TGUIComponent(other)
{
	CopyElements(m_aElements, other.m_aElements, ELEMENT_COUNT);
}

TGUIFrameComponent::~TGUIFrameComponent()
{
}

TGUIFrameComponent* TGUIFrameComponent::Clone() const
{
	return new TGUIFrameComponent(*this);
}

const TGUIComponentInfo* TGUIFrameComponent::GetComponentInfo() const
{
	return &ms_component_info;
}

TGUIElement* TGUIFrameComponent::GetElements()
{
	return m_aElements;
}

void TGUIFrameComponent::DestroyCache(void* data) const
{
	delete static_cast<Cache*>(data);
}

bool TGUIFrameComponent::GetPreferredSize(PPropertyValue* values, int& width, int& height, short, short) const
{
	Cache cache;
	CalculateDimensions(values, &cache);
	width = cache.m_uiLeft + cache.m_uiRight + m_iMarginLeft + m_iMarginRight;
	height = cache.m_uiTop + cache.m_uiBottom + m_iMarginTop + m_iMarginBottom;
	return true;
}

void TGUIFrameComponent::CalculateDimensions(PPropertyValue* values, Cache* cache) const
{
	int widths[ELEMENT_COUNT];
	int heights[ELEMENT_COUNT];
	for (int i = 0; i < ELEMENT_COUNT; ++i)
		m_aElements[i].GetPreferredSize(values, widths[i], heights[i]);
	cache->m_uiTop = static_cast<unsigned short>(
	    std::max({heights[ELEMENT_TOP_LEFT], heights[ELEMENT_TOP_RIGHT], heights[ELEMENT_TOP]}));
	cache->m_uiBottom = static_cast<unsigned short>(
	    std::max({heights[ELEMENT_BOTTOM_LEFT], heights[ELEMENT_BOTTOM_RIGHT], heights[ELEMENT_BOTTOM]}));
	cache->m_uiLeft = static_cast<unsigned short>(
	    std::max({widths[ELEMENT_TOP_LEFT], widths[ELEMENT_BOTTOM_LEFT], widths[ELEMENT_LEFT]}));
	cache->m_uiRight = static_cast<unsigned short>(
	    std::max({widths[ELEMENT_TOP_RIGHT], widths[ELEMENT_BOTTOM_RIGHT], widths[ELEMENT_RIGHT]}));
}

void TGUIFrameComponent::Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
                               TGUIComponentCache* cache) const
{
	auto* sizes = static_cast<Cache*>(cache->GetData(this));
	if (sizes == nullptr)
	{
		sizes = new Cache();
		CalculateDimensions(values, sizes);
		const int width = rectangle.iWidth - (m_iMarginLeft + m_iMarginRight) - sizes->m_uiLeft - sizes->m_uiRight;
		const int height = rectangle.iHeight - (m_iMarginTop + m_iMarginBottom) - sizes->m_uiTop - sizes->m_uiBottom;
		sizes->m_iMiddleWidth = static_cast<short>(std::max(width, 0));
		sizes->m_iMiddleHeight = static_cast<short>(std::max(height, 0));
		cache->SetData(this, sizes);
	}

	ElementPainter painter(context, values);
	if (m_apFunctions[FUNCTION_ALPHA] != nullptr)
		painter.SetAlpha(ComputeAlphaFunction(context->GetCurrentTime()));
	if (m_apFunctions[FUNCTION_SIZE] != nullptr)
	{
		TGUIRectangle growth;
		ComputeSizeFunction(context->GetCurrentTime(), growth);
		painter.SetGrowth(growth);
	}

	const int left = rectangle.iX + m_iMarginLeft;
	const int middleX = left + sizes->m_uiLeft;
	const int right = rectangle.iX + rectangle.iWidth - m_iMarginRight - sizes->m_uiRight;
	const int middleWidth = static_cast<unsigned short>(sizes->m_iMiddleWidth);
	const auto paintRow = [&](Element leftElement, Element middleElement, Element rightElement, int y, int height)
	{
		painter.Paint(m_aElements[leftElement], left, y, sizes->m_uiLeft, height);
		painter.Paint(m_aElements[middleElement], middleX, y, middleWidth, height);
		painter.Paint(m_aElements[rightElement], right, y, sizes->m_uiRight, height);
	};
	const int top = rectangle.iY + m_iMarginTop;
	const int bottom = rectangle.iY + rectangle.iHeight - m_iMarginBottom - sizes->m_uiBottom;
	paintRow(ELEMENT_TOP_LEFT, ELEMENT_TOP, ELEMENT_TOP_RIGHT, top, sizes->m_uiTop);
	paintRow(ELEMENT_LEFT, ELEMENT_MIDDLE, ELEMENT_RIGHT, top + sizes->m_uiTop,
	         static_cast<unsigned short>(sizes->m_iMiddleHeight));
	paintRow(ELEMENT_BOTTOM_LEFT, ELEMENT_BOTTOM, ELEMENT_BOTTOM_RIGHT, bottom, sizes->m_uiBottom);
}

// TGUIHorizontalTripletComponent

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIHorizontalTripletComponent, TGUIComponent)

TGUIComponentInfo TGUIHorizontalTripletComponent::ms_component_info;

void TGUIHorizontalTripletComponent::InitialiseStatic()
{
	DescribeClass(ms_component_info, "TGUIHorizontalTripletComponent", "1x3 Horizontal Stretch",
	              {"left", "middle", "right"});
}

void TGUIHorizontalTripletComponent::DeinitialiseStatic()
{
}

TGUIHorizontalTripletComponent::TGUIHorizontalTripletComponent()
{
}

TGUIHorizontalTripletComponent::TGUIHorizontalTripletComponent(const TGUIHorizontalTripletComponent& other)
    : TGUIComponent(other)
{
	CopyElements(m_aElements, other.m_aElements, ELEMENT_COUNT);
}

TGUIHorizontalTripletComponent::~TGUIHorizontalTripletComponent()
{
}

TGUIHorizontalTripletComponent* TGUIHorizontalTripletComponent::Clone() const
{
	return new TGUIHorizontalTripletComponent(*this);
}

const TGUIComponentInfo* TGUIHorizontalTripletComponent::GetComponentInfo() const
{
	return &ms_component_info;
}

TGUIElement* TGUIHorizontalTripletComponent::GetElements()
{
	return m_aElements;
}

bool TGUIHorizontalTripletComponent::GetPreferredSize(PPropertyValue* values, int& width, int& height, short,
                                                      short) const
{
	int left, middle, right;
	CalculateDimensions(values, height, left, middle, right);
	width = left + middle + right + m_iMarginLeft + m_iMarginRight;
	height += m_iMarginTop + m_iMarginBottom;
	return true;
}

void TGUIHorizontalTripletComponent::CalculateDimensions(PPropertyValue* values, int& height, int& left, int& middle,
                                                         int& right) const
{
	int heights[ELEMENT_COUNT];
	m_aElements[ELEMENT_LEFT].GetPreferredSize(values, left, heights[ELEMENT_LEFT]);
	m_aElements[ELEMENT_MIDDLE].GetPreferredSize(values, middle, heights[ELEMENT_MIDDLE]);
	m_aElements[ELEMENT_RIGHT].GetPreferredSize(values, right, heights[ELEMENT_RIGHT]);
	height = std::max({heights[ELEMENT_LEFT], heights[ELEMENT_MIDDLE], heights[ELEMENT_RIGHT]});
}

void TGUIHorizontalTripletComponent::Paint(TGUIDisplayContext* context, PPropertyValue* values,
                                           const TGUIRectangle& rectangle, TGUIComponentCache*) const
{
	int preferredHeight, left, middle, right;
	CalculateDimensions(values, preferredHeight, left, middle, right);
	const int width = rectangle.iWidth - (m_iMarginLeft + m_iMarginRight);
	const int ends = left + right;
	if (ends > width)
	{
		// The ends share the space. The original divides by 0 if there are none.
		left = ends > 0
		           ? static_cast<int>(static_cast<float>(left) * (static_cast<float>(width) / static_cast<float>(ends)))
		           : 0;
		right = width - left;
	}
	middle = width - left - right;

	ElementPainter painter(context, values);
	if (m_apFunctions[FUNCTION_ALPHA] != nullptr)
		painter.SetAlpha(ComputeAlphaFunction(context->GetCurrentTime()));
	if (m_apFunctions[FUNCTION_SIZE] != nullptr)
	{
		TGUIRectangle growth;
		ComputeSizeFunction(context->GetCurrentTime(), growth);
		painter.SetGrowth(growth);
	}

	const int x = rectangle.iX + m_iMarginLeft;
	const int y = rectangle.iY + m_iMarginTop;
	const int height = rectangle.iHeight - (m_iMarginTop + m_iMarginBottom);
	const int smallest = painter.IsChanged() ? 0 : 1; // an empty element can grow
	if (left >= smallest)
		painter.Paint(m_aElements[ELEMENT_LEFT], x - painter.GetGrowth(), y, left, height);
	if (middle >= smallest)
		painter.Paint(m_aElements[ELEMENT_MIDDLE], x + left, y, middle, height);
	if (right >= smallest)
		painter.Paint(m_aElements[ELEMENT_RIGHT], x + width - right + painter.GetGrowth(), y, right, height);
}

// TGUIIconComponent

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIIconComponent, TGUIComponent)

TGUIComponentInfo TGUIIconComponent::ms_component_info;

void TGUIIconComponent::InitialiseStatic()
{
	DescribeClass(ms_component_info, "TGUIIconComponent", "1x1 Icon", {"icon"});
}

void TGUIIconComponent::DeinitialiseStatic()
{
}

TGUIIconComponent::TGUIIconComponent()
{
}

TGUIIconComponent::TGUIIconComponent(const TGUIIconComponent& other) : TGUIComponent(other)
{
	CopyElements(&m_oElement, &other.m_oElement, 1);
}

TGUIIconComponent::~TGUIIconComponent()
{
}

TGUIIconComponent* TGUIIconComponent::Clone() const
{
	return new TGUIIconComponent(*this);
}

const TGUIComponentInfo* TGUIIconComponent::GetComponentInfo() const
{
	return &ms_component_info;
}

TGUIElement* TGUIIconComponent::GetElements()
{
	return &m_oElement;
}

bool TGUIIconComponent::GetPreferredSize(PPropertyValue* values, int& width, int& height, short, short) const
{
	m_oElement.GetPreferredSize(values, width, height);
	width += m_iMarginLeft + m_iMarginRight;
	height += m_iMarginTop + m_iMarginBottom;
	return true;
}

void TGUIIconComponent::Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
                              TGUIComponentCache*) const
{
	if (rectangle.iWidth <= 0 || rectangle.iHeight <= 0)
		return;
	ElementPainter painter(context, values);
	if (m_apFunctions[FUNCTION_ALPHA] != nullptr)
		painter.SetAlpha(ComputeAlphaFunction(context->GetCurrentTime()));
	if (m_apFunctions[FUNCTION_SIZE] != nullptr)
	{
		TGUIRectangle growth;
		ComputeSizeFunction(context->GetCurrentTime(), growth);
		painter.SetGrowth(growth);
	}
	painter.Paint(m_oElement, rectangle.iX + m_iMarginLeft, rectangle.iY + m_iMarginTop,
	              rectangle.iWidth - (m_iMarginLeft + m_iMarginRight),
	              rectangle.iHeight - (m_iMarginTop + m_iMarginBottom));
}

// TGUITextComponent

JPOG_DEFINE_CLASS_WITH_STATICS(TGUITextComponent, TGUIComponent)

TGUIComponentInfo TGUITextComponent::ms_component_info;

void TGUITextComponent::InitialiseStatic()
{
	DescribeClass(ms_component_info, "TGUITextComponent", "Multiline Text", {"text"});
}

void TGUITextComponent::DeinitialiseStatic()
{
}

TGUITextComponent::TGUITextComponent()
{
}

TGUITextComponent::TGUITextComponent(const TGUITextComponent& other) : TGUIComponent(other)
{
	CopyElements(&m_oElement, &other.m_oElement, 1);
}

TGUITextComponent::~TGUITextComponent()
{
}

TGUITextComponent* TGUITextComponent::Clone() const
{
	return new TGUITextComponent(*this);
}

const TGUIComponentInfo* TGUITextComponent::GetComponentInfo() const
{
	return &ms_component_info;
}

TGUIElement* TGUITextComponent::GetElements()
{
	return &m_oElement;
}

void TGUITextComponent::DestroyCache(void* data) const
{
	delete static_cast<TGUIFormattedText*>(data);
}

bool TGUITextComponent::GetPreferredSize(PPropertyValue* values, int& width, int& height, short maxWidth,
                                         short maxHeight) const
{
	width = 0;
	height = 0;
	if (maxWidth == -1)
		return false;
	m_oElement.FormatText(values, width, height, maxWidth, maxHeight, nullptr);
	return true;
}

TGUIFormattedText* TGUITextComponent::BuildCache(PPropertyValue* values, const TGUIRectangle& rectangle) const
{
	auto* text = new TGUIFormattedText();
	int width = rectangle.iWidth;
	int height = rectangle.iHeight;
	m_oElement.FormatText(values, width, height, width, height, text);
	return text;
}

void TGUITextComponent::Paint(TGUIDisplayContext* context, PPropertyValue* values, const TGUIRectangle& rectangle,
                              TGUIComponentCache* cache) const
{
	if (rectangle.iWidth <= 0 || rectangle.iHeight <= 0)
		return;
	auto* text = static_cast<TGUIFormattedText*>(cache->GetData(this));
	if (text == nullptr)
	{
		text = BuildCache(values, cache->GetBBox());
		cache->SetData(this, text);
	}
	context->DrawFormattedText(*text, rectangle.iX, rectangle.iY, rectangle.iWidth, rectangle.iHeight);
}

// TGUIVerticalTripletComponent

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIVerticalTripletComponent, TGUIComponent)

TGUIComponentInfo TGUIVerticalTripletComponent::ms_component_info;

void TGUIVerticalTripletComponent::InitialiseStatic()
{
	DescribeClass(ms_component_info, "TGUIVerticalTripletComponent", "3x1 Vertical Stretch",
	              {"top", "middle", "bottom"});
}

void TGUIVerticalTripletComponent::DeinitialiseStatic()
{
}

TGUIVerticalTripletComponent::TGUIVerticalTripletComponent()
{
}

TGUIVerticalTripletComponent::TGUIVerticalTripletComponent(const TGUIVerticalTripletComponent& other)
    : TGUIComponent(other)
{
	CopyElements(m_aElements, other.m_aElements, ELEMENT_COUNT);
}

TGUIVerticalTripletComponent::~TGUIVerticalTripletComponent()
{
}

TGUIVerticalTripletComponent* TGUIVerticalTripletComponent::Clone() const
{
	return new TGUIVerticalTripletComponent(*this);
}

const TGUIComponentInfo* TGUIVerticalTripletComponent::GetComponentInfo() const
{
	return &ms_component_info;
}

TGUIElement* TGUIVerticalTripletComponent::GetElements()
{
	return m_aElements;
}

bool TGUIVerticalTripletComponent::GetPreferredSize(PPropertyValue* values, int& width, int& height, short, short) const
{
	int top, middle, bottom;
	CalculateDimensions(values, width, top, middle, bottom);
	height = top + middle + bottom;
	return true;
}

void TGUIVerticalTripletComponent::CalculateDimensions(PPropertyValue* values, int& width, int& top, int& middle,
                                                       int& bottom) const
{
	int widths[ELEMENT_COUNT];
	m_aElements[ELEMENT_TOP].GetPreferredSize(values, widths[ELEMENT_TOP], top);
	m_aElements[ELEMENT_MIDDLE].GetPreferredSize(values, widths[ELEMENT_MIDDLE], middle);
	m_aElements[ELEMENT_BOTTOM].GetPreferredSize(values, widths[ELEMENT_BOTTOM], bottom);
	width = std::max({widths[ELEMENT_TOP], widths[ELEMENT_MIDDLE], widths[ELEMENT_BOTTOM]});
}

void TGUIVerticalTripletComponent::Paint(TGUIDisplayContext* context, PPropertyValue* values,
                                         const TGUIRectangle& rectangle, TGUIComponentCache*) const
{
	int width, top, middle, bottom;
	CalculateDimensions(values, width, top, middle, bottom);
	const ElementPainter painter(context, values);
	painter.Paint(m_aElements[ELEMENT_TOP], rectangle.iX, rectangle.iY, rectangle.iWidth, top);
	painter.Paint(m_aElements[ELEMENT_MIDDLE], rectangle.iX, rectangle.iY + top, rectangle.iWidth,
	              rectangle.iHeight - (top + bottom));
	painter.Paint(m_aElements[ELEMENT_BOTTOM], rectangle.iX, rectangle.iY + rectangle.iHeight - bottom,
	              rectangle.iWidth, bottom);
}

} // namespace Toshi
