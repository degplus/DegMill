# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

cmake_minimum_required(VERSION 3.16)

find_package(Qt6 REQUIRED COMPONENTS Core Test)
find_package(ZLIB REQUIRED)
find_package(Freetype REQUIRED)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/unit/test_core.cpp")
    add_executable(test_core
        unit/test_core.cpp
    )

    target_include_directories(test_core PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../third_party
    )

    target_link_libraries(test_core PRIVATE
        degcore
        Qt6::Core
        Qt6::Test
    )

    add_test(NAME CoreUnitTest COMMAND test_core)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/unit/test_geometry.cpp")
    add_executable(test_geometry
        unit/test_geometry.cpp
    )

    target_include_directories(test_geometry PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../third_party
    )

    target_link_libraries(test_geometry PRIVATE
        deggeometry
        degcore
        clipper2
        Freetype::Freetype
        Qt6::Core
        Qt6::Test
    )

    add_test(NAME GeometryUnitTest COMMAND test_geometry)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/unit/test_adversarial_m1.cpp")
    add_executable(test_adversarial_m1
        unit/test_adversarial_m1.cpp
    )

    target_include_directories(test_adversarial_m1 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../third_party
    )

    target_link_libraries(test_adversarial_m1 PRIVATE
        degcore
        Qt6::Core
        Qt6::Test
    )

    add_test(NAME AdversarialM1UnitTest COMMAND test_adversarial_m1)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/unit/test_relief.cpp")
    add_executable(test_relief
        unit/test_relief.cpp
    )

    target_include_directories(test_relief PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../third_party
    )

    target_link_libraries(test_relief PRIVATE
        degrelief
        deggeometry
        degcore
        clipper2
        miniz
        ZLIB::ZLIB
        Qt6::Core
        Qt6::Test
        ${OPENMP_FLAGS}
    )

    add_test(NAME ReliefUnitTest COMMAND test_relief)
endif()

# E2E 4-Tier Test Suites
add_test(NAME E2E_Tier1_Features COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/e2e/run_e2e_tests.sh --tier 1)
add_test(NAME E2E_Tier2_Boundaries COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/e2e/run_e2e_tests.sh --tier 2)
add_test(NAME E2E_Tier3_Pipelines COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/e2e/run_e2e_tests.sh --tier 3)
add_test(NAME E2E_Tier4_RealWorld COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/e2e/run_e2e_tests.sh --tier 4)
add_test(NAME E2E_All_Tiers COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/e2e/run_e2e_tests.sh --tier all)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/unit/test_adversarial_m3_2.cpp")
    add_executable(test_adversarial_m3_2
        unit/test_adversarial_m3_2.cpp
    )

    target_include_directories(test_adversarial_m3_2 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../third_party
    )

    target_link_libraries(test_adversarial_m3_2 PRIVATE
        degrelief
        deggeometry
        degcore
        clipper2
        miniz
        ZLIB::ZLIB
        Qt6::Core
        Qt6::Test
        ${OPENMP_FLAGS}
    )

    add_test(NAME AdversarialM3_2UnitTest COMMAND test_adversarial_m3_2)
endif()
