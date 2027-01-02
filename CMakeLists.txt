cmake_minimum_required(VERSION 3.21)
project(RutaWave VERSION 0.0.7 LANGUAGES CXX)
set(PACKAGE_RELEASE 2) # the second and later releases of one version have tags as v0.0.7-2

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Svg WebChannel WebEngineCore WebEngineWidgets Widgets)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(rutawave
  src/main.cpp
  src/apirequest.h src/apirequest.cpp
  src/app.h src/app.cpp
  src/artprovider.h src/artprovider.cpp
  src/browsersignin.h src/browsersignin.cpp
  src/innertube.h src/innertube.cpp
  src/mediacontrols.h
  src/parser.h src/parser.cpp
  src/player.h src/player.cpp
  src/session.h src/session.cpp
  src/settings.h src/settings.cpp
  src/tray.h src/tray.cpp
)

set_source_files_properties(qml/Theme.qml qml/Nav.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
file(GLOB QML_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS qml/*.qml qml/components/*.qml qml/pages/*.qml)
foreach(file IN LISTS QML_FILES)
  get_filename_component(name ${file} NAME)
  set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
qt_add_qml_module(rutawave URI RutaWave VERSION 1.0 QML_FILES ${QML_FILES})
# Qt looks for QML imports in the whole source folder, the Plasma widget included. The list is only for
# linking static plugins, which a system Qt does not have; Windows keeps it for deployment.
if(UNIX)
  set_property(TARGET rutawave PROPERTY QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
endif()
qt_add_resources(rutawave app_resources PREFIX / FILES
  js/bridge.js js/setup.js i18n/uk.json assets/rutawave.svg assets/rutawave-symbolic.svg)

target_include_directories(rutawave PRIVATE src)
target_compile_definitions(rutawave PRIVATE RUTAWAVE_VERSION="${PROJECT_VERSION}")
target_link_libraries(rutawave PRIVATE Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Svg
  Qt6::WebChannel Qt6::WebEngineCore Qt6::WebEngineWidgets Qt6::Widgets)

if(WIN32)
  find_package(Qt6 REQUIRED COMPONENTS WebSockets) # the sign-in reads the browser's answer over one
  target_link_libraries(rutawave PRIVATE Qt6::WebSockets)
  target_sources(rutawave PRIVATE src/mediacontrols_win.cpp packaging/rutawave.rc)
  target_compile_definitions(rutawave PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(rutawave PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8>)
  target_include_directories(rutawave PRIVATE assets) # the icon in rutawave.rc
  target_link_libraries(rutawave PRIVATE windowsapp)
  set_target_properties(rutawave PROPERTIES WIN32_EXECUTABLE TRUE)
else()
  find_package(Qt6 REQUIRED COMPONENTS DBus)
  target_sources(rutawave PRIVATE src/mediacontrols_mpris.cpp)
  target_compile_options(rutawave PRIVATE -Wall -Wextra)
  target_link_libraries(rutawave PRIVATE Qt6::DBus)
endif()

include(CTest)
if(BUILD_TESTING)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  qt_add_executable(tst_parser tests/tst_parser.cpp src/parser.cpp src/parser.h)
  target_compile_definitions(tst_parser PRIVATE FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
  target_link_libraries(tst_parser PRIVATE Qt6::Core Qt6::Test)
  add_test(NAME parser COMMAND tst_parser)

  qt_add_executable(tst_app tests/tst_app.cpp
    src/browsersignin.h src/browsersignin.cpp src/app.h src/app.cpp src/artprovider.h src/artprovider.cpp src/innertube.h src/innertube.cpp
    src/parser.h src/parser.cpp src/player.h src/player.cpp src/session.h src/session.cpp
    src/settings.h src/settings.cpp)
  qt_add_resources(tst_app test_resources PREFIX / FILES js/bridge.js js/setup.js i18n/uk.json)
  target_link_libraries(tst_app PRIVATE Qt6::Network Qt6::Qml Qt6::Quick Qt6::Test
    Qt6::WebChannel Qt6::WebEngineCore Qt6::WebEngineWidgets Qt6::Widgets)
  if(WIN32)
    target_link_libraries(tst_app PRIVATE Qt6::WebSockets)
  endif()
  if(UNIX)
    set_property(TARGET tst_app PROPERTY QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
  endif()
  add_test(NAME app COMMAND tst_app)
  # The build container has no user namespaces for the engine's sandbox; the test opens no real page.
  set_tests_properties(app PROPERTIES TIMEOUT 120
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTWEBENGINE_DISABLE_SANDBOX=1;QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu")
endif()

include(GNUInstallDirs)
install(TARGETS rutawave BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(WIN32)
  # Copies Qt, the QML modules and the web engine next to the program.
  qt_generate_deploy_qml_app_script(TARGET rutawave OUTPUT_SCRIPT deploy_script NO_UNSUPPORTED_PLATFORM_ERROR)
  install(SCRIPT ${deploy_script})
  install(FILES LICENSE DESTINATION .)
  # The Visual C++ runtime, for systems that do not have it.
  set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ${CMAKE_INSTALL_BINDIR})
  include(InstallRequiredSystemLibraries)
else()
  install(FILES packaging/rutawave.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES packaging/rutawave.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo RENAME io.github.nojustify.rutawave.metainfo.xml)
  install(FILES assets/rutawave.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
  install(FILES assets/rutawave-symbolic.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/status)
  install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/rutawave-qt)
  # The Plasma widget; other desktops ignore it.
  install(DIRECTORY plasmoid/ DESTINATION ${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/io.github.nojustify.rutawave)
endif()

set(CPACK_PACKAGE_NAME RutaWave)
set(CPACK_PACKAGE_VENDOR RutaWave)
set(CPACK_PACKAGE_INSTALL_DIRECTORY RutaWave)
set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
if(WIN32)
  set(CPACK_GENERATOR ZIP NSIS)
  if(PACKAGE_RELEASE GREATER 1)
    set(CPACK_PACKAGE_FILE_NAME RutaWave-${PROJECT_VERSION}-${PACKAGE_RELEASE}-win64)
  endif()
  set(CPACK_PACKAGE_EXECUTABLES rutawave RutaWave)
  set(CPACK_NSIS_MUI_ICON ${CMAKE_CURRENT_SOURCE_DIR}/assets/rutawave.ico)
  set(CPACK_NSIS_INSTALLED_ICON_NAME bin\\\\rutawave.exe)
  set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
  # rutawave:// links
  set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS "
    WriteRegStr HKCR 'rutawave' '' 'URL:RutaWave'
    WriteRegStr HKCR 'rutawave' 'URL Protocol' ''
    WriteRegStr HKCR 'rutawave\\\\shell\\\\open\\\\command' '' '\\\"$INSTDIR\\\\bin\\\\rutawave.exe\\\" \\\"%1\\\"'")
  set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS "DeleteRegKey HKCR 'rutawave'")
else()
  # cpack -G DEB or -G RPM, on the distribution the package is for: it depends on that system's Qt.
  set(CPACK_PACKAGE_NAME rutawave-qt)
  set(CPACK_PACKAGE_CONTACT "NoJustify <NoJustify@users.noreply.github.com>")
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "YouTube Music client with a native Qt interface")
  set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/NoJustify/ruta-wave-qt")
  set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
  set(CPACK_STRIP_FILES ON)
  set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
  set(CPACK_DEBIAN_PACKAGE_RELEASE ${PACKAGE_RELEASE}) # rutawave-qt_X.Y.Z-1_amd64.deb, as the Arch and Fedora packages
  set(CPACK_DEBIAN_PACKAGE_SECTION sound)
  set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
  # The QML modules are loaded at run time, so no library dependency names them.
  set(CPACK_DEBIAN_PACKAGE_DEPENDS "qml6-module-qtcore, qml6-module-qtqml-models, qml6-module-qtqml-workerscript, qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-shapes, qml6-module-qtquick-templates, qml6-module-qtquick-window, qt6-qpa-plugins, qt6-svg-plugins")
  set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, chromium | google-chrome-stable | brave-browser | microsoft-edge-stable | vivaldi-stable")
  set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
  set(CPACK_RPM_PACKAGE_RELEASE ${PACKAGE_RELEASE})
  set(CPACK_RPM_PACKAGE_LICENSE MIT)
  set(CPACK_RPM_PACKAGE_GROUP "Applications/Multimedia")
  set(CPACK_RPM_PACKAGE_REQUIRES "qt6-qtdeclarative, qt6-qtsvg, qt6-qtwayland")
  set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/share/applications /usr/share/metainfo /usr/share/icons
    /usr/share/icons/hicolor /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps
    /usr/share/icons/hicolor/scalable/status /usr/share/licenses
    /usr/share/plasma /usr/share/plasma/plasmoids)
endif()
include(CPack)
