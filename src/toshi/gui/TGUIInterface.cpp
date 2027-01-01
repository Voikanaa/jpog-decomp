#include "toshi/gui/TGUIInterface.h"

#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyWriter.h"
#include "toshi/gui/TGUIBlocks.h"
#include "toshi/gui/TGUIComponents.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIElement.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIInterface, TObject)

bool TGUIInterface::ms_bStaticInitialised = false;
TNodeList<TGUIWidgetInfo> TGUIInterface::ms_oWidgetClassList;
TNodeList<TGUILayoutInfo> TGUIInterface::ms_oLayoutClassList;
TNodeList<TGUIComponentInfo> TGUIInterface::ms_oComponentClassList;

namespace
{

// Empties the lists of classes before they are destroyed: they don't own the infos, which are static too.
struct ClassListCleaner
{
	~ClassListCleaner()
	{
		Clean(TGUIInterface::GetWidgetClassList());
		Clean(TGUIInterface::GetLayoutClassList());
		Clean(TGUIInterface::GetComponentClassList());
	}

	template <class T> static void Clean(const TNodeList<T>& list)
	{
		while (list.Begin() != list.End())
			list.Begin()->List()->Remove(list.Begin());
	}
} g_oClassListCleaner;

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

template <class T, class NameGetter = const TPCString& (T::*)() const>
T* FindNamed(const TNodeList<T>& list, const TPCString& name, NameGetter getName = &T::GetName)
{
	for (T* object = list.Begin(); object != list.End(); object = object->Next())
	{
		if ((object->*getName)() == name)
			return object;
	}
	return nullptr;
}

template <class T> void AddBlock(TGUIInterface* interface_)
{
	interface_->AddDefinitionBlock(TManagedPtr<PPropertyBlock>(new T(interface_)));
}

bool TSTDCALL InitialiseClass(TClass* class_, void*)
{
	if (!class_->IsStaticInitialised())
		class_->InitialiseStatic();
	return true;
}

struct StyleReferences
{
	TNodeList<TGUIInterface::TopLevelInfo>* m_pList;
	const TGUIStyle* m_pStyle;
	const TSumOfMinterms* m_pSkus;
};

bool TSTDCALL FindStyleReference(TGUIWidget* widget, void* data)
{
	const auto& references = *static_cast<const StyleReferences*>(data);
	if (widget->GetStyle() == references.m_pStyle)
		references.m_pList->InsertTail(new TGUIInterface::TopLevelInfo(widget, *references.m_pSkus));
	return true;
}

struct TextureSectionReferences
{
	TNodeList<TNodeWrapper<TObject>>* m_pList;
	const TGUITextureSection* m_pSection;
};

bool TSTDCALL FindTextureSectionReference(TGUIWidget* widget, void* data)
{
	const auto& references = *static_cast<const TextureSectionReferences*>(data);
	if (widget->IsReferencingTextureSection(references.m_pSection))
		references.m_pList->InsertTail(new TNodeWrapper<TObject>(widget));
	return true;
}

} // namespace

void TGUIInterface::InitialiseStatic()
{
	if (ms_bStaticInitialised)
		return;
	TGUIElement::InitialiseStatic();
	for (TClass* parent : {&TGUIDeserialisable::m_sClass, &TGUIComponent::m_sClass})
		parent->RecurseTree(nullptr, nullptr, InitialiseClass, nullptr);
	// Already done above. Only this makes linkers keep TGUIComponents.cpp from a static library.
	InitialiseClass(&TGUIIconComponent::m_sClass, nullptr);
	ms_bStaticInitialised = true;
}

void TGUIInterface::DeinitialiseStatic()
{
	TGUIElement::DeinitialiseStatic();
}

TGUIInterface::TGUIInterface()
    : m_pReader(std::make_unique<PPropertyReader>()), m_pWriter(std::make_unique<PPropertyWriter>()),
      m_oErrorEmitter(this)
{
	m_oReaderErrorListener.Connect(m_pReader->GetParseErrorEmitter(), this, OnReaderError, 0);
	AddBlock<TGUITextureBlock>(this);
	AddBlock<TGUIFontBlock>(this);
	AddBlock<TGUITextureSectionBlock>(this);
	AddBlock<TGUITextureAnimationBlock>(this);
	AddBlock<TGUIDialogBlock>(this);
	AddBlock<TGUIStyleBlock>(this);
}

