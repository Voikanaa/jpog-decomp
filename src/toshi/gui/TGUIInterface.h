#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIActionMap.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TMinterm.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWString.h"

class PPropertyBlock;
class PPropertyReader;
class PPropertyReaderParseError;
class PPropertyWriter;

namespace Toshi
{

class TCString;
class TGUIComponentInfo;
class TGUIFontFactory;
class TGUILayoutInfo;
class TGUIScreen;
class TGUISoundFactory;
class TGUIStyle;
class TGUITextureFactory;
class TGUIWidget;
class TGUIWidgetInfo;
class TKernelInterface;

// The GUI (TGuiInterface.dll): the fonts, styles, textures and dialogs read from `.gui` files. Not complete yet: our
// code can't create one, only use the original's (TClass::CreateObject).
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
		TGUIWidget* m_pWidget;
		TSumOfMinterms m_oSkus;
	};

	TClass& GetClass() const override;

	void Create();
	// Our names for the parameters: `skus` are defined for the file's conditions.
	bool LoadDefinitionFile(const TCString& path);
	bool LoadDefinitionFile(const TCString& path, const TArray<TPCString>& skus);
	bool SaveDefinitionFile(const TCString& path);

	void AddScreenInstance(TGUIScreen* screen);
	// The dialogs of the `.gui` files, by name.
	TGUIWidget* FindTopLevelInstance(const TPCString& name, unsigned int skus) const;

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

protected:
	static bool TSTDCALL OnReaderError(TGUIInterface* self, PPropertyReader* reader, PPropertyReaderParseError* error);

private:
	TGUIInterface();

	TKernelInterface* m_pKernelInterface;
	PPropertyReader* m_pReader;
	PPropertyWriter* m_pWriter;
	TGUITextureFactory* m_pTextureFactory;
	TGUIFontFactory* m_pFontFactory;
	TGUISoundFactory* m_pSoundFactory;
	TNodeList<TGUIStyle> m_oStyles;
	TNodeList<TopLevelInfo> m_oTopLevelInstances;
	TNodeList<TGUIWidget> m_oScreens;
	TNodeList<TGUITextureSection> m_oTextureSections;
	TNodeList<TGUIFont> m_oFonts;
	TArray<TPCString> m_oSkus;
	TGUIScreen* m_pDefaultScreen;
	TGUIActionMap m_oActionMap;
	TListener<TGUIInterface, PPropertyReader, PPropertyReaderParseError> m_oReaderErrorListener;
	TEmitter<TGUIInterface, RuntimeError> m_oErrorEmitter;
};

JPOG_ASSERT_SIZE(TGUIInterface::RuntimeError, 0x10);
JPOG_ASSERT_SIZE(TGUIInterface::TopLevelInfo, 0x20);
JPOG_ASSERT_SIZE(TGUIInterface, 0x138);

} // namespace Toshi
