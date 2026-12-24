#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIActionMap.h"
#include "toshi/gui/TGUIComponent.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUILayoutManager.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TMinterm.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWString.h"

#include <memory>

class PPropertyBlock;
class PPropertyReader;
class PPropertyReaderParseError;
class PPropertyWriter;

namespace Toshi
{

class TCString;
class TGUIFontFactory;
class TGUIScreen;
class TGUISoundFactory;
class TGUITextureFactory;
class TKernelInterface;

// The GUI (TGuiInterface.dll): the fonts, styles, textures and dialogs read from `.gui` files.
class TGUIInterface : public TObject, public TRefCounted
{
public:
	// Thrown for errors in the GUI's files.
	class RuntimeError
	{
	public:
		RuntimeError(const TWString& title, const TWString& message);
		RuntimeError(const RuntimeError& other);
		RuntimeError& operator=(RuntimeError& other);

		TWString m_oTitle; // our names
		TWString m_oMessage;
	};

	// A dialog, and the versions of the game (SKUs) it is for.
	struct TopLevelInfo : public TNodeList<TopLevelInfo>::TNode
	{
		TopLevelInfo(TGUIWidget* widget, const TSumOfMinterms& skus) : m_pWidget(widget), m_oSkus(skus) {}

		TGUIWidget* m_pWidget;
		TSumOfMinterms m_oSkus;
	};

	TGUIInterface();
	~TGUIInterface() override;
	TGUIInterface(const TGUIInterface&) = delete;
	TGUIInterface& operator=(const TGUIInterface&) = delete;

	TClass& GetClass() const override;

	// The classes a file can name. Each registers itself. The Find functions return null if there is none.
	static void TSTDCALL AddWidgetClass(TGUIWidgetInfo& info);
	static void TSTDCALL AddLayoutClass(TGUILayoutInfo* info);
	static void TSTDCALL AddComponentClass(TGUIComponentInfo* info);
	static const TNodeList<TGUIWidgetInfo>& TSTDCALL GetWidgetClassList();
	static const TNodeList<TGUILayoutInfo>& TSTDCALL GetLayoutClassList();
	static const TNodeList<TGUIComponentInfo>& TSTDCALL GetComponentClassList();
	TGUIWidgetInfo* FindWidgetClass(const TPCString& name);
	TGUILayoutInfo* FindLayoutClass(const TPCString& name);
	TGUIComponentInfo* FindComponentClass(const TPCString& name);

	void Create();
	// Our names for the parameters: `skus` are defined for the file's conditions.
	bool LoadDefinitionFile(const TCString& path);
	bool LoadDefinitionFile(const TCString& path, const TArray<TPCString>& skus);
	bool SaveDefinitionFile(const TCString& path);
	// Another part of the files, by its header.
	void AddDefinitionBlock(TManagedPtr<PPropertyBlock> block);

	// The interface owns its screens.
	void AddScreenInstance(TGUIScreen* screen);
	void DeleteScreenInstance(TGUIScreen* screen); // only takes it out: the caller deletes it
	void DeleteAllScreenInstances();
	const TNodeList<TGUIWidget>& GetScreenInstanceList() const;

	// The dialogs of the `.gui` files. There can be more than one of a name, for different versions of the game.
	void AddTopLevelInstance(TGUIWidget* widget, TSumOfMinterms& skus);
	void DeleteTopLevelInstance(TGUIWidget* widget, const TSumOfMinterms& skus);
	void DeleteAllTopLevelInstances();
	TGUIWidget* FindTopLevelInstance(const TPCString& name, unsigned int skus) const;
	const TNodeList<TopLevelInfo>& GetTopLevelInstanceList() const;

	// The interface owns its styles.
	TGUIStyle* NewStyleInstance(const TGUIWidgetInfo* widgetClass, const TPCString& name, const TClass* styleClass);
	void AddStyleInstance(TGUIStyle* style);
	void DeleteStyleInstance(TGUIStyle* style);
	void DeleteAllStyleInstances();
	TGUIStyle* FindStyleInstance(const TPCString& name) const;
	const TNodeList<TGUIStyle>& GetStyleInstanceList() const;

