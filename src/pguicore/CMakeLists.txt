# PGUICore.dll reimplementation (issue #111).
set(pguicore_sources
  LayoutHelpers.h
  PGUIClass.h
  PGUIClassDefinition.h
  PGUIDialog.h
  PGUIDiscLayout.cpp
  PGUIDiscLayout.h
  PGUIGridLayout.cpp
  PGUIGridLayout.h
  PGUILayoutManager.cpp
  PGUILayoutManager.h
  PGUIOverlayLayout.cpp
  PGUIOverlayLayout.h
  PGUIPushButton.h
  PGUIStackLayout.cpp
  PGUIStackLayout.h
)
add_library(pguicore STATIC ${pguicore_sources})
target_link_libraries(pguicore PUBLIC toshi_gui toshi_input)

if(JPOG_X86)
  jpog_drop_in_dll(PGUICore pguicore_dll SOURCES ${pguicore_sources}
    LIBRARIES toshi_gui_dll original::PPropertyParser)
  target_compile_definitions(pguicore_dll PRIVATE JPOG_BUILD_PGUICORE JPOG_IMPORT_PPROPERTYPARSER_DATA)
endif()
