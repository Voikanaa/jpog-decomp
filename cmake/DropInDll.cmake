# Our replacement for an original engine DLL: the same name, export names and ordinals
# (tools/make_module_def.py). It imports the kernel from TKernelInterface.dll (ours or the original,
# which export the same names), so the kernel's data is declared dllimport (JPOG_IMPORT_ENGINE_DATA).
# It replaces the original in the game copy unless JPOG_REPLACE_<MODULE> is OFF, which restores it.
#
#   jpog_drop_in_dll(PPropertyParser ppropertyparser_dll SOURCES <files> LIBRARIES <targets>)
#
# FOLDER is where in the game the DLL is, for those that aren't next to the executable.

find_package(Python3 REQUIRED COMPONENTS Interpreter)

function(jpog_drop_in_dll module target)
  cmake_parse_arguments(PARSE_ARGV 2 ARG "" "FOLDER" "SOURCES;LIBRARIES")
  set(file "${module}.dll")
  if(ARG_FOLDER)
    set(file "${ARG_FOLDER}/${file}")
  endif()
  set(def "${CMAKE_CURRENT_BINARY_DIR}/${module}.def")
  add_custom_command(
    OUTPUT "${def}"
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/make_module_def.py" ${module} "${def}"
    DEPENDS "${CMAKE_SOURCE_DIR}/symbols/${module}.exports.csv" "${CMAKE_SOURCE_DIR}/tools/make_module_def.py"
            "${CMAKE_SOURCE_DIR}/tools/coverage.py"
    COMMENT "Generating ${module}.def"
    VERBATIM)
  # Memory.cpp: global new/delete go to the kernel heap, as in jpog.exe.
  add_library(${target} SHARED ${ARG_SOURCES} "${CMAKE_SOURCE_DIR}/src/common/DllMain.cpp"
                               "${CMAKE_SOURCE_DIR}/src/game/Memory.cpp" "${def}")
  target_link_libraries(${target} PRIVATE jpog_common toshi_kernel_dll ${ARG_LIBRARIES})
  target_compile_definitions(${target} PRIVATE JPOG_IMPORT_ENGINE_DATA)
  # The import library gets its own name: jpog.exe links the original's (OriginalModules.cmake).
  set_target_properties(${target} PROPERTIES OUTPUT_NAME ${module} ARCHIVE_OUTPUT_NAME ${target})

  string(TOUPPER "JPOG_REPLACE_${module}" replace)
  option(${replace} "Run the game copy on our ${module}.dll" ON)
  if(EXISTS "${JPOG_GAME_DIR}/${file}")
    if(${replace})
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${target}>" "${JPOG_GAME_DIR}/${file}"
        COMMENT "Installing our ${module}.dll into ${JPOG_GAME_DIR}")
    elseif(EXISTS "${JPOG_ORIGINAL_DIR}/${file}")
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${JPOG_ORIGINAL_DIR}/${file}" "${JPOG_GAME_DIR}/${file}"
        COMMENT "Restoring the original ${module}.dll in ${JPOG_GAME_DIR}")
    endif()
  endif()
endfunction()
