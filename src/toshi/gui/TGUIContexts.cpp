#include "toshi/gui/TGUIContexts.h"

#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TGUITextureFactory, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(TGUIFontFactory, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(TGUISoundFactory, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(TGUIAudioContext, TObject)

TGUITextureFactory::TGUITextureFactory()
{
}

TGUITextureFactory::~TGUITextureFactory()
{
}

TGUIFontFactory::TGUIFontFactory()
{
}

TGUIFontFactory::~TGUIFontFactory()
{
}

TGUISoundFactory::TGUISoundFactory()
{
}

TGUISoundFactory::~TGUISoundFactory()
{
}

TGUIAudioContext::TGUIAudioContext()
{
}

TGUIAudioContext::~TGUIAudioContext()
{
}

} // namespace Toshi
