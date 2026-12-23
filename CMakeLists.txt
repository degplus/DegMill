# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

cmake_minimum_required(VERSION 3.16)

project(DegMill
    VERSION 1.0.1
    DESCRIPTION "Lightweight 2.5D/3D Artistic CAD/CAM software"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -O2)
elseif(MSVC)
    add_compile_options(/utf-8 /bigobj)
    add_compile_definitions(NOMINMAX _USE_MATH_DEFINES)
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGLWidgets Test PrintSupport)
find_package(Qt6 COMPONENTS Svg QUIET)
find_package(Qt6 COMPONENTS LinguistTools QUIET)
find_program(DEGMILL_LRELEASE_BIN
    NAMES lrelease lrelease-qt6 lrelease6
    HINTS /usr/lib/qt6/bin /usr/lib/x86_64-linux-gnu/qt6/bin /usr/lib/aarch64-linux-gnu/qt6/bin
)
find_program(DEGMILL_LUPDATE_BIN
    NAMES lupdate lupdate-qt6 lupdate6
    HINTS /usr/lib/qt6/bin /usr/lib/x86_64-linux-gnu/qt6/bin /usr/lib/aarch64-linux-gnu/qt6/bin
)
find_package(OpenMP)
find_package(SQLite3 REQUIRED)
if(TARGET SQLite3::SQLite3)
    set(DEGMILL_SQLITE_TARGET SQLite3::SQLite3)
else()
    set(DEGMILL_SQLITE_TARGET SQLite::SQLite3)
endif()
find_package(Freetype REQUIRED)
find_package(Boost CONFIG QUIET)
if(NOT TARGET Boost::headers)
    find_package(boost_polygon CONFIG QUIET)
endif()
set(DEGMILL_BOOST_LIBS)
set(DEGMILL_BOOST_INCLUDES)
if(TARGET Boost::headers)
    set(DEGMILL_BOOST_LIBS Boost::headers)
elseif(TARGET Boost::polygon)
    set(DEGMILL_BOOST_LIBS Boost::polygon)
elseif(Boost_INCLUDE_DIRS)
    set(DEGMILL_BOOST_INCLUDES ${Boost_INCLUDE_DIRS})
endif()
set(DEGMILL_OCCT_LIBRARIES)
find_package(OpenCASCADE CONFIG QUIET)
if(OpenCASCADE_FOUND)
    message(STATUS "OpenCASCADE (OCCT) found via CMake. Enabling industrial CAD importer (IGES/STEP).")
    if(NOT OpenCASCADE_INCLUDE_DIRS AND OpenCASCADE_INCLUDE_DIR)
        set(OpenCASCADE_INCLUDE_DIRS ${OpenCASCADE_INCLUDE_DIR})
    endif()
    if(NOT OpenCASCADE_INCLUDE_DIRS AND TARGET TKernel)
        get_target_property(OpenCASCADE_INCLUDE_DIRS TKernel INTERFACE_INCLUDE_DIRECTORIES)
    endif()
    if(TARGET TKDESTEP)
        set(_occt_data_exchange_libs TKXSBase TKDE TKDESTEP TKDEIGES TKDESTL)
    else()
        set(_occt_data_exchange_libs TKXSBase TKSTEP TKIGES TKSTL)
    endif()
    foreach(_occt_lib IN ITEMS TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKGeomAlgo TKTopAlgo TKMesh ${_occt_data_exchange_libs})
        if(TARGET ${_occt_lib})
            list(APPEND DEGMILL_OCCT_LIBRARIES ${_occt_lib})
        endif()
    endforeach()
    if(NOT DEGMILL_OCCT_LIBRARIES)
        message(FATAL_ERROR "OpenCASCADEConfig.cmake was found, but expected imported OCCT targets (TKernel, TKDESTEP/TKSTEP) are missing.")
    endif()
    add_compile_definitions(DEGMILL_HAS_OPENCASCADE)