// What uses others goes before them.
TGUIInterface::~TGUIInterface()
{
	m_pReader = nullptr;
	m_pWriter = nullptr;
	DeleteAllScreenInstances();
	DeleteAllTopLevelInstances();
	DeleteAllStyleInstances();
	DeleteAllTextureSections();
	DeleteAllFonts();
}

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

void TGUIInterface::AddWidgetClass(TGUIWidgetInfo& info)
{
	ms_oWidgetClassList.InsertHead(&info);
}

void TGUIInterface::AddLayoutClass(TGUILayoutInfo* info)
{
	ms_oLayoutClassList.InsertHead(info);
}

void TGUIInterface::AddComponentClass(TGUIComponentInfo* info)
{
	ms_oComponentClassList.InsertHead(info);
}

const TNodeList<TGUIWidgetInfo>& TGUIInterface::GetWidgetClassList()
{
	return ms_oWidgetClassList;
}

const TNodeList<TGUILayoutInfo>& TGUIInterface::GetLayoutClassList()
{
	return ms_oLayoutClassList;
}

const TNodeList<TGUIComponentInfo>& TGUIInterface::GetComponentClassList()
{
	return ms_oComponentClassList;
}

TGUIWidgetInfo* TGUIInterface::FindWidgetClass(const TPCString& name)
{
	return FindNamed(ms_oWidgetClassList, name, &TGUIWidgetInfo::GetWidgetName);
}

TGUILayoutInfo* TGUIInterface::FindLayoutClass(const TPCString& name)
{
	return FindNamed(ms_oLayoutClassList, name, &TGUILayoutInfo::GetLayoutName);
}

TGUIComponentInfo* TGUIInterface::FindComponentClass(const TPCString& name)
{
	return FindNamed(ms_oComponentClassList, name, &TGUIComponentInfo::GetComponentName);
}

// The original doesn't close files with errors.
bool TGUIInterface::LoadDefinitionFile(const TCString& path)
{
	if (!m_pReader->Open(path))
		return false;
	const bool loaded = m_pReader->Load();
	m_pReader->Close();
	return loaded;
}

bool TGUIInterface::LoadDefinitionFile(const TCString& path, const TArray<TPCString>& skus)
{
	if (!m_pReader->Open(path))
		return false;
	for (int i = 0; i < skus.GetNumElements(); ++i)
		m_pReader->GetLexer()->Define(skus[i].GetCString());
	const bool loaded = m_pReader->Load();
	m_pReader->Close();
	return loaded;
}

bool TGUIInterface::SaveDefinitionFile(const TCString& path)
{
	if (!m_pWriter->Open(TWString(path)))
		return false;
	const bool saved = m_pWriter->Save();
	m_pWriter->Close();
	return saved;
}

void TGUIInterface::AddDefinitionBlock(TManagedPtr<PPropertyBlock> block)
{
	m_pReader->AddDefinitionBlock(block);
	m_pWriter->AddDefinitionBlock(block);
}

void TGUIInterface::AddScreenInstance(TGUIScreen* screen)
{
	screen->SetInterface(this);
	screen->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_oScreens.InsertTail(screen);
}

void TGUIInterface::DeleteScreenInstance(TGUIScreen* screen)
{
	for (TGUIWidget* widget = m_oScreens.Begin(); widget != m_oScreens.End(); widget = widget->Next())
	{
		if (widget == screen)
		{
			screen->SetInterface(nullptr);
			m_oScreens.Remove(widget);
			return;
		}
	}
}

void TGUIInterface::DeleteAllScreenInstances()
{
	for (TGUIWidget* screen = m_oScreens.Begin(); screen != m_oScreens.End(); screen = screen->Next())
		screen->SetInterface(nullptr);
	m_oScreens.DeleteAll();
}

const TNodeList<TGUIWidget>& TGUIInterface::GetScreenInstanceList() const
{
	return m_oScreens;
}

void TGUIInterface::AddTopLevelInstance(TGUIWidget* widget, TSumOfMinterms& skus)
{
	widget->SetInterface(this);
	m_oTopLevelInstances.InsertTail(new TopLevelInfo(widget, skus));
}

void TGUIInterface::DeleteTopLevelInstance(TGUIWidget* widget, const TSumOfMinterms& skus)
{
	for (TopLevelInfo* info = m_oTopLevelInstances.Begin(); info != m_oTopLevelInstances.End(); info = info->Next())
	{
		if (info->m_pWidget == widget && info->m_oSkus.IsSame(skus))
		{
			m_oTopLevelInstances.Remove(info);
			delete info->m_pWidget;
			delete info;
			return;
		}
	}
}

