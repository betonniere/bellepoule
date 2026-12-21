# Prépare l'arbre source d'un paquet Debian (équivalent de l'ancienne cible `make package`).
#
# cmake -DPRODUCT=bellepoule -DREPO_ROOT=<dépôt> -DDEBIAN_DIR=<debian> -DSTAGING=<dossier>
#       [-DDISTRIB=noble] [-DREVISION=1] -P stage.cmake
#
# Ce script n'a besoin d'aucune dépendance de compilation : il peut donc être lancé
# avant l'installation des Build-Depends (mk-build-deps).

foreach(var PRODUCT REPO_ROOT DEBIAN_DIR STAGING)
  if(NOT ${var})
    message(FATAL_ERROR "${var} non défini")
  endif()
endforeach()

if(NOT DISTRIB)
  execute_process(COMMAND lsb_release -cs OUTPUT_VARIABLE DISTRIB OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()

file(STRINGS ${REPO_ROOT}/sources/BellePoule/application/version.h _version_lines)
foreach(line ${_version_lines})
  if(line MATCHES "#define VERSION +\"([^\"]*)\"")
    set(VERSION_MAJOR ${CMAKE_MATCH_1})
  elseif(line MATCHES "#define VERSION_REVISION +\"([^\"]*)\"")
    set(VERSION_MINOR ${CMAKE_MATCH_1})
  endif()
endforeach()
set(VERSION ${VERSION_MAJOR}.${VERSION_MINOR})
set(RELEASE ${PRODUCT}_${VERSION})
set(TREE ${STAGING}/${RELEASE})

# goocanvas est fourni par la distribution pour ces releases, sinon il est compilé en statique
if(DISTRIB MATCHES "^(focal|jammy|noble|resolute)$")
  set(GOOCANVAS_BUILD_DEP "")
  set(GOOCANVAS_DEP "")
else()
  set(GOOCANVAS_BUILD_DEP "libgoocanvas-dev,")
  set(GOOCANVAS_DEP "libgoocanvas3,")
endif()

message(STATUS "Staging ${RELEASE} (${DISTRIB}) dans ${TREE}")
file(REMOVE_RECURSE ${STAGING})
file(MAKE_DIRECTORY ${TREE}/sources ${TREE}/libs/goocanvas)

# Projet CMake et sources
file(COPY ${DEBIAN_DIR}/../../CMakeLists.txt DESTINATION ${TREE})
file(COPY ${DEBIAN_DIR} DESTINATION ${TREE})
file(COPY ${DEBIAN_DIR} DESTINATION ${TREE}/distributions)
file(COPY ${REPO_ROOT}/sources/BellePoule ${REPO_ROOT}/sources/common ${REPO_ROOT}/sources/www DESTINATION ${TREE}/sources)
file(COPY ${REPO_ROOT}/resources ${REPO_ROOT}/Exemples DESTINATION ${TREE})
file(REMOVE ${TREE}/debian/stage.cmake)

# goocanvas (branche BellePoule)
execute_process(
  COMMAND sh -c "git -C '${REPO_ROOT}/build/OpenSources/goocanvas' archive BellePoule | tar -x -C '${TREE}/libs/goocanvas'"
  RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "Extraction de goocanvas impossible")
endif()

# Fichiers debian/ paramétrés
foreach(name control rules copyright)
  file(READ ${TREE}/debian/${name} content)
  string(REPLACE "__PRODUCT__" "${PRODUCT}" content "${content}")
  string(REPLACE "__GOOCANVAS_BUILD_DEP__" "${GOOCANVAS_BUILD_DEP}" content "${content}")
  string(REPLACE "__GOOCANVAS_DEP__" "${GOOCANVAS_DEP}" content "${content}")
  file(WRITE ${TREE}/debian/${name} "${content}")
endforeach()

execute_process(
  COMMAND env DEBEMAIL=bellepoule.dev@free.fr DEBFULLNAME=betonniere
          dch --create --package ${PRODUCT} -v ${VERSION}-${REVISION}~${DISTRIB}
          --distribution ${DISTRIB} "Miscellaneous improvements."
  WORKING_DIRECTORY ${TREE}
  RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "dch a échoué")
endif()

# Archive "upstream" attendue par le format 3.0 (quilt)
execute_process(
  COMMAND tar -czf ${PRODUCT}_${VERSION}.orig.tar.gz --exclude=debian ${RELEASE}
  WORKING_DIRECTORY ${STAGING})
