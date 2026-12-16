# Cross-compilation Windows depuis Linux, avec les paquets MSYS2 de distributions/windows/msys2
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(WINPKG_DIR ${CMAKE_CURRENT_LIST_DIR}/msys2)
if(EXISTS ${WINPKG_DIR}/.winpkg-env)
  file(STRINGS ${WINPKG_DIR}/.winpkg-env _env REGEX "WINPKG_ENV")
  string(REGEX REPLACE ".*:?= *" "" WINPKG_ENV "${_env}")
endif()
if(NOT WINPKG_ENV)
  set(WINPKG_ENV mingw64)
endif()
set(MINGW_ROOT ${WINPKG_DIR}/root/${WINPKG_ENV})

# ucrt64 nécessite une toolchain UCRT (celle de la distribution lie avec msvcrt)
if(WINPKG_ENV STREQUAL "mingw64")
  set(_prefix x86_64-w64-mingw32-)
else()
  if(NOT DEFINED ENV{LLVM_MINGW})
    set(ENV{LLVM_MINGW} $ENV{HOME}/Perso/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64)
  endif()
  set(_prefix $ENV{LLVM_MINGW}/bin/x86_64-w64-mingw32-)
endif()

set(CMAKE_C_COMPILER   ${_prefix}gcc)
set(CMAKE_CXX_COMPILER ${_prefix}g++)
set(CMAKE_RC_COMPILER  ${_prefix}windres)

set(CMAKE_FIND_ROOT_PATH ${MINGW_ROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# pkg-config pointe sur les .pc de MSYS2, relocalisés sur MINGW_ROOT
set(ENV{PKG_CONFIG_PATH} ${MINGW_ROOT}/lib/pkgconfig)
set(ENV{PKG_CONFIG_LIBDIR} ${MINGW_ROOT}/lib/pkgconfig:${MINGW_ROOT}/share/pkgconfig)
set(ENV{PKG_CONFIG_SYSROOT_DIR} "")
set(PKG_CONFIG_ARGN --define-prefix --define-variable=prefix=${MINGW_ROOT})

# -lssl / -lcrypto sont cherchés dans les paquets MSYS2
set(CMAKE_EXE_LINKER_FLAGS_INIT "-L${MINGW_ROOT}/lib")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-L${MINGW_ROOT}/lib")
