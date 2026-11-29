set(GIT_COMMIT_HASH "unknown")

find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} describe --always --dirty
        WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
        OUTPUT_VARIABLE _git_hash
        RESULT_VARIABLE _git_result
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(_git_result EQUAL 0 AND _git_hash)
        set(GIT_COMMIT_HASH "${_git_hash}")
    endif()
endif()

message(STATUS "${PROJECT_NAME}: git hash is ${GIT_COMMIT_HASH}")