elseif(EXISTS "/usr/include/opencascade")
    set(OpenCASCADE_FOUND TRUE)
    set(OpenCASCADE_INCLUDE_DIRS "/usr/include/opencascade")
    # Multi-distro detection: OCCT 7.8+ uses TKDE/TKDESTEP prefix; OCCT <= 7.7 uses TKSTEP/TKIGES
    find_library(OCCT_TKDESTEP NAMES TKDESTEP PATHS /usr/lib /usr/lib/x86_64-linux-gnu /usr/local/lib /usr/lib/aarch64-linux-gnu)
    if(OCCT_TKDESTEP)
        set(OCCT_DATA_EXCHANGE_LIBS TKXSBase TKDE TKDESTEP TKDEIGES TKDESTL)
        message(STATUS "OpenCASCADE: detected OCCT 7.8+ modern DataExchange libraries (TKDE*).")
    else()
        set(OCCT_DATA_EXCHANGE_LIBS TKXSBase TKSTEP TKIGES TKSTL)
        message(STATUS "OpenCASCADE: detected OCCT 7.6/7.7 classic DataExchange libraries (TKSTEP/TKIGES).")
    endif()
    set(DEGMILL_OCCT_LIBRARIES TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep TKGeomAlgo TKTopAlgo TKMesh ${OCCT_DATA_EXCHANGE_LIBS})
    add_compile_definitions(DEGMILL_HAS_OPENCASCADE)
    message(STATUS "OpenCASCADE (OCCT) found at /usr/include/opencascade. Enabling industrial CAD importer (IGES/STEP).")
endif()

# ---------------------------------------------------------------------------
# Third-party dependencies (miniz, clipper2)
# ---------------------------------------------------------------------------
add_subdirectory(third_party)

# ---------------------------------------------------------------------------
# Core / Domain Subsystems
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/core/Types.hpp
    src/core/Vector2D.hpp
    src/core/Polyline.hpp
    src/core/AppSettings.hpp
    src/core/AppSettings.cpp
    src/core/BrandInfo.hpp
    src/core/SupportLinks.hpp
    src/core/StartupFileHelper.hpp
    src/core/ProjectDocument.hpp
    src/core/ProjectDocument.cpp
    src/core/DegPackage.hpp
    src/core/AssetLibrary.hpp
    src/core/AssetLibrary.cpp
)

set(GEOMETRY_SOURCES
    src/geometry/GeometryTypes.hpp
    src/geometry/BezierCurve.hpp
    src/geometry/BezierCurve.cpp
    src/geometry/BezierOffsetEngine.hpp
    src/geometry/BezierOffsetEngine.cpp
    src/geometry/ClipperEngine.hpp
    src/geometry/ClipperEngine.cpp
    src/geometry/NodeEditor.hpp
    src/geometry/NodeEditor.cpp
    src/geometry/TransformEngine.hpp
    src/geometry/TransformEngine.cpp
    src/geometry/VectorDoctor.hpp
    src/geometry/VectorDoctor.cpp
    src/geometry/NestingEngine.hpp
    src/geometry/NestingEngine.cpp
    src/geometry/FontEngine.hpp
    src/geometry/FontEngine.cpp
    src/geometry/SingleLineFont.hpp
    src/geometry/SingleLineFont.cpp
    src/geometry/BitmapTracer.hpp
    src/geometry/BitmapTracer.cpp
    src/geometry/HalftoneEngine.hpp
    src/geometry/HalftoneEngine.cpp
    src/geometry/CadFileIO.hpp
    src/geometry/CadFileIO.cpp
    src/geometry/SplineEngine.hpp
    src/geometry/SplineEngine.cpp
    src/geometry/ArcFitter.hpp
    src/geometry/ArcFitter.cpp
    src/geometry/TrimEngine.hpp
    src/geometry/TrimEngine.cpp
    src/geometry/BiarcConverter.hpp
    src/geometry/BiarcConverter.cpp
    src/geometry/ArcOffsetEngine.hpp
    src/geometry/ArcOffsetEngine.cpp
    src/geometry/BridgeEngine.hpp
    src/geometry/BridgeEngine.cpp
)

