cmake_minimum_required(VERSION 3.22)
project(HickorySimpleLinux VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets WebEngineWidgets)
find_package(KF6CoreAddons REQUIRED)
find_package(KF6XmlGui REQUIRED)

set(HICKORY_SIMPLE_HOST "" CACHE FILEPATH "Built Hickory simple workspace host")
set(HICKORY_SIMPLE_WEB "" CACHE PATH "Compiled Simple Browser assets")
set(HICKORY_SIMPLE_KATEX "" CACHE PATH "Local KaTeX distribution for the native editor")
if(NOT EXISTS "${HICKORY_SIMPLE_HOST}" OR NOT EXISTS "${HICKORY_SIMPLE_WEB}/simple.html")
    message(FATAL_ERROR "Workspace host or editor assets missing. Run just simple-build linux.")
endif()

file(RELATIVE_PATH host_path "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_LIBEXECDIR}/hickory-simple-host")
file(RELATIVE_PATH web_path "${CMAKE_INSTALL_FULL_BINDIR}"
    "${CMAKE_INSTALL_FULL_DATADIR}/hickory-simple")

add_executable(hickory-simple main.cpp)
target_compile_features(hickory-simple PRIVATE cxx_std_17)
target_compile_definitions(hickory-simple PRIVATE
    HICKORY_HOST_PATH="${host_path}"
    HICKORY_WEB_PATH="${web_path}"
    HICKORY_VERSION="${PROJECT_VERSION}")
target_link_libraries(hickory-simple PRIVATE
    Qt6::Widgets Qt6::WebEngineWidgets KF6::CoreAddons KF6::XmlGui)
if(HICK_EDITOR_LIBRARY)
    find_package(Qt6 6.8 REQUIRED COMPONENTS WebChannel)
    set(HICK_EDITOR_QT_MARKDOWN ON)
    set(HICK_EDITOR_QT_ROOMS ON)
    if(HICKORY_SIMPLE_KATEX)
        set(HICK_EDITOR_QT_KATEX ON)
        install(FILES "${HICKORY_SIMPLE_KATEX}/katex.min.js" "${HICKORY_SIMPLE_KATEX}/katex.min.css"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/hickory-simple/katex")
        install(DIRECTORY "${HICKORY_SIMPLE_KATEX}/fonts"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/hickory-simple/katex")
    endif()
    add_subdirectory("../../crates/hick-editor/examples/qt" "${CMAKE_CURRENT_BINARY_DIR}/rust-editor")
    set_target_properties(hickory-simple PROPERTIES AUTOMOC ON)
    target_compile_definitions(hickory-simple PRIVATE HICKORY_QT_SOURCE_EDITOR)
    target_link_libraries(hickory-simple PRIVATE hick-editor-qt Qt6::WebChannel)
    file(RELATIVE_PATH rust_path "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
    set_target_properties(hickory-simple PROPERTIES INSTALL_RPATH "$ORIGIN/${rust_path}")
    install(FILES "${HICK_EDITOR_LIBRARY}" DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()
install(TARGETS hickory-simple RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(PROGRAMS "${HICKORY_SIMPLE_HOST}" DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}"
    RENAME hickory-simple-host)
install(DIRECTORY "${HICKORY_SIMPLE_WEB}/" DESTINATION "${CMAKE_INSTALL_DATADIR}/hickory-simple")
install(FILES com.hickorydocs.Simple.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
