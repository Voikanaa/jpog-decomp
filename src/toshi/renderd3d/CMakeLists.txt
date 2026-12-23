# TRenderD3DInterface.dll reimplementation (issue #94), in parts; the drop-in DLL comes when it is complete.
# Only for the x86 build; the portable one draws with bgfx.
add_library(toshi_renderd3d STATIC
  Direct3D8.h
  TOrderTable.cpp
  TOrderTable.h
  TRenderContextD3D.cpp
  TRenderContextD3D.h
  TRenderD3DInterface.cpp
  TRenderD3DInterface.h
  TRenderD3DResources.h
)
target_link_libraries(toshi_renderd3d PUBLIC toshi_render)
