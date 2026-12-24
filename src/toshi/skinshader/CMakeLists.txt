# Shaders/D3D/TSkinShaderD3D.dll reimplementation (issue #93). Only for the x86 build, as it uses Direct3D 8.
set(toshi_skinshader_sources
  TSkinShaderHAL.cpp
  TSkinShaderHAL.h
)
add_library(toshi_skinshader STATIC ${toshi_skinshader_sources})
target_link_libraries(toshi_skinshader PUBLIC toshi_renderd3d)

jpog_drop_in_dll(TSkinShaderD3D toshi_skinshader_dll FOLDER Shaders/D3D
  SOURCES ${toshi_skinshader_sources} ../render/LightScattering.cpp ../render/ShaderAssembler.cpp ../render/TSkinMesh.cpp
  LIBRARIES toshi_renderd3d_dll toshi_render_dll)
