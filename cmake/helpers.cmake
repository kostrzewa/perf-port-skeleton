function(add_test SRC_FILE)
    # get the simple test name
    get_filename_component(TARGET_NAME ${SRC_FILE} NAME_WE)

    # target definitions
    add_executable(${TARGET_NAME} ${SRC_FILE})
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/tests/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_BINARY_DIR}/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(${TARGET_NAME} PRIVATE ${DEPENDENCIES_LIBS})

    # optional arguments are passed "as is" to the test command
    set(COMMAND_ARGS ${ARGN})

    # test options
    add_test(NAME ${TARGET_NAME} COMMAND ${TARGET_NAME} ${COMMAND_ARGS})

    ## set reasonable defaults to limit oversubscription
    set_tests_properties(${TARGET_NAME} 
      PROPERTIES
      ENVIRONMENT 
        "KTUNE_DISABLE_TUNING=1;OMP_NUM_THREADS=4;OMP_PROC_BIND=spread;OMP_PLACES=threads"
    )
endfunction()


function(add_parallel_test SRC_FILE NUM_PROCS)
    # get the simple test name
    get_filename_component(PATH ${SRC_FILE} REALPATH)
    get_filename_component(TARGET_NAME ${PATH} NAME_WE)

    # target definitions
    add_executable(${TARGET_NAME} ${SRC_FILE})
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/tests/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_BINARY_DIR}/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(${TARGET_NAME} PRIVATE ${DEPENDENCIES_LIBS})

    # optional arguments are passed "as is" to the test command
    set(COMMAND_ARGS ${ARGN})

    ## running locally we want the tests to be able to oversubscribe and work without pinning
    ## so multiple tests can run at the same time and we are not limited by the number of available cores
    ## we assume that this is with OpenMPI's mpirun
    add_test(NAME ${TARGET_NAME} COMMAND ${MPIEXEC} ${MPIEXEC_NUMPROC_FLAG} ${NUM_PROCS} --oversubscribe --bind-to none ${TARGET_NAME} ${COMMAND_ARGS})
    ## otherwise we set reasonable defaults to limit oversubscription
    ## note that for the MPI tests we use a single thread per MPI rank
    ## which may not be ideal from the point-of-view of
    ## detecting race conditions
    set_tests_properties(${TARGET_NAME} 
      PROPERTIES
      ENVIRONMENT
        "KTUNE_DISABLE_TUNING=1;OMP_NUM_THREADS=1"
    )
endfunction()


function(add_benchmark SRC_FILE)
    # optional second argument: name of the variable the target name is returned in
    # get the simple test name
    get_filename_component(TARGET_NAME ${SRC_FILE} NAME_WE)

    # target definitions
    add_executable(${TARGET_NAME} ${SRC_FILE})
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_SOURCE_DIR}/benchmarks/include)
    target_include_directories(${TARGET_NAME} PRIVATE ${CMAKE_BINARY_DIR}/include)
    target_link_libraries(${TARGET_NAME} PRIVATE ${Kronos_DEP_LIBS})
endfunction()

# Manual tests (tests/manual): statistical or long-running tests that are not part of the
# continuous testing. Built only with -DBUILD_MANUAL_TESTS=ON; registered with CTest
# under the label "manual", so they run with `ctest -L manual` and are excluded by
# `ctest -LE manual`. Arguments as for add_kronos_test.
function(add_manual_test SRC_FILE)
    add_kronos_test(${SRC_FILE} ${ARGN})
    get_filename_component(TARGET_NAME ${SRC_FILE} NAME_WE)
    set_property(TEST ${TARGET_NAME} APPEND PROPERTY LABELS manual)
endfunction()
