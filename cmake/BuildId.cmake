# Writes build_id.hpp with the Git commit the game is being built from. Runs on every build (not just when
# CMake configures), so pulling new code always gives a new build id. The file is only rewritten when the id
# changes, so it doesn't cause needless rebuilds. Without Git, the id is "unknown".
execute_process(COMMAND git rev-parse --short=8 HEAD
                WORKING_DIRECTORY "${SRC_DIR}"
                OUTPUT_VARIABLE BUILD_ID OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE git_result ERROR_QUIET)
if(NOT git_result EQUAL 0 OR BUILD_ID STREQUAL "")
  set(BUILD_ID "unknown")
endif()
set(content "// Made by cmake/BuildId.cmake on every build. Don't edit.\n#define BB_BUILD_ID \"${BUILD_ID}\"\n")
if(EXISTS "${OUT_FILE}")
  file(READ "${OUT_FILE}" old)
endif()
if(NOT old STREQUAL content)
  file(WRITE "${OUT_FILE}" "${content}")
endif()
