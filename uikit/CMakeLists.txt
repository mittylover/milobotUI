cmake_minimum_required(VERSION 3.16)
project(uikit LANGUAGES CXX)

add_library(uikit INTERFACE)
target_include_directories(uikit INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(uikit INTERFACE cxx_std_17)

option(UKIT_BUILD_TESTS "Build the uikit layout and adapter tests" ON)
if (UKIT_BUILD_TESTS)
    enable_testing()
    add_executable(uikit_test
        tests/uikit_test.cpp
        examples/cheat_menu.cpp
    )
    target_link_libraries(uikit_test PRIVATE uikit)
    # Optional: point this at a bbotui checkout to also validate the adapter.
    if (DEFINED UKIT_BBOTUI_INCLUDE)
        target_include_directories(uikit_test PRIVATE ${UKIT_BBOTUI_INCLUDE})
    endif()
    add_test(NAME uikit_test COMMAND uikit_test)
endif()