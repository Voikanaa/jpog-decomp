# TTerrainInterface.dll reimplementation (all but construction and rendering).
add_library(toshi_terrain STATIC
  THeightField.cpp
  THeightField.h
  TTerrainBuffers.h
  TTerrainDecal.cpp
  TTerrainDecal.h
  TTerrainDecalMesh.cpp
  TTerrainDecalMesh.h
  TTerrainDecalSection.cpp
  TTerrainDecalSection.h
  TTerrainInterface.cpp
  TTerrainInterface.h
  TTerrainQuadTree.cpp
  TTerrainQuadTree.h
  TTerrainSection.cpp
  TTerrainSection.h
  Truncation.h
)
target_link_libraries(toshi_terrain PUBLIC toshi_render)
