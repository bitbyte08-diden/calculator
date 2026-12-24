cmake_minimum_required(VERSION 3.20)
project(console_calculator LANGUAGES CXX)

option(ENABLE_ADVANCED "Build the advanced calculator and register 64 extra tests" OFF)
option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(ENABLE_SANITIZERS AND (MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"))
    message(FATAL_ERROR "The optional sanitizer flags require GCC or Clang.")
endif()

enable_testing()

set(suite "${CMAKE_CURRENT_SOURCE_DIR}/calculator.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${suite}")
file(STRINGS "${suite}" cases REGEX "^TEST_CASE[(]s([1-9]|10)_[a-z0-9_]+[)]")

list(LENGTH cases count)
if(NOT count EQUAL 160)
    message(FATAL_ERROR "Expected 160 public test cases, found ${count}.")
endif()

function(add_calculator target)
    add_executable(${target} calculator.cpp calculator.hpp)
    target_compile_definitions(${target} PRIVATE ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_17)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    if(ENABLE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined
            -fno-sanitize-recover=all -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

function(add_suite target label steps)
    foreach(line IN LISTS cases)
        string(REGEX REPLACE "^TEST_CASE[(]([a-z0-9_]+)[)].*" "\\1" name "${line}")

        if(NOT name MATCHES "^s${steps}_")
            continue()
        endif()

        add_test(NAME "${name}" COMMAND ${target} "${name}")
        set_tests_properties("${name}" PROPERTIES LABELS "${label}" TIMEOUT 10)
    endforeach()
endfunction()

add_calculator(calculator)
add_calculator(calculator_tests CALCULATOR_TESTS)
add_suite(calculator_tests basic "[1-6]")

if(ENABLE_ADVANCED)
    add_calculator(calculator_advanced CALCULATOR_ADVANCED)
    target_compile_definitions(calculator_tests PRIVATE CALCULATOR_ADVANCED)
    add_suite(calculator_tests advanced "([7-9]|10)")
endif()
