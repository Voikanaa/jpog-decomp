# TRenderInterface.dll reimplementation (issue #88), in parts; the drop-in DLL comes when it is complete.
add_library(toshi_render STATIC
  TRenderInterface.h
  TRenderInterfaceResources.cpp
  TResource.cpp
  TResource.h
  TResourceNameMap.cpp
  TResourceNameMap.h
)
target_link_libraries(toshi_render PUBLIC toshi_kernel)
