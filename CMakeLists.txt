cmake_minimum_required(VERSION 3.21)
include(cmake/pins.cmake)
project(wnusb VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

option(WNUSB_BUILD_TESTS "Build the Qt Test suite" ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network)
if(WNUSB_BUILD_TESTS)
  find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
  enable_testing()
endif()

configure_file(src/core/Pins.h.in ${CMAKE_BINARY_DIR}/generated/Pins.h @ONLY)

add_library(wnusb_core STATIC
  src/core/CommandRunner.cpp
  src/core/ToolLocator.cpp
  src/core/UsbipClient.cpp
  src/core/UsbipdClient.cpp
  src/core/Validate.cpp)
target_include_directories(wnusb_core PUBLIC src/core ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(wnusb_core PUBLIC Qt6::Core Qt6::Network)

# translations/wnusb_zh_CN.ts is the editable catalog; the committed
# translations/wnusb_zh_CN.qm is embedded via i18n.qrc (regenerate with
# `lrelease translations/wnusb_zh_CN.ts -qm translations/wnusb_zh_CN.qm`).
add_library(wnusb_ui STATIC
  src/ui/CommonUi.cpp
  src/ui/I18n.cpp
  translations/i18n.qrc)
target_include_directories(wnusb_ui PUBLIC src/ui)
target_link_libraries(wnusb_ui PUBLIC wnusb_core Qt6::Widgets)

add_library(wnusb_server_lib STATIC src/server/ServerWindow.cpp)
target_include_directories(wnusb_server_lib PUBLIC src/server)
target_link_libraries(wnusb_server_lib PUBLIC wnusb_ui)

add_library(wnusb_client_lib STATIC src/client/ClientWindow.cpp)
target_include_directories(wnusb_client_lib PUBLIC src/client)
target_link_libraries(wnusb_client_lib PUBLIC wnusb_ui)

add_executable(wnusb-server WIN32 src/server/main.cpp)
target_link_libraries(wnusb-server PRIVATE wnusb_server_lib)

add_executable(wnusb-client WIN32 src/client/main.cpp)
target_link_libraries(wnusb-client PRIVATE wnusb_client_lib)

# usbipd needs administrator rights to bind devices, so the Server app asks for
# elevation at start-up. The Client app runs as the normal user.
if(MSVC)
  target_link_options(wnusb-server PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
  target_link_options(wnusb-client PRIVATE "/MANIFESTUAC:level='asInvoker' uiAccess='false'")
elseif(MINGW)
  enable_language(RC)
  target_sources(wnusb-server PRIVATE packaging/windows/server.rc)
endif()

if(WIN32)
  install(TARGETS wnusb-server wnusb-client RUNTIME DESTINATION .)
else()
  install(TARGETS wnusb-server wnusb-client RUNTIME DESTINATION bin)
endif()

if(WNUSB_BUILD_TESTS)
  add_subdirectory(tests)
endif()
