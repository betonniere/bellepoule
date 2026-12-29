cmake_minimum_required(VERSION 3.16)
project(BellePoule CXX)

# Chaîne de développement (Linux natif ou cross-compilation Windows).
# Le livrable Windows est produit par la cible windows_installer (build preset windows-package).

# Racine du dépôt (ou de l'arbre de staging Debian, où ce fichier est à la racine)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../../sources)
  get_filename_component(REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
else()
  set(REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
endif()
set(SRC_ROOT ${REPO_ROOT}/sources)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug)
endif()

# Les assertions restent actives en Release (comme le Makefile historique)
string(REPLACE "-DNDEBUG" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")

set(PRODUCT bellepoule CACHE STRING "Nom du produit")

# Avec CODE_BLOCKS (Debug), les ressources sont cherchées dans <binaire>/../../../.. (racine
# du dépôt) : le dossier de build doit donc être à 4 niveaux de celle-ci
# (debug/linux, debug/windows).

find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET
  gtk+-2.0 glib-2.0 gthread-2.0 gmodule-2.0 libxml-2.0 goocanvas
  libcurl libmicrohttpd libwebsockets libqrencode json-glib-1.0 libzip libusb-1.0)

# -- Options communes -------------------------------------------------
add_library(bp_options INTERFACE)
target_compile_definitions(bp_options INTERFACE
  PRODUCT="${PRODUCT}"
  $<$<CONFIG:Debug>:CODE_BLOCKS=1>
  GTK_DISABLE_SINGLE_INCLUDES
  GDK_PIXBUF_DISABLE_SINGLE_INCLUDES
  GSEAL_ENABLE
  $<$<CONFIG:Debug>:DEBUG=1>)
target_compile_options(bp_options INTERFACE
  -pedantic
  -Wall
  -Wextra
  -Wcast-align
  $<$<CXX_COMPILER_ID:GNU>:-Wduplicated-cond>
  -Wformat=2
  -Winit-self
  -Wmissing-include-dirs
  -Wredundant-decls
  $<$<CXX_COMPILER_ID:Clang>:-Wsentinel>
  -Wshadow
  -Wsuggest-override
  -Wswitch-default
  -Wswitch-enum
  -Wundef
  -Wnull-dereference
  -Wunreachable-code
  -Wno-cast-function-type
  -Wno-deprecated-declarations
  -Wno-long-long 
  $<$<CXX_COMPILER_ID:Clang>:-Wno-overloaded-virtual>
  -Wno-unused-parameter
  -Wno-vla
  -Wno-variadic-macros)
target_include_directories(bp_options INTERFACE
  ${SRC_ROOT}/common ${SRC_ROOT}/common/network ${SRC_ROOT}/BellePoule)
target_link_libraries(bp_options INTERFACE PkgConfig::DEPS ssl crypto)

if(WIN32)
  target_link_libraries(bp_options INTERFACE ws2_32 iphlpapi pthread)
else()
  target_link_libraries(bp_options INTERFACE pthread)
endif()

# -- Bibliothèque -----------------------------------------------------
file(GLOB LIB_SOURCES CONFIGURE_DEPENDS
  ${SRC_ROOT}/common/network/*.cpp
  ${SRC_ROOT}/common/network/oauth/*.cpp
  ${SRC_ROOT}/common/network/console/*.cpp
  ${SRC_ROOT}/common/util/*.cpp
  ${SRC_ROOT}/BellePoule/actors/*.cpp
  ${SRC_ROOT}/BellePoule/application/*.cpp)

# Statique sous Windows comme le Makefile, partagée sous Linux
if(WIN32)
  add_library(${PRODUCT} STATIC ${LIB_SOURCES})
else()
  add_library(${PRODUCT} SHARED ${LIB_SOURCES})
endif()
target_link_libraries(${PRODUCT} PUBLIC bp_options)

# -- Exécutables ------------------------------------------------------
file(GLOB MARSHALLER_SOURCES CONFIGURE_DEPENDS ${SRC_ROOT}/BellePoule/marshaller/*.cpp)
file(GLOB_RECURSE SUPERVISOR_SOURCES CONFIGURE_DEPENDS ${SRC_ROOT}/BellePoule/supervisor/*.cpp)

if(WIN32)
  set(BACKEND_SOURCES ${SRC_ROOT}/BellePoule/backend/main-win.cpp)
  list(APPEND MARSHALLER_SOURCES ${SRC_ROOT}/BellePoule/marshaller/marshaller-ico.rc)
  list(APPEND SUPERVISOR_SOURCES ${SRC_ROOT}/BellePoule/supervisor/supervisor-ico.rc)
else()
  set(BACKEND_SOURCES ${SRC_ROOT}/BellePoule/backend/main.cpp)
endif()

foreach(exe backend marshaller supervisor)
  string(TOUPPER ${exe} EXE_UPPER)
  add_executable(${PRODUCT}-${exe} ${${EXE_UPPER}_SOURCES})
  target_link_libraries(${PRODUCT}-${exe} PRIVATE ${PRODUCT})
  if(NOT WIN32)
    set_target_properties(${PRODUCT}-${exe} PROPERTIES
      BUILD_RPATH   "\$ORIGIN"
      INSTALL_RPATH "\$ORIGIN/../lib/${PRODUCT}")
  endif()
endforeach()

# cmake --build . --target ${PRODUCT}-marshaller-tests && ctest --output-on-failure
if(NOT WIN32)
  enable_testing()

  set(MARSHALLER_LIB_SOURCES ${MARSHALLER_SOURCES})
  list(FILTER MARSHALLER_LIB_SOURCES EXCLUDE REGEX "/main\\.cpp$")
  file(GLOB MARSHALLER_TEST_SOURCES CONFIGURE_DEPENDS ${SRC_ROOT}/BellePoule/marshaller/tests/*.cpp)

  add_executable(${PRODUCT}-marshaller-tests EXCLUDE_FROM_ALL
    ${MARSHALLER_LIB_SOURCES}
    ${MARSHALLER_TEST_SOURCES})
  target_include_directories(${PRODUCT}-marshaller-tests PRIVATE ${SRC_ROOT}/BellePoule/marshaller)
  target_compile_definitions(${PRODUCT}-marshaller-tests PRIVATE BP_TEST_SHARE_DIR="${REPO_ROOT}")
  target_link_libraries(${PRODUCT}-marshaller-tests PRIVATE ${PRODUCT})
  set_target_properties(${PRODUCT}-marshaller-tests PROPERTIES BUILD_RPATH "\$ORIGIN")

  add_test(NAME marshaller COMMAND ${PRODUCT}-marshaller-tests)
endif()

# Pas de console pour les applications graphiques en Release
if(WIN32)
  foreach(exe backend marshaller supervisor)
    target_link_options(${PRODUCT}-${exe} PRIVATE $<$<CONFIG:Release>:-mwindows>)
  endforeach()
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release")
  foreach(exe backend marshaller supervisor)
    target_link_options(${PRODUCT}-${exe} PRIVATE -s)
  endforeach()
endif()

# -- Installation et paquet Debian (Linux) -----------------------------
if(UNIX AND NOT APPLE)
  include(GNUInstallDirs)
  set(RES_DEST share/${PRODUCT}/resources)

  install(TARGETS ${PRODUCT}-supervisor ${PRODUCT}-marshaller RUNTIME DESTINATION bin)
  install(TARGETS ${PRODUCT}-backend RUNTIME DESTINATION bin)
  install(TARGETS ${PRODUCT} LIBRARY DESTINATION lib/${PRODUCT})

  # Lanceurs et overrides lintian
  foreach(spec "marshaller;bellepoule-2D" "supervisor;bellepoule")
    list(GET spec 0 EXE)
    list(GET spec 1 NAME)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/distributions/debian/bellepoule.desktop.template
                   ${CMAKE_CURRENT_BINARY_DIR}/${PRODUCT}-${EXE}.desktop @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PRODUCT}-${EXE}.desktop
            DESTINATION share/applications PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
  endforeach()
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/distributions/debian/overrides
                 ${CMAKE_CURRENT_BINARY_DIR}/lintian-overrides @ONLY)
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/lintian-overrides
          DESTINATION share/lintian/overrides RENAME ${PRODUCT})

  # Ressources
  set(FILE_PERMS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
  file(GLOB LANG_DIRS LIST_DIRECTORIES true ${REPO_ROOT}/resources/translations/*)
  foreach(dir ${LANG_DIRS})
    if(IS_DIRECTORY ${dir})
      install(DIRECTORY ${dir} DESTINATION ${RES_DEST}/translations FILE_PERMISSIONS ${FILE_PERMS})
    endif()
  endforeach()
  install(FILES ${REPO_ROOT}/resources/translations/index.txt
                ${REPO_ROOT}/resources/translations/user_manual.pdf
          DESTINATION ${RES_DEST}/translations PERMISSIONS ${FILE_PERMS})
  install(DIRECTORY ${REPO_ROOT}/resources/glade/ DESTINATION ${RES_DEST}/glade
          FILE_PERMISSIONS ${FILE_PERMS}
          FILES_MATCHING PATTERN "*.glade" PATTERN "*.png" PATTERN "*.gif" PATTERN "*.jpg")
  install(DIRECTORY ${REPO_ROOT}/resources/countries ${REPO_ROOT}/resources/localized_data
          DESTINATION ${RES_DEST} FILE_PERMISSIONS ${FILE_PERMS})
  install(DIRECTORY ${REPO_ROOT}/sources/www/ DESTINATION share/${PRODUCT}/www FILE_PERMISSIONS ${FILE_PERMS})
  install(DIRECTORY ${REPO_ROOT}/Exemples DESTINATION share/${PRODUCT} FILE_PERMISSIONS ${FILE_PERMS})

  # Paquet Debian : `cmake --build <dir> --target deb`
  set(DEB_STAGING ${CMAKE_BINARY_DIR}/deb CACHE PATH "Arbre de staging du paquet Debian")
  set(DEB_DISTRIB "" CACHE STRING "Distribution cible (jammy, noble...). Défaut : lsb_release -cs")
  set(DEB_REVISION "" CACHE STRING "Révision Debian")
  set(DEB_STAGE_ARGS -DPRODUCT=${PRODUCT} -DREPO_ROOT=${REPO_ROOT}
      -DSTAGING=${DEB_STAGING} -DDISTRIB=${DEB_DISTRIB} -DREVISION=${DEB_REVISION}
      -DDEBIAN_DIR=${CMAKE_CURRENT_SOURCE_DIR}/distributions/debian)
  add_custom_target(deb_stage
    COMMAND ${CMAKE_COMMAND} ${DEB_STAGE_ARGS} -P ${CMAKE_CURRENT_SOURCE_DIR}/distributions/debian/stage.cmake
    COMMENT "Préparation de l'arbre source Debian"
    USES_TERMINAL VERBATIM)
  add_custom_target(deb
    COMMAND sh -c "cd ${DEB_STAGING}/${PRODUCT}_* && dpkg-buildpackage -us -uc -b"
    DEPENDS deb_stage
    COMMENT "Production du paquet Debian"
    USES_TERMINAL VERBATIM)
endif()

# -- Livrable Windows -------------------------------------------------
# Installeur Inno Setup (via wine) à partir des exécutables et des DLLs MSYS2.
# Compilation seule : cmake --preset windows-release && cmake --build --preset windows-release
# Packaging         : cmake --build --preset windows-package
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Release")
  set(WIN_DIR ${CMAKE_CURRENT_SOURCE_DIR}/distributions/windows)
  set(WINE_PREFIX $ENV{HOME}/.wine CACHE PATH "Préfixe wine contenant Inno Setup")
  set(ISCC "${WINE_PREFIX}/drive_c/Program Files (x86)/Inno Setup 6/ISCC.exe")

  set(WINPKG_ARGS --env ${WINPKG_ENV} dlls ../exe/*.exe -o ../dlls.iss)
  if(NOT WINPKG_ENV STREQUAL "mingw64")
    list(APPEND WINPKG_ARGS --toolchain $ENV{LLVM_MINGW})
  endif()
  string(REPLACE ";" " " WINPKG_CMDLINE "${WINPKG_ARGS}")

  add_custom_target(windows_installer
    COMMAND ${CMAKE_COMMAND} -E make_directory ${WIN_DIR}/exe
    COMMAND ${CMAKE_COMMAND} -E copy
            $<TARGET_FILE:${PRODUCT}-backend>
            $<TARGET_FILE:${PRODUCT}-marshaller>
            $<TARGET_FILE:${PRODUCT}-supervisor>
            ${WIN_DIR}/exe
    COMMAND sh -c "[ -f cacert.pem ] || curl --location --fail --output cacert.pem https://curl.se/ca/cacert.pem"
    COMMAND sh -c "cd msys2 && ./winpkg.py ${WINPKG_CMDLINE}"
    COMMAND ${SRC_ROOT}/PouleRepeater/package.sh
    COMMAND ${CMAKE_COMMAND} -E env WINEPREFIX=${WINE_PREFIX} WINEDEBUG=-all
            wine "${ISCC}" /DMINGW_ENV=${WINPKG_ENV} BellePoule.iss
    WORKING_DIRECTORY ${WIN_DIR}
    DEPENDS ${PRODUCT}-backend ${PRODUCT}-marshaller ${PRODUCT}-supervisor
    COMMENT "Production de l'installeur Windows"
    USES_TERMINAL
    VERBATIM)
endif()
