# The application uses upstream modules directly; reject restored local patches.
if(NOT Python3_EXECUTABLE)
    if(CMAKE_HOST_WIN32)
        set(tooling_python "${CMAKE_CURRENT_SOURCE_DIR}/build/tooling-env/Scripts/python.exe")
    else()
        set(tooling_python "${CMAKE_CURRENT_SOURCE_DIR}/build/tooling-env/bin/python")
    endif()
    if(EXISTS "${tooling_python}")
        set(Python3_EXECUTABLE "${tooling_python}")
    endif()
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(upstream_verifier "${CMAKE_CURRENT_SOURCE_DIR}/../tools/verify_upstream_modules.py")
set(upstream_manifest "${CMAKE_CURRENT_SOURCE_DIR}/../tools/references/upstream-vehicle.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${upstream_verifier}" "${upstream_manifest}" "${CMAKE_CURRENT_SOURCE_DIR}/xrobot.lock")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${upstream_verifier}"
    RESULT_VARIABLE upstream_result
    ERROR_VARIABLE upstream_error
    OUTPUT_QUIET)
if(NOT upstream_result EQUAL 0)
    message(FATAL_ERROR "Upstream module verification failed: ${upstream_error}")
endif()
