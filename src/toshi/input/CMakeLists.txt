# TInputInterface.dll reimplementation (issue #85).
set(toshi_input_sources
  TInputDevice.cpp
  TInputDevice.h
  TInputInterface.cpp
  TInputInterface.h
)
add_library(toshi_input STATIC ${toshi_input_sources})
target_link_libraries(toshi_input PUBLIC toshi_kernel)

if(JPOG_X86)
  jpog_drop_in_dll(TInputInterface toshi_input_dll SOURCES ${toshi_input_sources})
  target_compile_definitions(toshi_input_dll PRIVATE JPOG_BUILD_TINPUTINTERFACE)
endif()