set(RELIEF_SOURCES
    src/relief/ReliefTypes.hpp
    src/relief/ReliefCurveUtils.hpp
    src/relief/HeightfieldMatrix.hpp
    src/relief/HeightfieldMatrix.cpp
    src/relief/ReliefLayer.hpp
    src/relief/ReliefLayer.cpp
    src/relief/ReliefStack.hpp
    src/relief/ReliefStack.cpp
    src/relief/ReliefCompositor.hpp
    src/relief/ReliefCompositor.cpp
    src/relief/ImageReliefConverter.hpp
    src/relief/ImageReliefConverter.cpp
    src/relief/ReliefFilters.hpp
    src/relief/ReliefFilters.cpp
    src/relief/ReliefPreviewSession.hpp
    src/relief/ReliefPreviewSession.cpp
    src/relief/ShapeEditor.hpp
    src/relief/ShapeEditor.cpp
    src/relief/ExtrudeEngine.hpp
    src/relief/ExtrudeEngine.cpp
    src/relief/TwoRailSweep.hpp
    src/relief/TwoRailSweep.cpp
    src/relief/SpinTurnEngine.hpp
    src/relief/SpinTurnEngine.cpp
    src/relief/WeaveEngine.hpp
    src/relief/WeaveEngine.cpp
    src/relief/TextureGenerator.hpp
    src/relief/TextureGenerator.cpp
    src/relief/SculptEngine.hpp
    src/relief/SculptEngine.cpp
    src/relief/ReliefSlicer.hpp
    src/relief/ReliefSlicer.cpp
    src/relief/MeshProjector.hpp
    src/relief/MeshProjector.cpp
    src/relief/StlFileIO.hpp
    src/relief/StlFileIO.cpp
    src/relief/RasterMask.hpp
    src/relief/RasterMask.cpp
    src/relief/IgesReader.hpp
    src/relief/IgesReader.cpp
    src/relief/OcctCadReader.hpp
    src/relief/OcctCadReader.cpp
)

set(CAM_SOURCES
    src/cam/Toolpath.hpp
    src/cam/CamEngine.hpp
    src/cam/CamEngine.cpp
    src/cam/ToolpathArcFitter.hpp
    src/cam/ToolpathArcFitter.cpp
    src/cam/SimulationBlock.hpp
    src/cam/SimulationBlock.cpp
    src/cam/SimulationPlayer.hpp
    src/cam/SimulationPlayer.cpp
    src/cam/ToolpathMetrics.hpp
    src/cam/ToolpathMetrics.cpp
)

set(DB_SOURCES
    src/db/ToolDatabase.hpp
    src/db/ToolDatabase.cpp
)

set(POSTP_SOURCES
    src/postp/PostProcessor.hpp
    src/postp/PostProcessor.cpp
)

set(IO_SOURCES
    src/io/LegacyArtReader.hpp
    src/io/LegacyArtReader.cpp
)

