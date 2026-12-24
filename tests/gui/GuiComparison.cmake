# Runs gui_comparison with the original TGuiInterface.dll and PGUICore.dll, with one of ours and with both, and compares
# the logs and saved GUI files.
#   cmake -DPROGRAM=<exe> -DGAME=<game folder> -DOUR_DLLS=<folders of the DLLs all use> -DOUR_GUI=<folder>
#         -DOUR_WIDGETS=<folder> -DOUTPUT=<folder> -P GuiComparison.cmake
file(REMOVE_RECURSE "${OUTPUT}")
file(MAKE_DIRECTORY "${OUTPUT}")
set(system_path "$ENV{PATH}")
function(run version)
  # Windows looks for DLLs in PATH from left to right.
  set(folders ${OUR_DLLS} ${ARGN})
  set(ENV{PATH} "${folders};${GAME};${system_path}")
  execute_process(COMMAND "${PROGRAM}" "${GAME}" ${version}.log WORKING_DIRECTORY "${OUTPUT}"
                  RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The run '${version}' failed: ${result}, see the end of ${OUTPUT}/${version}.log")
  endif()
endfunction()
run(original)
run(our_gui "${OUR_GUI}")
run(our_widgets "${OUR_WIDGETS}")
run(ours "${OUR_GUI}" "${OUR_WIDGETS}")
foreach(version our_gui our_widgets ours)
  foreach(extension log log.gui)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${OUTPUT}/original.${extension}"
                                                               "${OUTPUT}/${version}.${extension}"
                    RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
      message(FATAL_ERROR "Different: ${OUTPUT}/original.${extension} and ${version}.${extension}")
    endif()
  endforeach()
endforeach()
