# Prepare the generated inputs from the dependency sources in this repository.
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
set(xrobot_generator "${CMAKE_CURRENT_LIST_DIR}/generate_xrobot.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${xrobot_generator}" "${CMAKE_CURRENT_SOURCE_DIR}/xrobot.lock")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${xrobot_generator}" --prepare
    RESULT_VARIABLE xrobot_result
    ERROR_VARIABLE xrobot_error)
if(NOT xrobot_result STREQUAL "0")
    message(FATAL_ERROR "XRobot preparation failed. Install xrobot==1.0.1 in ${Python3_EXECUTABLE}.\n${xrobot_error}")
endif()
