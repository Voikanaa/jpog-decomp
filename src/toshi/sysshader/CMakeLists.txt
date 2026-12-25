# Shaders/D3D/TSysShaderD3D.dll reimplementation (issue #93). Only for the x86 build, as it uses Direct3D 8.
set(toshi_sysshader_sources
  TSysShader.cpp
  TSysShader.h
)
add_library(toshi_sysshader STATIC ${toshi_sysshader_sources})
target_link_libraries(toshi_sysshader PUBLIC toshi_renderd3d)

jpog_drop_in_dll(TSysShaderD3D toshi_sysshader_dll FOLDER Shaders/D3D
  SOURCES ${toshi_sysshader_sources} ../render/ShaderAssembler.cpp ../render/TSysMesh.cpp
  LIBRARIES toshi_renderd3d_dll toshi_render_dll)
