# GPService tests. The C++ tests need Qt6 Test; without it they are skipped with a
# warning, so the normal build and install keep working.

# Tests for the vpnc-script hook that sends the Tunnel's DNS to systemd-resolved.
add_test(NAME tst_vpnc_resolved
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tst_vpnc_resolved.sh
            ${CMAKE_SOURCE_DIR}/GPService/vpnc/gpservice-resolved)
set_tests_properties(tst_vpnc_resolved PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)

# Tests for the vpnc-script hook that pins the route to the Gateway on connect and
# removes every route to the Gateway on disconnect.
add_test(NAME tst_vpnc_routes
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tst_vpnc_routes.sh
            ${CMAKE_SOURCE_DIR}/GPService/vpnc/gpservice-routes)
set_tests_properties(tst_vpnc_routes PROPERTIES TIMEOUT 60)

# Tests that the package restarts gpservice after an upgrade only when no Tunnel is up.
add_test(NAME tst_postinst
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tst_postinst.sh
            ${CMAKE_SOURCE_DIR}/debian/postinst)
set_tests_properties(tst_postinst PROPERTIES TIMEOUT 60)

find_package(Qt6 QUIET COMPONENTS Test)
if (NOT Qt6Test_FOUND)
    message(WARNING "Qt6 Test not found, the GPService tests are not built")
    return()
endif()

# Tests for the matching of openconnect output lines to Tunnel events.
add_executable(tst_tunnelevent
    tst_tunnelevent.cpp
    ../tunnelevent.cpp
)
target_include_directories(tst_tunnelevent PRIVATE ${CMAKE_SOURCE_DIR}/GPService)
target_link_libraries(tst_tunnelevent Qt6::Test Qt6::Core)
add_test(NAME tst_tunnelevent COMMAND tst_tunnelevent)
set_tests_properties(tst_tunnelevent PROPERTIES TIMEOUT 60)

# Tests for the buffer that splits openconnect output into lines to match and text to log.
add_executable(tst_openconnectoutput
    tst_openconnectoutput.cpp
    ../openconnectoutput.cpp
)
target_include_directories(tst_openconnectoutput PRIVATE ${CMAKE_SOURCE_DIR}/GPService)
target_link_libraries(tst_openconnectoutput Qt6::Test Qt6::Core)
add_test(NAME tst_openconnectoutput COMMAND tst_openconnectoutput)
set_tests_properties(tst_openconnectoutput PROPERTIES TIMEOUT 60)

# Tests that gp.conf sections named after long Gateway addresses are read.
add_executable(tst_inireader tst_inireader.cpp)
target_link_libraries(tst_inireader Qt6::Test Qt6::Core inih)
add_test(NAME tst_inireader COMMAND tst_inireader)
set_tests_properties(tst_inireader PROPERTIES TIMEOUT 60)

# Tests that one openconnect process is reported as disconnected exactly once.
add_executable(tst_processerror
    tst_processerror.cpp
    ../processerror.cpp
)
target_include_directories(tst_processerror PRIVATE ${CMAKE_SOURCE_DIR}/GPService)
target_link_libraries(tst_processerror Qt6::Test Qt6::Core)
add_test(NAME tst_processerror COMMAND tst_processerror)
set_tests_properties(tst_processerror PROPERTIES TIMEOUT 60)

# Tests which signal stops openconnect for Disconnect, Sign Out and a service stop.
add_executable(tst_stopmode
    tst_stopmode.cpp
    ../stopmode.cpp
)
target_include_directories(tst_stopmode PRIVATE ${CMAKE_SOURCE_DIR}/GPService)
target_link_libraries(tst_stopmode Qt6::Test Qt6::Core)
add_test(NAME tst_stopmode COMMAND tst_stopmode)
set_tests_properties(tst_stopmode PROPERTIES TIMEOUT 60)
