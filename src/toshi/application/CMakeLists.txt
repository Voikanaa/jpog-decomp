# TApplication.dll reimplementation (issue #85).
set(toshi_application_sources
  TApplication.cpp
  TApplication.h
)
add_library(toshi_application STATIC ${toshi_application_sources})
target_link_libraries(toshi_application PUBLIC toshi_kernel)

if(JPOG_X86)
  jpog_drop_in_dll(TApplication toshi_application_dll SOURCES ${toshi_application_sources} LIBRARIES jpog_platform)
endif()
