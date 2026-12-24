# PGUIRenderer.dll reimplementation (issue #106).
set(pguirenderer_sources
  PGUITRDisplayContext.cpp
  PGUITRDisplayContext.h
  PGUITRFontFactory.cpp
  PGUITRFontFactory.h
  PGUITRRenderObject.cpp
  PGUITRRenderObject.h
  PGUITRTextureFactory.cpp
  PGUITRTextureFactory.h
)
add_library(pguirenderer STATIC ${pguirenderer_sources})
target_link_libraries(pguirenderer PUBLIC toshi_gui toshi_input)

if(JPOG_X86)
  jpog_drop_in_dll(PGUIRenderer pguirenderer_dll SOURCES ${pguirenderer_sources}
    LIBRARIES toshi_render_dll original::TGuiInterface)
  target_compile_definitions(pguirenderer_dll PRIVATE JPOG_BUILD_PGUIRENDERER)
endif()