set(UI_SOURCES
    src/ui/SplashScreen.hpp
    src/ui/SplashScreen.cpp
    src/ui/MainWindow.hpp
    src/ui/MainWindow.cpp
    src/ui/MainWindowMenus.cpp
    src/ui/controllers/FileProjectController.hpp
    src/ui/controllers/FileProjectController.cpp
    src/ui/controllers/CamUiController.hpp
    src/ui/controllers/CamUiController.cpp
    src/ui/controllers/ReliefUiController.hpp
    src/ui/controllers/ReliefUiController.cpp
    src/ui/controllers/BitmapUiController.hpp
    src/ui/controllers/BitmapUiController.cpp
    src/ui/Viewport2D.hpp
    src/ui/Viewport2D.cpp
    src/ui/Viewport3D.hpp
    src/ui/Viewport3D.cpp
    src/ui/ViewCubeWidget.hpp
    src/ui/ViewCubeWidget.cpp
    src/ui/RulerWidget.hpp
    src/ui/RulerWidget.cpp
    src/ui/CanvasContainer.hpp
    src/ui/CanvasContainer.cpp
    src/ui/AssistantDock.hpp
    src/ui/AssistantDock.cpp
    src/ui/ColorPaletteBar.hpp
    src/ui/ColorPaletteBar.cpp
    src/ui/VectorLayersDock.hpp
    src/ui/VectorLayersDock.cpp
    src/ui/ReliefLayersDock.hpp
    src/ui/ReliefLayersDock.cpp
    src/ui/BitmapImportDialog.hpp
    src/ui/BitmapImportDialog.cpp
    src/ui/BitmapLayersDock.hpp
    src/ui/BitmapLayersDock.cpp
    src/ui/WelcomeDialog.hpp
    src/ui/WelcomeDialog.cpp
    src/ui/AboutDialog.hpp
    src/ui/AboutDialog.cpp
    src/ui/LegacyArtImportDialog.hpp
    src/ui/LegacyArtImportDialog.cpp
    src/ui/StartView.hpp
    src/ui/StartView.cpp
    src/ui/ModelSetupDialog.hpp
    src/ui/ModelSetupDialog.cpp
    src/ui/MaterialSetupDialog.hpp
    src/ui/MaterialSetupDialog.cpp
    src/ui/Paste3DModelDialog.hpp
    src/ui/Paste3DModelDialog.cpp
    src/ui/ModelSizeDialog.hpp
    src/ui/ModelSizeDialog.cpp
    src/ui/ModelPositionDialog.hpp
    src/ui/ModelPositionDialog.cpp
    src/ui/FitModelDialog.hpp
    src/ui/FitModelDialog.cpp
    src/ui/ModelAddBorderDialog.hpp
    src/ui/ModelAddBorderDialog.cpp
    src/ui/PreferencesDialog.hpp
    src/ui/PreferencesDialog.cpp
    src/ui/UnitSpinHelper.hpp
    src/ui/UiTranslationHelpers.hpp
    src/ui/ToolSettingsDock.hpp
    src/ui/ToolSettingsDock.cpp
    src/ui/ResponsiveToolGrid.hpp
    src/ui/ResponsiveToolGrid.cpp
    src/ui/ThemeIcon.hpp
    src/ui/ThemeIcon.cpp
    src/ui/DockTitleBarWidget.hpp
    src/ui/DockTitleBarWidget.cpp
    src/ui/ToolDatabaseDialog.hpp
    src/ui/ToolDatabaseDialog.cpp
    src/ui/ToolEditorDialog.hpp
    src/ui/ToolEditorDialog.cpp
    src/ui/FormToolDialog.hpp
    src/ui/FormToolDialog.cpp
    src/ui/ToolpathDock.hpp
    src/ui/ToolpathDock.cpp
    src/ui/ToolpathSettingsDock.hpp
    src/ui/ToolpathSettingsDock.cpp
    src/ui/SaveToolpathsDialog.hpp
    src/ui/SaveToolpathsDialog.cpp
    src/ui/ToolpathSummaryDialog.hpp
    src/ui/ToolpathSummaryDialog.cpp
    src/ui/LegacyToolpathInfoDialog.hpp
    src/ui/LegacyToolpathInfoDialog.cpp
    src/ui/SimulationDialog.hpp
    src/ui/SimulationDialog.cpp
    src/ui/SimulationSelectDialog.hpp
    src/ui/SimulationSelectDialog.cpp
    src/ui/SimulationControlWidget.hpp
    src/ui/SimulationControlWidget.cpp
    src/ui/SheetPrintEngine.hpp
    src/ui/SheetPrintEngine.cpp
    src/ui/PrintOptionsDialog.hpp
    src/ui/PrintOptionsDialog.cpp
    src/ui/VectorImportDialog.hpp
    src/ui/VectorImportDialog.cpp
    src/ui/VectorLibraryDialog.hpp
    src/ui/VectorLibraryDialog.cpp
    src/ui/ReliefLibraryDialog.hpp
    src/ui/ReliefLibraryDialog.cpp
    resources/resources.qrc
)

# ---------------------------------------------------------------------------
# Qt Linguist Translations (en_US, pt_BR, es_ES)
# ---------------------------------------------------------------------------
set(DEGMILL_TRANSLATION_LANGS en_US pt_BR es_ES)
set(DEGMILL_TS_FILES)
set(DEGMILL_QM_FILES)
foreach(_lang IN LISTS DEGMILL_TRANSLATION_LANGS)
    set(_ts "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/degmill_${_lang}.ts")
    set(_qm "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/degmill_${_lang}.qm")
    list(APPEND DEGMILL_TS_FILES "${_ts}")
    list(APPEND DEGMILL_QM_FILES "${_qm}")
