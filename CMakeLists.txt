cmake_minimum_required(VERSION 3.26)

project(
        SafeSinus
        VERSION 0.1.0
        LANGUAGES C
)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(
        safesin
        STATIC
        src/protected_double.c
        src/polynomial.c
        src/safe_sin.c
        src/fault_injection.c
)
target_include_directories(
        safesin
        PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
add_library(
        campaign_common
        STATIC
        experiments/campaign_common.c
)

target_include_directories(
        campaign_common
        PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/experiments"
)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(
            safesin
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
            -ffp-contract=off
    )
endif()
add_executable(
    safe_sin_demo
    src/safe_sin_demo.c
)

target_link_libraries(
    safe_sin_demo
    PRIVATE
    safesin
)

if(NOT MSVC)
    target_link_libraries(
            safesin
            PUBLIC
            m
    )
endif()
add_executable(
        fault_campaign
        experiments/fault_campaign.c
)
target_link_libraries(
        fault_campaign
        PRIVATE
        campaign_common
)
add_executable(
        double_fault_campaign
        experiments/double_fault_campaign.c
)

target_link_libraries(
        campaign_common
        PUBLIC
        safesin
)
target_link_libraries(
        double_fault_campaign
        PRIVATE
        campaign_common
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(
            fault_campaign
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
            -ffp-contract=off
    )
endif()
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(
            campaign_common
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
    )

    target_compile_options(
            fault_campaign
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
    )

    target_compile_options(
            double_fault_campaign
            PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
    )
endif()
include(CTest)

if(BUILD_TESTING)
    add_executable(
            test_protected_double
            tests/test_protected_double.c
    )

    target_link_libraries(
            test_protected_double
            PRIVATE
            safesin
    )

    add_test(
            NAME protected_double_test
            COMMAND test_protected_double
    )

    add_executable(
            test_polynomial
            tests/test_polynomial.c
    )

    target_link_libraries(
            test_polynomial
            PRIVATE
            safesin
    )

    add_test(
            NAME polynomial_test
            COMMAND test_polynomial
    )

    add_executable(
            test_safe_sin
            tests/test_safe_sin.c
    )

    target_link_libraries(
            test_safe_sin
            PRIVATE
            safesin
    )

    add_test(
            NAME safe_sin_test
            COMMAND test_safe_sin
    )
    target_include_directories(
            safesin
            PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    add_executable(
            test_fault_injection
            tests/test_fault_injection.c
    )

    target_link_libraries(
            test_fault_injection
            PRIVATE
            safesin
    )

    add_test(
            NAME fault_injection_test
            COMMAND test_fault_injection
    )
endif()