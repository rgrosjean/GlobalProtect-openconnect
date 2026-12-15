# GPClient tests. They need Qt6 Test; the request helper tests also need the
# openssl CLI (to generate throwaway certificates at build time). Without them
# the tests are skipped with a warning, so the normal build and install keep
# working.

find_package(Qt6 QUIET COMPONENTS Test)
if (NOT Qt6Test_FOUND)
    message(WARNING "Qt6 Test not found, the GPClient tests are not built")
    return()
endif()

# Tests for the connection presenter (what the window shows for each state).
add_executable(tst_connectionview
    tst_connectionview.cpp
    ../connectionview.cpp
    ../gpgateway.cpp
    ../theme.cpp
    ../resources.qrc
)
target_include_directories(tst_connectionview PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_connectionview Qt6::Test Qt6::Core Qt6::Gui Qt6::Svg)
add_test(NAME tst_connectionview COMMAND tst_connectionview)
set_tests_properties(tst_connectionview PROPERTIES TIMEOUT 60)

# Tests for the reconnect after a gpservice restart.
add_executable(tst_servicerestart
    tst_servicerestart.cpp
    ../servicerestart.cpp
)
target_include_directories(tst_servicerestart PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_servicerestart Qt6::Test Qt6::Core)
add_test(NAME tst_servicerestart COMMAND tst_servicerestart)
set_tests_properties(tst_servicerestart PROPERTIES TIMEOUT 60)

# Tests for the reconnect after openconnect exits on its own.
add_executable(tst_dropreconnect
    tst_dropreconnect.cpp
    ../dropreconnect.cpp
    ../servicerestart.cpp
)
target_include_directories(tst_dropreconnect PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_dropreconnect Qt6::Test Qt6::Core)
add_test(NAME tst_dropreconnect COMMAND tst_dropreconnect)
set_tests_properties(tst_dropreconnect PROPERTIES TIMEOUT 60)

# Tests for the saved Gateway Auth Cookie: use it or log in, and its rejection.
add_executable(tst_savedcookie
    tst_savedcookie.cpp
    ../savedcookie.cpp
)
target_include_directories(tst_savedcookie PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_savedcookie Qt6::Test Qt6::Core)
add_test(NAME tst_savedcookie COMMAND tst_savedcookie)
set_tests_properties(tst_savedcookie PROPERTIES TIMEOUT 60)

# Tests for Sign Out: what it does with and without a Tunnel up, and when it is enabled.
add_executable(tst_signout
    tst_signout.cpp
    ../signout.cpp
)
target_include_directories(tst_signout PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_signout Qt6::Test Qt6::Core)
add_test(NAME tst_signout COMMAND tst_signout)
set_tests_properties(tst_signout PROPERTIES TIMEOUT 60)

# Tests for the Catppuccin theme: flavour, palette, shield and button colours.
add_executable(tst_theme
    tst_theme.cpp
    ../theme.cpp
)
target_include_directories(tst_theme PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_theme Qt6::Test Qt6::Core Qt6::Gui)
add_test(NAME tst_theme COMMAND tst_theme)
set_tests_properties(tst_theme PROPERTIES TIMEOUT 60)

# Tests for the About dialog text.
add_executable(tst_aboutinfo
    tst_aboutinfo.cpp
    ../aboutinfo.cpp
)
target_include_directories(tst_aboutinfo PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_aboutinfo Qt6::Test Qt6::Core)
add_test(NAME tst_aboutinfo COMMAND tst_aboutinfo)
set_tests_properties(tst_aboutinfo PROPERTIES TIMEOUT 60)

# Tests for the Client OS choices of the Settings dialog.
add_executable(tst_clientos
    tst_clientos.cpp
    ../clientos.cpp
)
target_include_directories(tst_clientos PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_clientos Qt6::Test Qt6::Core)
add_test(NAME tst_clientos COMMAND tst_clientos)
set_tests_properties(tst_clientos PROPERTIES TIMEOUT 60)

# Tests for the pure parts of the External Browser login.
add_executable(tst_loginbrowser
    tst_loginbrowser.cpp
    ../loginbrowser.cpp
)
target_include_directories(tst_loginbrowser PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_loginbrowser Qt6::Test Qt6::Core)
add_test(NAME tst_loginbrowser COMMAND tst_loginbrowser)
set_tests_properties(tst_loginbrowser PROPERTIES TIMEOUT 60)

