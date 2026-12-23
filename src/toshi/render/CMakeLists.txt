# TRenderInterface.dll reimplementation (issue #88).
set(toshi_render_sources
  DefineClass.h
  SceneChildren.h
  TAtmosphere.cpp
  TAtmosphere.h
  TCameraObject.cpp
  TCameraObject.h
  TDBase.cpp
  TDBase.h
  TDImp.cpp
  TDImp.h
  TDebugText.cpp
  TDebugText.h
  TGFXFileObject.cpp
  TGFXFileObject.h
  TIndexPoolResource.cpp
  TIndexPoolResource.h
  TKeyframeLibrary.cpp
  TKeyframeLibrary.h
  TMaterial.cpp
  TMaterial.h
  TMaterialLibrary.cpp
  TMaterialLibrary.h
  TMaterialLibraryManager.cpp
  TMaterialLibraryManager.h
  TMesh.cpp
  TMesh.h
  TModel.cpp
  TModel.h
  TRenderAdapter.cpp
  TRenderAdapter.h
  TRenderCapture.cpp
  TRenderCapture.h
  TRenderContext.cpp
  TRenderContext.h
  TRenderInterface.cpp
  TRenderInterface.h
  TRenderInterfaceResources.cpp
  TResource.cpp
  TResource.h
  TResourceNameMap.cpp
  TResourceNameMap.h
  TScene.cpp
  TScene.h
  TSceneObject.cpp
  TSceneObject.h
  TShader.cpp
  TSkeleton.cpp
  TSkeleton.h
  TSkeletonInstance.cpp
  TSkeletonInstance.h
  TSun.cpp
  TSun.h
  TTextureResource.cpp
  TTextureResource.h
  TVertexPoolResource.cpp
  TVertexPoolResource.h
  TViewport.cpp
  TViewport.h
)
add_library(toshi_render STATIC ${toshi_render_sources})
target_link_libraries(toshi_render PUBLIC toshi_kernel)

if(JPOG_X86)
  jpog_drop_in_dll(TRenderInterface toshi_render_dll SOURCES ${toshi_render_sources} LIBRARIES jpog_platform)
  target_compile_definitions(toshi_render_dll PRIVATE JPOG_BUILD_TRENDERINTERFACE)
endif()
