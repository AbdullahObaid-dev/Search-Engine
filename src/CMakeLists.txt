cmake_minimum_required(VERSION 3.16)
project(SemProject VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

set(PROJECT_SOURCES
    main.cpp
    mainwindow.cpp
    mainwindow.h
    Document.h
    InvertedIndex.h
    Parsing.h
    Posting.h
    pugiconfig.hpp
    pugixml.hpp
    QueryHandler.h
    robin_hood.h
    SearchEngine.h
    Token.h
    Document.cpp
    InvertedIndex.cpp
    Parsing.cpp
    Posting.cpp
    QueryHandler.cpp
    SearchEngine.cpp
    Token.cpp
    pugixml.cpp
    PublicInterface.cpp
    PublicInterface.h
    PreviewTextEdit.h
)

find_package(PkgConfig REQUIRED)
pkg_check_modules(Poppler REQUIRED IMPORTED_TARGET poppler-cpp)
pkg_check_modules(LibZip REQUIRED IMPORTED_TARGET libzip)

find_package(OpenMP QUIET)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(SemProject
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
else()
    add_executable(SemProject ${PROJECT_SOURCES})
endif()

target_link_libraries(SemProject PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    PkgConfig::Poppler
    PkgConfig::LibZip
)
target_include_directories(SemProject PRIVATE
    /opt/homebrew/opt/poppler/include
)

if(OpenMP_CXX_FOUND)
    target_link_libraries(SemProject PRIVATE OpenMP::OpenMP_CXX)
endif()

if(${QT_VERSION} VERSION_LESS 6.1.0)
    set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.SemProject)
endif()
set_target_properties(SemProject PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS SemProject
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(SemProject)
endif()
