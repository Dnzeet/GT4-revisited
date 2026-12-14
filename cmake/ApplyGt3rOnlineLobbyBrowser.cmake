set(_gt4r_lobby_patch "${CMAKE_SOURCE_DIR}/patches/engine/online-lobby-browse-row.patch")
if(NOT EXISTS "${_gt4r_lobby_patch}")
  message(FATAL_ERROR "SpecII's online lobby patch is missing: ${_gt4r_lobby_patch}")
endif()

# CMake may configure more than once in the same checkout. Recognize an already-applied patch;
# otherwise require the pinned shared-engine source to match before applying it.
execute_process(
  COMMAND git apply --reverse --check "${_gt4r_lobby_patch}"
  WORKING_DIRECTORY "${GT3R_DIR}"
  RESULT_VARIABLE _gt4r_lobby_patch_reversed
  OUTPUT_QUIET ERROR_QUIET)
if(_gt4r_lobby_patch_reversed EQUAL 0)
  return()
endif()

execute_process(
  COMMAND git apply --check "${_gt4r_lobby_patch}"
  WORKING_DIRECTORY "${GT3R_DIR}"
  RESULT_VARIABLE _gt4r_lobby_patch_check
  OUTPUT_QUIET ERROR_VARIABLE _gt4r_lobby_patch_error)
if(NOT _gt4r_lobby_patch_check EQUAL 0)
  message(FATAL_ERROR "Cannot apply the SpecII online-lobby integration patch to ${GT3R_DIR}: ${_gt4r_lobby_patch_error}")
endif()

execute_process(
  COMMAND git apply "${_gt4r_lobby_patch}"
  WORKING_DIRECTORY "${GT3R_DIR}"
  RESULT_VARIABLE _gt4r_lobby_patch_result
  OUTPUT_QUIET ERROR_VARIABLE _gt4r_lobby_patch_error)
if(NOT _gt4r_lobby_patch_result EQUAL 0)
  message(FATAL_ERROR "Failed to apply the SpecII online-lobby integration patch: ${_gt4r_lobby_patch_error}")
endif()
