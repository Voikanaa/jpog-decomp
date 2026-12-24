#include "toshi/gui/TGUIInterface.h"

#include "ppropertyparser/PPropertyReader.h"
#include "toshi/gui/TGUIContexts.h"

namespace Toshi
{

namespace
{

// The action map's bits (our names).
constexpr unsigned int ACTION_SELECT = 1U << 0;
constexpr unsigned int ACTION_BACK = 1U << 1;
constexpr unsigned int ACTION_NORTH = 1U << 9;
constexpr unsigned int ACTION_EAST = 1U << 10;
constexpr unsigned int ACTION_SOUTH = 1U << 11;
constexpr unsigned int ACTION_WEST = 1U << 12;
constexpr unsigned int ACTION_POINTER = 1U << 13;
constexpr unsigned int ACTION_MOUSE_1 = 1U << 14;
constexpr unsigned int ACTION_MOUSE_2 = 1U << 15;
constexpr unsigned int ACTION_TOGGLE = 1U << 16;

struct ActionMapping
{
	int m_iDoodad;
	unsigned int m_uiActions;
};

constexpr ActionMapping ACTION_MAPPINGS[] = {
    // The controller's pad and its stick.
    {0x10001, ACTION_NORTH},
    {0x10002, ACTION_EAST},
    {0x10003, ACTION_SOUTH},
    {0x10004, ACTION_WEST},
    {0x10011, ACTION_NORTH},
    {0x10012, ACTION_EAST},
    {0x10013, ACTION_SOUTH},
    {0x10014, ACTION_WEST},
    // The cursor keys.
    {0x20072, ACTION_NORTH},
    {0x20075, ACTION_EAST},
    {0x20077, ACTION_SOUTH},
    {0x20074, ACTION_WEST},
    // W, D, S and A.
    {0x20015, ACTION_NORTH},
    {0x20024, ACTION_EAST},
    {0x20023, ACTION_SOUTH},
    {0x20022, ACTION_WEST},
    // Two of the controller's buttons.
    {0x10009, ACTION_BACK},
    {0x1000B, ACTION_SELECT | ACTION_TOGGLE},
    // The mouse: its cursor and buttons.
    {0x3000B, ACTION_POINTER},
    {0x30001, ACTION_MOUSE_1},
    {0x30002, ACTION_MOUSE_2},
    // Space, Return and the numeric keypad's Enter.
    {0x2003D, ACTION_SELECT},
    {0x20020, ACTION_SELECT},
    {0x2006A, ACTION_SELECT},
    // Backspace and Escape.
    {0x20012, ACTION_BACK},
    {0x20005, ACTION_BACK},
};

template <class T> T* FindNamed(const TNodeList<T>& list, const TPCString& name)
{
	for (T* object = list.Begin(); object != list.End(); object = object->Next())
	{
		if (object->GetName() == name)
			return object;
	}
	return nullptr;
}

} // namespace

TGUIInterface::RuntimeError::RuntimeError(const TWString& title, const TWString& message)
    : m_oTitle(title), m_oMessage(message)
{
}

TGUIInterface::RuntimeError::RuntimeError(const RuntimeError& other) = default;

TGUIInterface::RuntimeError& TGUIInterface::RuntimeError::operator=(RuntimeError& other)
{
	m_oTitle = other.m_oTitle;
	m_oMessage = other.m_oMessage;
	return *this;
}

void TGUIInterface::Create()
{
	m_oActionMap.Create();
	for (const ActionMapping& mapping : ACTION_MAPPINGS)
		m_oActionMap.AddActionMapping(mapping.m_iDoodad, mapping.m_uiActions);
}

TGUITextureSection* TGUIInterface::AddTextureSection(TGUITextureSection* section)
{
	m_oTextureSections.InsertTail(section);
	return section;
}

void TGUIInterface::DeleteTextureSection(TGUITextureSection* section)
{
	if (section == nullptr || section->List() != &m_oTextureSections)
		return;
	m_oTextureSections.Remove(section);
	delete section;
}

void TGUIInterface::DeleteAllTextureSections()
{
	m_oTextureSections.DeleteAll();
}

TGUITextureSection* TGUIInterface::FindTextureSection(const TPCString& name) const
{
	return FindNamed(m_oTextureSections, name);
}

const TNodeList<TGUITextureSection>& TGUIInterface::GetTextureSectionList() const
{
	return m_oTextureSections;
}

short TGUIInterface::FindTexture(const TPCString& name) const
{
	return m_pTextureFactory->GetTextureID(name);
}

void TGUIInterface::AddFont(TGUIFont* font)
{
	m_oFonts.InsertTail(font);
	font->SetFontID(m_pFontFactory->GetFontID(font->GetName()));
	font->SetInterface(this);
}

void TGUIInterface::DeleteFont(TGUIFont* font)
{
	m_oFonts.Remove(font);
	delete font;
}

void TGUIInterface::DeleteAllFonts()
{
	m_oFonts.DeleteAll();
}

TGUIFont* TGUIInterface::FindFont(const TPCString& name) const
{
	return FindNamed(m_oFonts, name);
}

const TNodeList<TGUIFont>& TGUIInterface::GetFontList() const
{
	return m_oFonts;
}

void TGUIInterface::AddSku(const TPCString& name)
{
	if (m_oSkus.Find(name) == -1)
		m_oSkus.Push(name);
}

// The original does nothing if there is such a SKU, and removes the first one if there isn't.
void TGUIInterface::DeleteSku(const TPCString& name)
{
	const int index = m_oSkus.Find(name);
	if (index != -1)
		m_oSkus.RemoveAt(index);
}

void TGUIInterface::DeleteAllSkus()
{
	m_oSkus.Resize(0);
}

const TArray<TPCString>& TGUIInterface::GetSkuArray() const
{
	return m_oSkus;
}

TKernelInterface* TGUIInterface::GetKernelInterface() const
{
	return m_pKernelInterface;
}

void TGUIInterface::SetKernelInterface(TKernelInterface* kernel)
{
	m_pKernelInterface = kernel;
}

TGUITextureFactory* TGUIInterface::GetTextureFactory() const
{
	return m_pTextureFactory;
}

void TGUIInterface::SetTextureFactory(TGUITextureFactory* factory)
{
	m_pTextureFactory = factory;
}

TGUIFontFactory* TGUIInterface::GetFontFactory() const
{
	return m_pFontFactory;
}

void TGUIInterface::SetFontFactory(TGUIFontFactory* factory)
{
	m_pFontFactory = factory;
}

TGUISoundFactory* TGUIInterface::GetSoundFactory() const
{
	return m_pSoundFactory;
}

void TGUIInterface::SetSoundFactory(TGUISoundFactory* factory)
{
	m_pSoundFactory = factory;
}

TGUIScreen* TGUIInterface::GetDefaultScreen() const
{
	return m_pDefaultScreen;
}

void TGUIInterface::SetDefaultScreen(TGUIScreen* screen)
{
	m_pDefaultScreen = screen;
}

TGUIActionMap* TGUIInterface::GetActionMap()
{
	return &m_oActionMap;
}

void TGUIInterface::Error(const TCString& message)
{
	Error(TWString(message));
}

void TGUIInterface::Error(const TCString& title, const TCString& message)
{
	Error(TWString(title), TWString(message));
}

void TGUIInterface::Error(const TWString& message)
{
	Error(TWString(), message);
}

void TGUIInterface::Error(const TWString& title, const TWString& message)
{
	(TWString("Runtime error in TGUIInterface:\n\t") + message + TWString("\n")).Print();
	RuntimeError error(title, message);
	m_oErrorEmitter.Throw(&error);
}

bool TGUIInterface::OnReaderError(TGUIInterface* self, PPropertyReader*, PPropertyReaderParseError* error)
{
	const char* message = error->m_szMessage != nullptr ? error->m_szMessage : "";
	RuntimeError runtimeError(TWString("PPropertyReader"), TWString(message));
	self->m_oErrorEmitter.Throw(&runtimeError);
	return true;
}

} // namespace Toshi