endforeach()

if(TARGET Qt6::lrelease)
    set(_lrelease_cmd $<TARGET_FILE:Qt6::lrelease>)
elseif(DEGMILL_LRELEASE_BIN)
    set(_lrelease_cmd "${DEGMILL_LRELEASE_BIN}")
else()
    set(_lrelease_cmd "")
endif()

if(_lrelease_cmd)
    set(_qm_outputs)
    foreach(_lang IN LISTS DEGMILL_TRANSLATION_LANGS)
        set(_ts "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/degmill_${_lang}.ts")
        set(_qm "${CMAKE_CURRENT_SOURCE_DIR}/resources/translations/degmill_${_lang}.qm")
        add_custom_command(
            OUTPUT "${_qm}"
            COMMAND "${_lrelease_cmd}" "${_ts}" -qm "${_qm}"
            DEPENDS "${_ts}"
            COMMENT "Compiling Qt translation: degmill_${_lang}.qm"
            VERBATIM
        )
        list(APPEND _qm_outputs "${_qm}")
    endforeach()
    add_custom_target(degmill_translations DEPENDS ${_qm_outputs})
else()
    message(STATUS "Qt Linguist lrelease not found; using precompiled .qm files in resources/translations/.")
    add_custom_target(degmill_translations)
endif()

if(TARGET Qt6::lupdate)
    set(_lupdate_cmd $<TARGET_FILE:Qt6::lupdate>)
elseif(DEGMILL_LUPDATE_BIN)
    set(_lupdate_cmd "${DEGMILL_LUPDATE_BIN}")
else()
    set(_lupdate_cmd "")
endif()

if(_lupdate_cmd)
    add_custom_target(degmill_update_ts
        COMMAND "${_lupdate_cmd}" -no-obsolete "${CMAKE_CURRENT_SOURCE_DIR}/src" -ts ${DEGMILL_TS_FILES}
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Updating Qt translation source (.ts) files from src/"
        VERBATIM
    )
endif()

# ---------------------------------------------------------------------------
# Shared Core/Domain Static Library (compiled once for degmill & test_geometry)
# ---------------------------------------------------------------------------
add_library(degmill_core STATIC
    ${CORE_SOURCES}
    ${GEOMETRY_SOURCES}
    ${RELIEF_SOURCES}
    ${CAM_SOURCES}
    ${DB_SOURCES}
    ${POSTP_SOURCES}
    ${IO_SOURCES}
)

target_include_directories(degmill_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party
    ${FREETYPE_INCLUDE_DIRS}
    ${OpenCASCADE_INCLUDE_DIRS}
    ${DEGMILL_BOOST_INCLUDES}
)

target_link_libraries(degmill_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::PrintSupport
    ${DEGMILL_SQLITE_TARGET}
    ${FREETYPE_LIBRARIES}
    ${DEGMILL_BOOST_LIBS}
    clipper2
    miniz
)

if(TARGET Qt6::Svg)
    target_link_libraries(degmill_core PUBLIC Qt6::Svg)
endif()

if(OpenCASCADE_FOUND)
    target_link_libraries(degmill_core PUBLIC ${DEGMILL_OCCT_LIBRARIES})
endif()

if(OpenMP_CXX_FOUND)
    target_link_libraries(degmill_core PUBLIC OpenMP::OpenMP_CXX)
endif()

# ---------------------------------------------------------------------------
# Main Application Executable
# ---------------------------------------------------------------------------
set(DEGMILL_APP_EXTRA_SOURCES)
set(DEGMILL_TEST_EXTRA_SOURCES)
if(WIN32)
    list(APPEND DEGMILL_APP_EXTRA_SOURCES
        resources/branding/degmill.rc
        resources/branding/degmill.manifest
    )
    list(APPEND DEGMILL_TEST_EXTRA_SOURCES
        resources/branding/degmill.manifest
    )
