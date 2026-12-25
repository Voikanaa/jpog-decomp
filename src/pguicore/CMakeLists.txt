# PGUICore.dll reimplementation (issue #111).
set(pguicore_sources
  LayoutHelpers.h
  MenuHelpers.h
  PGUIButton.cpp
  PGUIButton.h
  PGUIClass.h
  PGUIClassDefinition.h
  PGUIDialog.cpp
  PGUIDialog.h
  PGUIDiscLayout.cpp
  PGUIDiscLayout.h
  PGUIDiscMenuDialog.cpp
  PGUIDiscMenuDialog.h
  PGUIGridLayout.cpp
  PGUIGridLayout.h
  PGUIHorizontalSplit.cpp
  PGUIHorizontalSplit.h
  PGUIItemData.cpp
  PGUIItemChangeEvent.h
  PGUIItemData.h
  PGUILabel.cpp
  PGUILabel.h
  PGUILayoutManager.cpp
  PGUILayoutManager.h
  PGUIListBox.cpp
  PGUIListBox.h
  PGUIListItem.cpp
  PGUIListItem.h
  PGUIMenuBar.cpp
  PGUIMenuBar.h
  PGUIMenuButtons.h
  PGUIMenuDialog.cpp
  PGUIMenuDialog.h
  PGUIMenuTree.cpp
  PGUIMenuTree.h
  PGUIMenuTreeItem.cpp
  PGUIMenuTreeItem.h
  PGUIMenuTreeItemStyle.cpp
  PGUIMenuTreeItemStyle.h
  PGUIOverlayLayout.cpp
  PGUIOverlayLayout.h
  PGUIOwnerDraw.cpp
  PGUIOwnerDraw.h
  PGUIPanel.cpp
  PGUIPanel.h
  PGUIPropertyValueFactory.cpp
  PGUIPropertyValueFactory.h
  PGUIPushButton.cpp
  PGUIPushButton.h
  PGUIRowData.cpp
  PGUIRowData.h
  PGUIRowEvents.h
  PGUISliderBar.cpp
  PGUISliderBar.h
  PGUIStackLayout.cpp
  PGUIStackLayout.h
  PGUITableBox.cpp
  PGUITableBox.h
  PGUIToggleButton.cpp
  PGUIToggleButton.h
  PGUIVerticalSplit.cpp
  PGUIVerticalSplit.h
  ValueArrays.h
  WidgetHelpers.h
)
add_library(pguicore STATIC ${pguicore_sources})
target_link_libraries(pguicore PUBLIC toshi_gui toshi_input)

if(JPOG_X86)
  jpog_drop_in_dll(PGUICore pguicore_dll SOURCES ${pguicore_sources}
    LIBRARIES toshi_gui_dll toshi_input_dll original::PPropertyParser)
  target_compile_definitions(pguicore_dll PRIVATE JPOG_BUILD_PGUICORE JPOG_IMPORT_PPROPERTYPARSER_DATA)
endif()
