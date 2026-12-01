####
# 'EmgTest' Project: throwaway deployment for Svc::Emg integration testing
####
cmake_policy(SET CMP0048 NEW)
cmake_minimum_required(VERSION 3.26)
project(EmgTest VERSION 1.0.0 LANGUAGES C CXX)

set(FPRIME_INCLUDE_FRAMEWORK_CODE OFF)
find_package(FPrime REQUIRED PATHS "${CMAKE_CURRENT_LIST_DIR}/../fprime")

fprime_add_validation_flags()
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../fprime" "F-Prime")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/EmgTest/")
