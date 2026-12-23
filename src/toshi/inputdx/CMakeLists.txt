# TInputDXInterface.dll reimplementation (issue #85): input through DirectInput 8, from the Windows
# SDK. Only for the x86 build; the portable one reads its input with SDL3.
set(toshi_inputdx_sources
  TInputDXDevice.cpp
  TInputDXDevice.h
  TInputDXInterface.cpp
  TInputDXInterface.h
)
add_library(toshi_inputdx STATIC ${toshi_inputdx_sources})
target_link_libraries(toshi_inputdx PUBLIC toshi_input dinput8 dxguid)

jpog_drop_in_dll(TInputDXInterface toshi_inputdx_dll
  SOURCES ${toshi_inputdx_sources}
  LIBRARIES toshi_input_dll dinput8 dxguid)
