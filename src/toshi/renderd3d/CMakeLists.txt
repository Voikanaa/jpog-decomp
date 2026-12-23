# TRenderD3DInterface.dll reimplementation (issue #94), in parts; the drop-in DLL comes when it is complete.
# Only for the x86 build; the portable one draws with bgfx.
add_library(toshi_renderd3d STATIC
  Direct3D8.h
  TIndexBlockResource.cpp
  TIndexBlockResource.h
  TOrderTable.cpp
  TOrderTable.h
  TRenderContextD3D.cpp
  TRenderContextD3D.h
  TRenderD3DInterface.cpp
  TRenderD3DInterface.h
  TTextureResourceHAL.cpp
  TTextureResourceHAL.h
  TVertexBlockResource.cpp
  TVertexBlockResource.h
)
target_link_libraries(toshi_renderd3d PUBLIC toshi_render)
target_compile_definitions(toshi_renderd3d PRIVATE JPOG_BUILD_TRENDERD3DINTERFACE)