void TGUIInterface::DeleteAllTopLevelInstances()
{
	for (TopLevelInfo* info = m_oTopLevelInstances.Begin(); info != m_oTopLevelInstances.End(); info = info->Next())
		delete info->m_pWidget;
	m_oTopLevelInstances.DeleteAll();
}

TGUIWidget* TGUIInterface::FindTopLevelInstance(const TPCString& name, unsigned int skus) const
{
	for (TopLevelInfo* info = m_oTopLevelInstances.Begin(); info != m_oTopLevelInstances.End(); info = info->Next())
	{
		if (info->m_pWidget->GetName() == name && (info->m_oSkus.GetCount() == 0 || info->m_oSkus.GetTruth(skus)))
			return info->m_pWidget;
	}
	return nullptr;
}

const TNodeList<TGUIInterface::TopLevelInfo>& TGUIInterface::GetTopLevelInstanceList() const
{
	return m_oTopLevelInstances;
}

// Null if there is a style of the name, or if the class isn't one of a style.
TGUIStyle* TGUIInterface::NewStyleInstance(const TGUIWidgetInfo* widgetClass, const TPCString& name,
                                           const TClass* styleClass)
{
	if (FindStyleInstance(name) != nullptr)
		return nullptr;
	TObject* object = styleClass->CreateObject();
	if (object == nullptr)
		return nullptr;
	if (!object->IsA(TGUIStyle::m_sClass))
	{
		object->Delete();
		return nullptr;
	}
	auto* style = static_cast<TGUIStyle*>(object);
	style->Create(this, widgetClass, name);
	AddStyleInstance(style);
	return style;
}

void TGUIInterface::AddStyleInstance(TGUIStyle* style)
{
	m_oStyles.InsertTail(style);
}

void TGUIInterface::DeleteStyleInstance(TGUIStyle* style)
{
	m_oStyles.Remove(style);
	delete style;
}

void TGUIInterface::DeleteAllStyleInstances()
{
	m_oStyles.DeleteAll();
}

TGUIStyle* TGUIInterface::FindStyleInstance(const TPCString& name) const
{
	return FindNamed(m_oStyles, name);
}

const TNodeList<TGUIStyle>& TGUIInterface::GetStyleInstanceList() const
{
	return m_oStyles;
}

TNodeList<TGUIInterface::TopLevelInfo>* TGUIInterface::FindStyleReferences(TGUIStyle* style)
{
	StyleReferences references{new TNodeList<TopLevelInfo>(), style, nullptr};
	for (TopLevelInfo* info = m_oTopLevelInstances.Begin(); info != m_oTopLevelInstances.End(); info = info->Next())
	{
		references.m_pSkus = &info->m_oSkus;
		info->m_pWidget->RecurseTree(nullptr, nullptr, FindStyleReference, &references);
	}
	return references.m_pList;
}

TNodeList<TNodeWrapper<TGUIStyle>>* TGUIInterface::FindFontReferences(TGUIFont* font)
{
	auto* references = new TNodeList<TNodeWrapper<TGUIStyle>>();
	for (TGUIStyle* style = m_oStyles.Begin(); style != m_oStyles.End(); style = style->Next())
	{
		if (style->IsReferencingFont(font))
			references->InsertTail(new TNodeWrapper<TGUIStyle>(style));
	}
	return references;
}

TNodeList<TNodeWrapper<TObject>>* TGUIInterface::FindTextureSectionReferences(TGUITextureSection* section)
{
	TextureSectionReferences references{new TNodeList<TNodeWrapper<TObject>>(), section};
	for (TGUIStyle* style = m_oStyles.Begin(); style != m_oStyles.End(); style = style->Next())
	{
		if (style->IsReferencingTextureSection(section))
			references.m_pList->InsertTail(new TNodeWrapper<TObject>(style));
	}
	for (TopLevelInfo* info = m_oTopLevelInstances.Begin(); info != m_oTopLevelInstances.End(); info = info->Next())
		info->m_pWidget->RecurseTree(nullptr, nullptr, FindTextureSectionReference, &references);
	return references.m_pList;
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

// Quirk `gui-delete-sku`: does nothing if there is such a SKU, and removes the first one if there isn't. The original
// also writes before the array then.
void TGUIInterface::DeleteSku(const TPCString& name)
{
	if (m_oSkus.Find(name) == -1 && m_oSkus.GetNumElements() > 0)
		m_oSkus.RemoveAt(0);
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
