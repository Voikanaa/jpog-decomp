# TRenderInterface.dll reimplementation (issue #88), in parts; the drop-in DLL comes when it is complete.
add_library(toshi_render STATIC
  DefineClass.h
  TIndexPoolResource.cpp
  TIndexPoolResource.h
  TMaterial.cpp
  TMaterial.h
  TMesh.cpp
  TMesh.h
  TRenderAdapter.cpp
  TRenderAdapter.h
  TRenderInterface.h
  TRenderInterfaceResources.cpp
  TResource.cpp
  TResource.h
  TResourceNameMap.cpp
  TResourceNameMap.h
  TShader.cpp
  TTextureResource.cpp
  TTextureResource.h
  TVertexPoolResource.cpp
  TVertexPoolResource.h
)
target_link_libraries(toshi_render PUBLIC toshi_kernel)
