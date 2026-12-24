# TGuiInterface.dll reimplementation (issue #108).
set(toshi_gui_sources
  TGUIActionMap.cpp
  TGUIActionMap.h
  TGUIBlocks.cpp
  TGUIBlocks.h
  TGUIColour.cpp
  TGUIColour.h
  TGUIComponent.cpp
  TGUIComponent.h
  TGUIComponents.cpp
  TGUIComponents.h
  TGUIContexts.cpp
  TGUIContexts.h
  TGUIDeserialisable.cpp
  TGUIDeserialisable.h
  TGUIDisplayContext.cpp
  TGUIDisplayContext.h
  TGUIEffectManager.cpp
  TGUIEffectManager.h
  TGUIElement.cpp
  TGUIElement.h
  TGUIFont.cpp
  TGUIFont.h
  TGUIFormattedText.cpp
  TGUIFormattedText.h
  TGUIFunction.cpp
  TGUIFunction.h
  TGUIInputContext.cpp
  TGUIInputContext.h
  TGUIInterface.cpp
  TGUIInterface.h
  TGUILayoutManager.cpp
  TGUILayoutManager.h
  TGUIMemory.cpp
  TGUIMemory.h
  TGUIPoint.cpp
  TGUIPoint.h
  TGUIPropertySpec.cpp
  TGUIPropertySpec.h
  TGUIRectangle.h
  TGUIScreen.cpp
  TGUIScreen.h
  TGUIStyle.cpp
  TGUIStyle.h
  TGUITextureAnimation.cpp
  TGUITextureAnimation.h
  TGUITextureSection.cpp
  TGUITextureSection.h
  TGUIWidget.cpp
  TGUIWidget.h
  TGUIWidgetAction.cpp
  TGUIWidgetAction.h
  TGUIWidgetInfo.cpp
  TGUIWidgetInfo.h
  TGUIWindow.cpp
  TGUIWindow.h
)
add_library(toshi_gui STATIC ${toshi_gui_sources})
target_link_libraries(toshi_gui PUBLIC toshi_render toshi_input ppropertyparser)

if(JPOG_X86)
  jpog_drop_in_dll(TGuiInterface toshi_gui_dll SOURCES ${toshi_gui_sources}
    LIBRARIES toshi_input_dll original::PPropertyParser)
  target_compile_definitions(toshi_gui_dll PRIVATE JPOG_BUILD_TGUIINTERFACE JPOG_IMPORT_PPROPERTYPARSER_DATA)
endif()
