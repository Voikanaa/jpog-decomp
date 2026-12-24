# The first classes of TGuiInterface.dll: what the GUI's renderer is based on.
add_library(toshi_gui STATIC
  TGUIColour.cpp
  TGUIColour.h
  TGUIContexts.cpp
  TGUIContexts.h
  TGUIDisplayContext.cpp
  TGUIDisplayContext.h
  TGUIFont.h
  TGUIFormattedText.cpp
  TGUIFormattedText.h
  TGUIRectangle.h
  TGUITextureSection.cpp
  TGUITextureSection.h
)
target_link_libraries(toshi_gui PUBLIC toshi_render)