# Tests for the browser choice of the Settings dialog.
add_executable(tst_settingsdialog
    tst_settingsdialog.cpp
    ../settingsdialog.cpp
    ../settingsdialog.ui
    ../clientos.cpp
    ../loginbrowser.cpp
)
target_include_directories(tst_settingsdialog PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_settingsdialog Qt6::Test Qt6::Widgets)
add_test(NAME tst_settingsdialog COMMAND tst_settingsdialog)
set_tests_properties(tst_settingsdialog PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

# Tests for the page that hands a POST login to the External Browser.
add_executable(tst_loginpageserver
    tst_loginpageserver.cpp
    ../loginpageserver.cpp
)
target_include_directories(tst_loginpageserver PRIVATE ${CMAKE_SOURCE_DIR}/GPClient)
target_link_libraries(tst_loginpageserver Qt6::Test Qt6::Core Qt6::Network)
add_test(NAME tst_loginpageserver COMMAND tst_loginpageserver)
set_tests_properties(tst_loginpageserver PROPERTIES TIMEOUT 60)

# Tests that the client log folder and files are private to the user.
add_executable(tst_privatelog
    tst_privatelog.cpp
    ../privatelog.cpp
)
add_dependencies(tst_privatelog plog-${PROJECT_NAME})
target_include_directories(tst_privatelog PRIVATE
    ${CMAKE_SOURCE_DIR}/GPClient
    ${plog_INCLUDE_DIR}
)
target_link_libraries(tst_privatelog Qt6::Test Qt6::Core)
add_test(NAME tst_privatelog COMMAND tst_privatelog)
set_tests_properties(tst_privatelog PROPERTIES TIMEOUT 60)

# Tests that the SAML login window deletes its web view exactly once.
add_executable(tst_samlloginwindow
    tst_samlloginwindow.cpp
    ../samlloginwindow.cpp
    ../loginbrowser.cpp
    ../loginpageserver.cpp
    ../enhancedwebview.cpp
    ../enhancedwebpage.cpp
    ../cdpcommand.cpp
    ../cdpcommandmanager.cpp
    ../gpcallbackhandler.cpp
    ../gphelper.cpp
    ../gpgateway.cpp
    ../clientos.cpp
)
add_dependencies(tst_samlloginwindow plog-${PROJECT_NAME})
target_include_directories(tst_samlloginwindow PRIVATE
    ${CMAKE_SOURCE_DIR}/GPClient
    ${plog_INCLUDE_DIR}
    ${QTKEYCHAIN_INCLUDE_DIRS}/qt6keychain
)
target_link_libraries(tst_samlloginwindow
    Qt6::Test
    Qt6::Widgets
    Qt6::Network
    Qt6::WebSockets
    Qt6::WebEngineCore
    Qt6::WebEngineWidgets
    ${QTKEYCHAIN_LIBRARIES}
)
add_test(NAME tst_samlloginwindow COMMAND tst_samlloginwindow)
set_tests_properties(tst_samlloginwindow PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)

# Tests for the request helper that every Portal and Gateway request goes through.
find_program(OPENSSL_EXECUTABLE openssl)
if (NOT OPENSSL_EXECUTABLE)
    message(WARNING "openssl not found, the request helper tests are not built")
    return()
endif()

# Test-only certificates, generated in the build tree:
# - ca.pem / ca.key: a test CA
# - server.pem / server.key: a server certificate for 127.0.0.1, signed by the test CA
# - selfsigned.pem / selfsigned.key: a self-signed server certificate for 127.0.0.1
set(CERT_DIR "${CMAKE_CURRENT_BINARY_DIR}/certs")
set(CERT_OUTPUTS
    "${CERT_DIR}/ca.pem"
    "${CERT_DIR}/server.pem"
    "${CERT_DIR}/server.key"
    "${CERT_DIR}/selfsigned.pem"
    "${CERT_DIR}/selfsigned.key"
)
add_custom_command(
    OUTPUT ${CERT_OUTPUTS}
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CERT_DIR}"
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/gen-certs.sh" "${OPENSSL_EXECUTABLE}" "${CERT_DIR}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gen-certs.sh"
    COMMENT "Generating test certificates"
    VERBATIM
)
add_custom_target(gpclient_test_certs DEPENDS ${CERT_OUTPUTS})

add_executable(tst_requesthelper
    tst_requesthelper.cpp
    ../gphelper.cpp
    ../gpgateway.cpp
    ../clientos.cpp
)

add_dependencies(tst_requesthelper
    gpclient_test_certs
    plog-${PROJECT_NAME}
)

target_include_directories(tst_requesthelper PRIVATE
    ${CMAKE_SOURCE_DIR}/GPClient
    ${plog_INCLUDE_DIR}
    ${QTKEYCHAIN_INCLUDE_DIRS}/qt6keychain
)

target_compile_definitions(tst_requesthelper PRIVATE
    TEST_CERT_DIR="${CERT_DIR}"
)

target_link_libraries(tst_requesthelper
    Qt6::Test
    Qt6::Widgets
    Qt6::Network
    Qt6::WebEngineCore
    Qt6::WebEngineWidgets
    ${QTKEYCHAIN_LIBRARIES}
)

add_test(NAME tst_requesthelper COMMAND tst_requesthelper)
set_tests_properties(tst_requesthelper PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 60
)
