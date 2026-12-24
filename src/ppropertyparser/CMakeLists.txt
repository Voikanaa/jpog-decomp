# PPropertyParser.dll reimplementation (issue #25).
set(ppropertyparser_sources
  PProperties.cpp
  PProperties.h
  PPropertyBlock.cpp
  PPropertyBlock.h
  PPropertyName.cpp
  PPropertyName.h
  PPropertyReader.cpp
  PPropertyReader.h
  PPropertyValue.cpp
  PPropertyValue.h
  PPropertyWriter.cpp
  PPropertyWriter.h
)
add_library(ppropertyparser STATIC ${ppropertyparser_sources})
target_link_libraries(ppropertyparser PUBLIC toshi_kernel)

if(JPOG_X86)
  jpog_drop_in_dll(PPropertyParser ppropertyparser_dll SOURCES ${ppropertyparser_sources})
endif()
