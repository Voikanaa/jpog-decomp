# Runs gui_comparison with the original TGuiInterface.dll and with ours, and compares the logs and saved GUI files.
#   cmake -DPROGRAM=<exe> -DGAME=<game folder> -DOUR_DLLS=<folders of the DLLs both use> -DOUR_GUI=<folder> -DOUTPUT=<folder>
#         -P GuiComparison.cmake
file(REMOVE_RECURSE "${OUTPUT}")
file(MAKE_DIRECTORY "${OUTPUT}")
set(system_path "$ENV{PATH}")
foreach(version original ours)
  # Windows looks for DLLs in PATH from left to right.
  set(folders ${OUR_DLLS})
  if(version STREQUAL "ours")
    list(APPEND folders "${OUR_GUI}")
  endif()
  set(ENV{PATH} "${folders};${GAME};${system_path}")
  execute_process(COMMAND "${PROGRAM}" "${GAME}" ${version}.log WORKING_DIRECTORY "${OUTPUT}"
                  RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The run with the ${version} DLL failed: ${result}")
  endif()
endforeach()
foreach(extension log log.gui)
  if(NOT EXISTS "${OUTPUT}/original.${extension}" OR NOT EXISTS "${OUTPUT}/ours.${extension}")
    message(FATAL_ERROR "Missing: *.${extension} in ${OUTPUT}")
  endif()
  file(SHA256 "${OUTPUT}/original.${extension}" original)
  file(SHA256 "${OUTPUT}/ours.${extension}" ours)
  if(NOT original STREQUAL ours)
    message(FATAL_ERROR "Different: ${OUTPUT}/original.${extension} and ours.${extension}")
  endif()
endforeach()
