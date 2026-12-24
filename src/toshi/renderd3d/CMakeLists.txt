# TRenderD3DInterface.dll reimplementation (issue #94). Only for the x86 build; the portable one draws with bgfx.
set(toshi_renderd3d_sources
  DebugText.cpp
  DebugText.h
  Direct3D8.h
  TD3DAdapter.h
  TIndexBlockResource.cpp
  TIndexBlockResource.h
  TMSWindow.cpp
  TMSWindow.h
  TModelD3D.cpp
  TModelD3D.h
  TOrderTable.cpp
  TOrderTable.h
  TRenderCaptureD3D.cpp
  TRenderCaptureD3D.h
  TRenderContextD3D.cpp
  TRenderContextD3D.h
  TRenderD3DInterface.cpp
  TRenderD3DInterface.h
  TTextureResourceHAL.cpp
  TTextureResourceHAL.h
  TVertexBlockResource.cpp
  TVertexBlockResource.h
)
add_library(toshi_renderd3d STATIC ${toshi_renderd3d_sources})
target_link_libraries(toshi_renderd3d PUBLIC toshi_render toshi_inputdx)
target_compile_definitions(toshi_renderd3d PRIVATE JPOG_BUILD_TRENDERD3DINTERFACE)

jpog_drop_in_dll(TRenderD3DInterface toshi_renderd3d_dll
  SOURCES ${toshi_renderd3d_sources} ../render/ImageFile.cpp
  LIBRARIES toshi_render_dll toshi_inputdx_dll toshi_input_dll dinput8 dxguid)
target_compile_definitions(toshi_renderd3d_dll PRIVATE JPOG_BUILD_TRENDERD3DINTERFACE)
