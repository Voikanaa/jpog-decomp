# Shaders/D3D/TSpriteShaderD3D.dll reimplementation (issue #93). Only for the x86 build, as it uses Direct3D 8.
set(toshi_spriteshader_sources
  TSpriteShaderHAL.cpp
  TSpriteShaderHAL.h
)
add_library(toshi_spriteshader STATIC ${toshi_spriteshader_sources})
target_link_libraries(toshi_spriteshader PUBLIC toshi_renderd3d)

jpog_drop_in_dll(TSpriteShaderD3D toshi_spriteshader_dll FOLDER Shaders/D3D
  SOURCES ${toshi_spriteshader_sources} ../render/ShaderAssembler.cpp ../render/TSpriteShader.cpp
  LIBRARIES toshi_renderd3d_dll toshi_render_dll)
