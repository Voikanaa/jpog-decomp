#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/strings/TWString.h"

#include <cstddef>

namespace Toshi
{

class TCString;
class TGUIFontFactory;
class TGUIScreen;
class TGUISoundFactory;
class TGUITextureFactory;
class TGUITextureSection;
class TGUIWidget;
class TKernelInterface;
class TPCString;

// The GUI (TGuiInterface.dll): the fonts, styles, textures and dialogs read from `.gui` files.
// Declaration only; the engine creates it (TClass::CreateObject), never we.
class TGUIInterface : public TObject, public TRefCounted
{
public:
	// Thrown for errors in the GUI's files.
	class RuntimeError
	{
	public:
		TWString m_oTitle; // our names
		TWString m_oMessage;
	};

	TClass& GetClass() const override;

	void Create();
	bool LoadDefinitionFile(const TCString& path);
	void AddScreenInstance(TGUIScreen* screen);
	// The dialogs of the `.gui` files, by name.
	TGUIWidget* FindTopLevelInstance(const TPCString& name, unsigned int skus) const;
	TGUITextureSection* FindTextureSection(const TPCString& name) const;
	void SetKernelInterface(TKernelInterface* kernel);
	void SetTextureFactory(TGUITextureFactory* factory);
	void SetFontFactory(TGUIFontFactory* factory);
	void SetSoundFactory(TGUISoundFactory* factory);
	// The original game reads the member inline.
	TEmitter<TGUIInterface, RuntimeError>* GetErrorEmitter() { return &m_oErrorEmitter; }

private:
	TGUIInterface();

	unsigned char m_aUnknown8[0x124];
	TEmitter<TGUIInterface, RuntimeError> m_oErrorEmitter; // +0x12C
};

JPOG_ASSERT_SIZE(TGUIInterface::RuntimeError, 0x10);
JPOG_ASSERT_SIZE(TGUIInterface, 0x138);

} // namespace Toshi
