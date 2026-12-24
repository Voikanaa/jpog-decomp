# TGuiInterface.dll reimplementation (issue #108), not complete yet.
add_library(toshi_gui STATIC
  TGUIActionMap.cpp
  TGUIActionMap.h
  TGUIColour.cpp
  TGUIColour.h
  TGUIContexts.cpp
  TGUIContexts.h
  TGUIDeserialisable.cpp
  TGUIDeserialisable.h
  TGUIDisplayContext.cpp
  TGUIDisplayContext.h
  TGUIEffectManager.cpp
  TGUIEffectManager.h
  TGUIFont.cpp
  TGUIFont.h
  TGUIFormattedText.cpp
  TGUIFormattedText.h
  TGUIFunction.cpp
  TGUIFunction.h
  TGUIInterface.cpp
  TGUIInterface.h
  TGUIMemory.cpp
  TGUIMemory.h
  TGUIPoint.cpp
  TGUIPoint.h
  TGUIPropertySpec.cpp
  TGUIPropertySpec.h
  TGUIRectangle.h
  TGUIScreen.h
  TGUITextureAnimation.cpp
  TGUITextureAnimation.h
  TGUITextureSection.cpp
  TGUITextureSection.h
  TGUIWidget.h
  TGUIWidgetAction.h
)
target_link_libraries(toshi_gui PUBLIC toshi_render toshi_input ppropertyparser)
