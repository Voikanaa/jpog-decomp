# Finds the original game (JPOG_ORIGINAL_DIR) and, in the x86 build, makes the copy that jpog.exe runs
# in (JPOG_GAME_DIR) the first time. An existing copy is never touched: delete it to get a new one.

if(EXISTS "${JPOG_ORIGINAL_DIR}/TKernelInterface.dll")
  message(STATUS "Original game: ${JPOG_ORIGINAL_DIR}")
  if(JPOG_X86 AND NOT EXISTS "${JPOG_GAME_DIR}")
    message(STATUS "Copying the game to ${JPOG_GAME_DIR} (about 500 MB, once)")
    # Renamed when complete, so an interrupted copy starts again. The permissions are not copied:
    # files from a disc can be read-only, and the build replaces some of them.
    file(REMOVE_RECURSE "${JPOG_GAME_DIR}.partial")
    file(COPY "${JPOG_ORIGINAL_DIR}/" DESTINATION "${JPOG_GAME_DIR}.partial" NO_SOURCE_PERMISSIONS
      REGEX "\\.[Ii][Ss][Oo]$" EXCLUDE)
    file(RENAME "${JPOG_GAME_DIR}.partial" "${JPOG_GAME_DIR}")
  endif()
else()
  message(STATUS "Original game: not found in ${JPOG_ORIGINAL_DIR}; tests that compare with it are skipped")
  if(EXISTS "${CMAKE_SOURCE_DIR}/JPOG/TKernelInterface.dll")
    message(WARNING "The game folders have new names: rename JPOG/ to original_game/ and game/ to game_run/")
  endif()
endif()
