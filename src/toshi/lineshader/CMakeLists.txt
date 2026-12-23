# Shaders/D3D/TLineShaderD3D.dll reimplementation.
set(toshi_lineshader_sources
  TLineShader.cpp
  TLineShader.h
)
add_library(toshi_lineshader STATIC ${toshi_lineshader_sources})
target_link_libraries(toshi_lineshader PUBLIC toshi_render)

if(JPOG_X86)
  jpog_drop_in_dll(TLineShaderD3D toshi_lineshader_dll FOLDER Shaders/D3D
    SOURCES ${toshi_lineshader_sources} LIBRARIES toshi_render_dll)
endif()