	// What uses it, in a new list for the caller to delete. Dialogs that do are in it twice themselves.
	TNodeList<TopLevelInfo>* FindStyleReferences(TGUIStyle* style); // widgets, with the versions of their dialogs
	TNodeList<TNodeWrapper<TGUIStyle>>* FindFontReferences(TGUIFont* font);
	TNodeList<TNodeWrapper<TObject>>* FindTextureSectionReferences(TGUITextureSection* section); // styles and widgets

	// The interface owns its texture sections and fonts. The Find functions return null if there is none.
	TGUITextureSection* AddTextureSection(TGUITextureSection* section);
	void DeleteTextureSection(TGUITextureSection* section);
	void DeleteAllTextureSections();
	TGUITextureSection* FindTextureSection(const TPCString& name) const;
	const TNodeList<TGUITextureSection>& GetTextureSectionList() const;
	short FindTexture(const TPCString& name) const; // from the texture factory
	void AddFont(TGUIFont* font);
	void DeleteFont(TGUIFont* font);
	void DeleteAllFonts();
	TGUIFont* FindFont(const TPCString& name) const;
	const TNodeList<TGUIFont>& GetFontList() const;

	// The versions of the game (SKUs) the files have dialogs for.
	void AddSku(const TPCString& name);
	void DeleteSku(const TPCString& name);
	void DeleteAllSkus();
	const TArray<TPCString>& GetSkuArray() const;

	TKernelInterface* GetKernelInterface() const;
	void SetKernelInterface(TKernelInterface* kernel);
	TGUITextureFactory* GetTextureFactory() const;
	void SetTextureFactory(TGUITextureFactory* factory);
	TGUIFontFactory* GetFontFactory() const;
	void SetFontFactory(TGUIFontFactory* factory);
	TGUISoundFactory* GetSoundFactory() const;
	void SetSoundFactory(TGUISoundFactory* factory);
	TGUIScreen* GetDefaultScreen() const;
	void SetDefaultScreen(TGUIScreen* screen);
	TGUIActionMap* GetActionMap();

	// Tells the listeners of the error emitter.
	void Error(const TCString& message);
	void Error(const TCString& title, const TCString& message);
	void Error(const TWString& message);
	void Error(const TWString& title, const TWString& message);
	// The original game reads the member inline.
	TEmitter<TGUIInterface, RuntimeError>* GetErrorEmitter() { return &m_oErrorEmitter; }

	TGUI_DATA static TClass m_sClass;

protected:
	static bool TSTDCALL OnReaderError(TGUIInterface* self, PPropertyReader* reader, PPropertyReaderParseError* error);

	TGUI_DATA static TNodeList<TGUIWidgetInfo> ms_oWidgetClassList;
	TGUI_DATA static TNodeList<TGUILayoutInfo> ms_oLayoutClassList;
	TGUI_DATA static TNodeList<TGUIComponentInfo> ms_oComponentClassList;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic(); // those of all the GUI's classes
	static void TSTDCALL DeinitialiseStatic();

	TGUI_DATA static bool ms_bStaticInitialised;

	TKernelInterface* m_pKernelInterface = nullptr;
	std::unique_ptr<PPropertyReader> m_pReader;
	std::unique_ptr<PPropertyWriter> m_pWriter;
	TGUITextureFactory* m_pTextureFactory = nullptr;
	TGUIFontFactory* m_pFontFactory = nullptr;
	TGUISoundFactory* m_pSoundFactory = nullptr;
	TNodeList<TGUIStyle> m_oStyles;
	TNodeList<TopLevelInfo> m_oTopLevelInstances;
	TNodeList<TGUIWidget> m_oScreens;
	TNodeList<TGUITextureSection> m_oTextureSections;
	TNodeList<TGUIFont> m_oFonts;
	TArray<TPCString> m_oSkus = TArray<TPCString>(10, 0);
	TGUIScreen* m_pDefaultScreen = nullptr;
	TGUIActionMap m_oActionMap;
	TListener<TGUIInterface, PPropertyReader, PPropertyReaderParseError> m_oReaderErrorListener;
	TEmitter<TGUIInterface, RuntimeError> m_oErrorEmitter;
};

JPOG_ASSERT_SIZE(TGUIInterface::RuntimeError, 0x10);
JPOG_ASSERT_SIZE(TGUIInterface::TopLevelInfo, 0x20);
JPOG_ASSERT_SIZE(TGUIInterface, 0x138);

} // namespace Toshi
