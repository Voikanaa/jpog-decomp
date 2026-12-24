# Shaders/D3D/TTerrainShaderD3D.dll reimplementation (issue #93): terrain, sky, water and grass. Only for the x86 build,
# as it uses Direct3D 8.
set(toshi_terrainshader_sources
  TGrassShaderHAL.cpp
  TGrassShaderHAL.h
  TTerrainShaderHAL.cpp
  TTerrainShaderHAL.h
  TWaterShaderHAL.cpp
  TWaterShaderHAL.h
  TerrainGpuPrograms.h
  TerrainIndices.cpp
  TerrainIndices.h
  TerrainSetup.cpp
  TerrainShaderParts.h
  TerrainSky.cpp
  TerrainTexture.cpp
  TerrainWater.cpp
)
add_library(toshi_terrainshader STATIC ${toshi_terrainshader_sources})
target_link_libraries(toshi_terrainshader PUBLIC toshi_renderd3d)

jpog_drop_in_dll(TTerrainShaderD3D toshi_terrainshader_dll FOLDER Shaders/D3D
  SOURCES ${toshi_terrainshader_sources} ../render/ImageFile.cpp ../render/LightScattering.cpp
    ../render/ShaderAssembler.cpp
  LIBRARIES toshi_renderd3d_dll toshi_render_dll original::TTerrainInterface)