elseif(APPLE)
    set(DEGMILL_MACOS_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/branding/degmill.icns")
    set_source_files_properties("${DEGMILL_MACOS_ICON}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    list(APPEND DEGMILL_APP_EXTRA_SOURCES "${DEGMILL_MACOS_ICON}")
endif()

add_executable(degmill
    src/main.cpp
    ${UI_SOURCES}
    ${DEGMILL_APP_EXTRA_SOURCES}
)
add_dependencies(degmill degmill_translations)

if(WIN32)
    set_target_properties(degmill PROPERTIES
        OUTPUT_NAME "DegMill"
        WIN32_EXECUTABLE TRUE
    )
elseif(APPLE)
    set_target_properties(degmill PROPERTIES
        OUTPUT_NAME "DegMill"
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "DegMill"
        MACOSX_BUNDLE_ICON_FILE "degmill.icns"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.degmill.app"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/docs/packaging/Info.plist.in"
        INSTALL_RPATH "@executable_path/../Frameworks"
    )
else()
    set_target_properties(degmill PROPERTIES
        OUTPUT_NAME "degmill"
        BUILD_RPATH_USE_ORIGIN TRUE
        INSTALL_RPATH "$ORIGIN/lib"
    )
endif()

target_link_libraries(degmill PRIVATE degmill_core)
qt_add_resources(degmill "degmill_legal_resources"
    PREFIX "/legal"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
)


find_package(Qt6 REQUIRED COMPONENTS Test)
add_executable(test_geometry tests/unit/test_geometry.cpp src/ui/SplashScreen.cpp src/ui/StartView.cpp src/ui/ResponsiveToolGrid.cpp src/ui/ThemeIcon.cpp src/ui/AssistantDock.cpp src/ui/VectorLayersDock.cpp src/ui/ReliefLayersDock.cpp src/ui/BitmapImportDialog.cpp src/ui/BitmapLayersDock.cpp src/ui/Viewport2D.cpp src/ui/RulerWidget.cpp src/ui/CanvasContainer.cpp src/ui/Viewport3D.cpp src/ui/ViewCubeWidget.cpp src/ui/MaterialSetupDialog.cpp src/ui/ModelSetupDialog.cpp src/ui/ModelSizeDialog.cpp src/ui/ModelPositionDialog.cpp src/ui/LegacyArtImportDialog.cpp src/ui/AboutDialog.cpp src/ui/PreferencesDialog.cpp src/ui/ToolSettingsDock.cpp src/ui/Paste3DModelDialog.cpp src/ui/ToolpathDock.cpp src/ui/ToolDatabaseDialog.cpp src/ui/ToolEditorDialog.cpp src/ui/FormToolDialog.cpp src/ui/ToolpathSettingsDock.cpp src/ui/SaveToolpathsDialog.cpp src/ui/ToolpathSummaryDialog.cpp src/ui/LegacyToolpathInfoDialog.cpp src/ui/DockTitleBarWidget.cpp src/ui/SimulationDialog.cpp src/ui/SimulationSelectDialog.cpp src/ui/SimulationControlWidget.cpp src/ui/SheetPrintEngine.cpp src/ui/PrintOptionsDialog.cpp src/ui/VectorImportDialog.cpp src/ui/VectorLibraryDialog.cpp src/ui/ReliefLibraryDialog.cpp resources/resources.qrc ${DEGMILL_TEST_EXTRA_SOURCES})
add_dependencies(test_geometry degmill_translations)
target_include_directories(test_geometry PRIVATE tests/unit)
target_link_libraries(test_geometry PRIVATE degmill_core Qt6::Test)
qt_add_resources(test_geometry "test_geometry_legal_resources"
    PREFIX "/legal"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
)

enable_testing()
add_test(NAME GeometryUnitTest COMMAND test_geometry WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME E2E_All_Tiers COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/e2e/run_e2e_tests.sh --tier all WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# ---------------------------------------------------------------------------
# Cross-Platform Dynamic Packaging Install Rules
# ---------------------------------------------------------------------------
install(TARGETS degmill
    RUNTIME DESTINATION .
    BUNDLE DESTINATION .
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/postp"
    DESTINATION .
    FILES_MATCHING PATTERN "*.degpost"
)
install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/packaging/CNC_SAFETY.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/packaging/THIRD_PARTY_LICENSES.txt"
    DESTINATION .
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/docs/packaging/licenses"
    DESTINATION .
)

