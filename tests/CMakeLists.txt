include(FetchContent)

if(EXISTS "${CMAKE_BINARY_DIR}/_deps/googletest-src/CMakeLists.txt")
    FetchContent_Declare(
        googletest
        SOURCE_DIR "${CMAKE_BINARY_DIR}/_deps/googletest-src"
    )
else()
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP ON
    )
endif()
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(TEST_SOURCES
    test_grafo.cpp
    test_dijkstra.cpp
    test_cola_prioridad.cpp
    test_incidente.cpp
    test_unidad.cpp
    test_estrategias.cpp
    test_threading.cpp
    test_observer.cpp
    test_estados.cpp
    test_productor_consumidor.cpp
    test_reubicacion.cpp
    test_prediccion_horaria.cpp
    test_vista.cpp
    test_escenario.cpp
)

add_executable(SIDEA_tests ${TEST_SOURCES})

target_link_libraries(SIDEA_tests
    PRIVATE
    GTest::gtest_main
    sidea_core
)

target_include_directories(SIDEA_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)

include(GoogleTest)
gtest_discover_tests(SIDEA_tests)

add_executable(SIDEA_gui_tests test_gui.cpp)
target_link_libraries(SIDEA_gui_tests PRIVATE GTest::gtest sidea_core)
add_test(NAME SIDEA_gui_tests COMMAND SIDEA_gui_tests)
set_tests_properties(SIDEA_gui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
