cmake_minimum_required(VERSION 3.16)

project(WidgetPractice VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Enable high DPI scaling
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DQT_ENABLE_HIGHDPI_SCALING")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -high-entropy-va")

# Find Qt
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Charts)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS 
    Widgets
    Core
    Gui
    Concurrent
    PrintSupport
    Charts
)

# Check if Charts module was found
if(NOT Qt${QT_VERSION_MAJOR}Charts_FOUND)
    message(WARNING "Qt Charts module not found. Chart functionality will be disabled.")
    add_definitions(-DNO_QTCHARTS)
endif()

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# Source files
set(SOURCES
    src/MainWindow.cpp
    src/OptimizedDrawingWidget.cpp
    src/PlatformAgnosticWidget.cpp
    src/CounterWidget.cpp
    src/RedCircleWidget.cpp
    src/EfficientWidget.cpp
    #src/CountryDialog.cpp
    main.cpp
)

# Header files (for MOC)
set(HEADERS
    include/MainWindow.h
    include/OptimizedDrawingWidget.h
    include/PlatformAgnosticWidget.h
    include/CounterWidget.h
    include/RedCircleWidget.h
    include/EfficientWidget.h
    #include/CountryDialog.h
)

# Resource files
set(RESOURCES
    resources/resources.qrc
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(WidgetPractice
        MANUAL_FINALIZATION
        ${SOURCES}
        ${HEADERS}
        ${RESOURCES}
    )
    
    # Modern Qt 6 features
    target_compile_definitions(WidgetPractice PRIVATE 
        QT_NO_CAST_FROM_ASCII
        QT_NO_CAST_TO_ASCII
    )
    
    # Set high DPI attributes
    set_target_properties(WidgetPractice PROPERTIES
        WIN32_EXECUTABLE TRUE
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER com.widgetpractice.app
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    )
    
else()
    add_executable(WidgetPractice
        ${SOURCES}
        ${HEADERS}
        ${RESOURCES}
    )
    
    # For Qt5, set high DPI scaling
    if(WIN32)
        target_compile_definitions(WidgetPractice PRIVATE 
            QT_AUTO_SCREEN_SCALE_FACTOR=1
        )
    endif()
endif()

# Link libraries
target_link_libraries(WidgetPractice PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Concurrent
    Qt${QT_VERSION_MAJOR}::PrintSupport
)

# Link Qt Charts if available
if(Qt${QT_VERSION_MAJOR}Charts_FOUND)
    target_link_libraries(WidgetPractice PRIVATE
        Qt${QT_VERSION_MAJOR}::Charts
    )
endif()

# Installation
install(TARGETS WidgetPractice
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(WidgetPractice)
endif()

# Add version info (Windows specific)
if(WIN32)
    set(VERSION_RESOURCE ${CMAKE_CURRENT_SOURCE_DIR}/version.rc)
    if(EXISTS ${VERSION_RESOURCE})
        target_sources(WidgetPractice PRIVATE ${VERSION_RESOURCE})
    endif()
endif()

# Generate compile_commands.json for clang-tidy
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)