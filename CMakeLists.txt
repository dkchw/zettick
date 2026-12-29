cmake_minimum_required(VERSION 3.24)
project(zettick VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Concurrent Core Gui Qml Quick QuickControls2 DBus Widgets)
find_package(KF6Config REQUIRED)
find_package(KF6ColorScheme REQUIRED)
find_package(KF6StatusNotifierItem REQUIRED)
find_package(KF6WindowSystem REQUIRED)
find_path(CMARK_INCLUDE_DIR cmark-gfm.h REQUIRED)
find_library(CMARK_LIBRARY cmark-gfm REQUIRED)
find_library(CMARK_EXTENSIONS_LIBRARY cmark-gfm-extensions REQUIRED)

find_program(QPDF_EXECUTABLE NAMES qpdf REQUIRED)

add_library(zettick-core STATIC
    src/markdown/MarkdownDocument.cpp
    src/pdf/PdfTools.cpp
    src/storage/Note.cpp
    src/storage/NoteRepository.cpp
)
target_compile_definitions(zettick-core PUBLIC ZETTICK_VERSION="${PROJECT_VERSION}" PRIVATE ZETTICK_QPDF="${QPDF_EXECUTABLE}")
target_include_directories(zettick-core PUBLIC src PRIVATE ${CMARK_INCLUDE_DIR})
target_link_libraries(zettick-core PUBLIC Qt6::Core PRIVATE Qt6::Quick Qt6::Concurrent ${CMARK_EXTENSIONS_LIBRARY} ${CMARK_LIBRARY})

qt_add_executable(zettick
    src/main.cpp src/app/AppSettings.cpp
    src/app/ApplicationLifecycle.cpp src/app/InstanceController.cpp src/app/TrayController.cpp
)
qt_add_resources(zettick "qml" PREFIX "/" FILES
    qml/NoteWindow.qml qml/NoteToolbar.qml qml/NoteStatusBar.qml qml/ConflictBanner.qml
    qml/PdfPane.qml qml/PdfDropArea.qml
    qml/MarkdownPreview.qml qml/MarkdownSourceEditor.qml qml/MarkdownLiveEditor.qml
    qml/SettingsDialog.qml qml/HistoryDialog.qml qml/AboutDialog.qml
)
qt_add_resources(zettick "application_icon" PREFIX "/icons"
    BASE data/icons/hicolor/256x256/apps
    FILES data/icons/hicolor/256x256/apps/org.zettick.Zettick.png
)
target_link_libraries(zettick PRIVATE zettick-core Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::DBus KF6::ConfigCore KF6::ColorScheme
    KF6::StatusNotifierItem KF6::WindowSystem)

include(GNUInstallDirs)
install(TARGETS zettick RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY data/icons/hicolor DESTINATION ${CMAKE_INSTALL_DATADIR}/icons)
install(FILES data/org.zettick.Zettick.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.zettick.Zettick.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test QuickTest)
    add_executable(zettick-test tests/NoteTest.cpp)
    target_link_libraries(zettick-test PRIVATE zettick-core Qt6::Test)
    add_test(NAME note COMMAND zettick-test)

    add_executable(zettick-pdf-test tests/PdfTest.cpp)
    target_link_libraries(zettick-pdf-test PRIVATE zettick-core Qt6::Test)
    target_compile_definitions(zettick-pdf-test PRIVATE
        PDF_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/field-guide.pdf" ZETTICK_QPDF="${QPDF_EXECUTABLE}")
    add_test(NAME pdf COMMAND zettick-pdf-test)

    add_executable(zettick-qml-test tests/QmlTest.cpp)
    option(ZETTICK_INSTALL_TEST_RUNNER "Install the native QML verification runner" OFF)
    if(ZETTICK_INSTALL_TEST_RUNNER)
        install(TARGETS zettick-qml-test RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()
    target_link_libraries(zettick-qml-test PRIVATE zettick-core Qt6::Quick Qt6::QuickTest Qt6::Test)
    add_test(NAME note-window COMMAND zettick-qml-test -input ${CMAKE_CURRENT_SOURCE_DIR}/tests/qml)
    set_tests_properties(note-window PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
endif()
