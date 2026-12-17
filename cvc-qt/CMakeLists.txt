cmake_minimum_required(VERSION 3.16)

project(ADAS_Digital_Cockpit VERSION 0.1 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2)
include(GNUInstallDirs)

qt_standard_project_setup(REQUIRES 6.8)


qt_add_executable(appADAS_Digital_Cockpit
    main.cpp

    backend/VehicleDataModel.h
    backend/VehicleDataModel.cpp
    backend/PhysicalController.h

    backend/generated/CVC_NODE.c
    backend/generated/CVC_NODE.h
    backend/generated/CVC_NODE_private.h
    backend/generated/CVC_NODE_types.h

    backend/generated/rtwtypes.h
    backend/generated/rt_nonfinite.c
    backend/generated/rt_nonfinite.h
)


target_include_directories(appADAS_Digital_Cockpit
    PRIVATE backend/generated
)


qt_add_qml_module(appADAS_Digital_Cockpit
    URI ADAS_Digital_Cockpit

    QML_FILES
        components/CanMonitor.qml
        Main.qml
        components/SpeedGauge.qml
        components/TargetSpeed.qml
        components/ADASScene.qml

    RESOURCES
        assets/ferrari_rear.png
        assets/road_background.png
)


# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appADAS_Digital_Cockpit PROPERTIES
    #    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appADAS_Digital_Cockpit
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appADAS_Digital_Cockpit
    PRIVATE Qt6::Quick Qt6::QuickControls2
)

install(TARGETS appADAS_Digital_Cockpit
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

