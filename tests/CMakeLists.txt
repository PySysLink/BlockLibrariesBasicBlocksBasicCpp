# These tests run the installed simulator, so the engine, its support for C++ blocks and this library have to be installed
# in CMAKE_INSTALL_PREFIX
find_package(Python3 COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} -c "import pytest, pysyslink_toolkit" RESULT_VARIABLE PYTHON_TESTS_ERROR ERROR_QUIET)
if(PYTHON_TESTS_ERROR EQUAL 0)
    file(GLOB TEST_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/test_*.py)
    foreach(TEST_FILE ${TEST_FILES})
        get_filename_component(TEST_NAME ${TEST_FILE} NAME_WE)
        add_test(NAME ${TEST_NAME} COMMAND ${Python3_EXECUTABLE} -m pytest -q -p no:cacheprovider ${CMAKE_CURRENT_SOURCE_DIR}/${TEST_FILE})
        set_tests_properties(${TEST_NAME} PROPERTIES ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1;PYSYSLINK_PREFIX=${CMAKE_INSTALL_PREFIX}")
    endforeach()
else()
    message(STATUS "The tests will not run, they need the Python packages pytest and pysyslink_toolkit")
endif()
