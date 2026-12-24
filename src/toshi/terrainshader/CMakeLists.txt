# Shaders/D3D/TTerrainShaderD3D.dll reimplementation (issue #93), so far the grass. Only for the x86 build, as it uses
# Direct3D 8.
add_library(toshi_terrainshader STATIC
  TGrassShaderHAL.cpp
  TGrassShaderHAL.h
  TTerrainShaderHAL.cpp
  TTerrainShaderHAL.h
)
target_link_libraries(toshi_terrainshader PUBLIC toshi_renderd3d)
