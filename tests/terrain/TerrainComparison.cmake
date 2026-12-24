# Runs terrain_comparison with the original SimJPTerrain.dll and with ours, and compares the logs.
#   cmake -DPROGRAM=<exe> -DGAME=<game folder> -DOUR_TERRAIN=<folder> -DOUTPUT=<folder> -P TerrainComparison.cmake
file(REMOVE_RECURSE "${OUTPUT}")
file(MAKE_DIRECTORY "${OUTPUT}")
set(system_path "$ENV{PATH}")
function(run version)
  # Windows looks for DLLs in PATH from left to right.
  set(folders ${ARGN} "${GAME}")
  set(ENV{PATH} "${folders};${system_path}")
  execute_process(COMMAND "${PROGRAM}" "${GAME}" ${version}.log WORKING_DIRECTORY "${OUTPUT}"
                  RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The run '${version}' failed: ${result}, see the end of ${OUTPUT}/${version}.log")
  endif()
endfunction()
run(original)
run(ours "${OUR_TERRAIN}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${OUTPUT}/original.log" "${OUTPUT}/ours.log"
                RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "Different: ${OUTPUT}/original.log and ours.log")
endif()
