# GAMBIT: Global and Modular BSM Inference Tool
#************************************************
# \file
#
#  CMake configuration script for contributed
#  packages in GAMBIT.
#
#************************************************
#
#  Authors (add name and date if you modify):
#
#  \author Antje Putze
#          (antje.putze@lapth.cnrs.fr)
#  \date 2014 Sep, Oct, Nov
#
#  \author Pat Scott
#          (p.scott@imperial.ac.uk)
#  \date 2014 Nov, Dec
#
# \author Tomas Gonzalo
#         (tomas.gonzalo@monash.edu)
# \dae 2019 June, Oct
#
# \author Tomasz Procter
#         (t.procter.1@research.gla.ac.uk)
# \date June 2021
#
# \author Pengxuan Zhu
#         (pengxuan.zhu@adelaide.edu.au)
# \date 2026 Aug, Oct
#
#************************************************

include(ExternalProject)

# Shared autotools flags, prepared after optional.cmake has aligned ROOT's standard.
gambit_strip_openmp_flags(AUTOTOOLS_C_FLAGS "${BACKEND_C_FLAGS}")
gambit_strip_openmp_flags(AUTOTOOLS_CXX_FLAGS "${BACKEND_CXX_FLAGS}")

# Define the newline strings to use for OSX-safe substitution.
# This can be moved into externals.cmake if ever it is no longer used in this file.
set(nl "___totally_unlikely_to_occur_naturally___")
set(true_nl \"\\n\")

# Define the download command to use for contributed packages
set(DL_CONTRIB "${PROJECT_SOURCE_DIR}/cmake/scripts/safe_dl.sh" "${PROJECT_SOURCE_DIR}" "${CMAKE_BINARY_DIR}" "${CMAKE_COMMAND}" "${CMAKE_DOWNLOAD_FLAGS}")

# Define a series of functions and macros to be used for cleaning ditched components and adding nuke and clean targets for contributed codes
macro(get_paths package build_path clean_stamps nuke_stamps)
  set(stamp_path "${CMAKE_BINARY_DIR}/${package}-prefix/src/${package}-stamp/${package}")
  set(${build_path} "${CMAKE_BINARY_DIR}/${package}-prefix/src/${package}-build")
  set(${clean_stamps} ${stamp_path}-configure ${stamp_path}-build ${stamp_path}-install ${stamp_path}-done)
  set(${nuke_stamps} ${stamp_path}-download ${stamp_path}-mkdir ${stamp_path}-patch ${stamp_path}-update
                    ${stamp_path}-update_disconnected ${stamp_path}-gitclone-lastrun.txt)
endmacro()

function(nuke_ditched_contrib_content package dir)
  get_paths(${package} build_path clean-stamps nuke-stamps)
  execute_process(COMMAND ${CMAKE_COMMAND} -E remove_directory "${build_path}")
  execute_process(COMMAND ${CMAKE_COMMAND} -E remove_directory "${dir}")
  execute_process(COMMAND ${CMAKE_COMMAND} -E remove -f ${clean-stamps} ${nuke-stamps})
endfunction()

function(add_contrib_clean_and_nuke package dir clean)
  get_paths(${package} build_path clean-stamps nuke-stamps)
  add_custom_target(clean-${package} COMMAND ${CMAKE_COMMAND} -E remove -f ${clean-stamps}
                                     COMMAND [ -e ${dir} ] && cd ${dir} && ([ -e makefile ] || [ -e Makefile ] && ${MAKE_SERIAL} ${clean}) || true
                                     COMMAND [ -e ${build_path} ] && cd ${build_path} && ([ -e makefile ] || [ -e Makefile ] && ${MAKE_SERIAL} ${clean}) || true)
  add_dependencies(distclean clean-${package})
  add_custom_target(nuke-${package} COMMAND ${CMAKE_COMMAND} -E remove -f ${nuke-stamps}
                                    COMMAND ${CMAKE_COMMAND} -E remove_directory "${build_path}"
                                    COMMAND ${CMAKE_COMMAND} -E remove_directory "${dir}")
  add_dependencies(nuke-${package} clean-${package})
  add_dependencies(nuke-contrib nuke-${package})
  add_dependencies(nuke-all nuke-${package})
endfunction()

#contrib/preload
set(name "gambit_preload")
set(dir "${CMAKE_BINARY_DIR}/contrib")
add_library(${name} SHARED "${PROJECT_SOURCE_DIR}/contrib/preload/gambit_preload.cpp")
target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/cmake/include" "${PROJECT_SOURCE_DIR}/Core/include" "${PROJECT_SOURCE_DIR}/Utils/include")
set_target_properties(${name} PROPERTIES
  ARCHIVE_OUTPUT_DIRECTORY "${dir}"
  LIBRARY_OUTPUT_DIRECTORY "${dir}"
  RUNTIME_OUTPUT_DIRECTORY "${dir}"
)
if (${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
  set(gambit_preload_LDFLAGS "-L${dir}" "-lgambit_preload")
else()
  set(gambit_preload_LDFLAGS "-L${dir}" "-Wl,--no-as-needed" "-lgambit_preload")
endif()
set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${dir}")

#contrib/slhaea
include_directories("${PROJECT_SOURCE_DIR}/contrib/slhaea/include")

#contrib/mcutils
include_directories("${PROJECT_SOURCE_DIR}/contrib/mcutils/include")

#contrib/mvautils
include_directories("${PROJECT_SOURCE_DIR}/contrib/mvautils/include/")

#contrib/heputils
include_directories("${PROJECT_SOURCE_DIR}/contrib/heputils/include")

#contrib/nlohmann
include_directories("${PROJECT_SOURCE_DIR}/contrib/nlohmann/include")

#contrib/mkpath
set(mkpath_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/contrib/mkpath/include")
include_directories("${mkpath_INCLUDE_DIR}")
add_gambit_library(mkpath OPTION OBJECT
                          SOURCES ${PROJECT_SOURCE_DIR}/contrib/mkpath/src/mkpath.c
                          HEADERS ${PROJECT_SOURCE_DIR}/contrib/mkpath/include/mkpath/mkpath.h)
set(GAMBIT_BASIC_COMMON_OBJECTS "${GAMBIT_BASIC_COMMON_OBJECTS}" $<TARGET_OBJECTS:mkpath>)
add_dependencies(contrib mkpath)

#contrib/yaml-cpp-0.6.2
set(yaml_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/contrib/yaml-cpp-0.6.2/include)
include_directories(SYSTEM "${yaml_INCLUDE_DIR}")
add_definitions(-DYAML_CPP_DLL)
add_subdirectory(${PROJECT_SOURCE_DIR}/contrib/yaml-cpp-0.6.2 EXCLUDE_FROM_ALL)

#contrib/RestFrames; include only if ColliderBit is in use, ROOT is found and WITH_RESTFRAMES=ON.
option(WITH_RESTFRAMES "Compile with RestFrames enabled" OFF)
if(NOT WITH_RESTFRAMES)
  message("${BoldCyan} X RestFrames is deactivated. Set -DWITH_RESTFRAMES=ON to activate RestFrames.${ColourReset}")
elseif(NOT ";${GAMBIT_BITS};" MATCHES ";ColliderBit;")
  message("${BoldCyan} X ColliderBit is not in use: excluding RestFrames from GAMBIT configuration.${ColourReset}")
  set(WITH_RESTFRAMES OFF)
elseif(NOT ROOT_FOUND)
  message("${BoldCyan} X Not compiling with ROOT support: excluding RestFrames from GAMBIT configuration.${ColourReset}")
  set(WITH_RESTFRAMES OFF)
endif()

set(name "restframes")
set(ver "1.0.2")
set(dir "${PROJECT_SOURCE_DIR}/contrib/RestFrames-${ver}")
if(WITH_RESTFRAMES)
  message("-- RestFrames-dependent analyses in ColliderBit will be activated.")
  message("   RestFrames v${ver} will be downloaded and installed when building GAMBIT.")
  set(EXCLUDE_RESTFRAMES FALSE)
else()
  message("   RestFrames-dependent analyses in ColliderBit will be deactivated.")
  nuke_ditched_contrib_content(${name} ${dir})
  set(EXCLUDE_RESTFRAMES TRUE)
endif()

if(NOT EXCLUDE_RESTFRAMES)
  set(RESTFRAMES_CPP "${CMAKE_C_COMPILER} -E")
  set(RESTFRAMES_CXXCPP "${CMAKE_CXX_COMPILER} -E")
  set(RESTFRAMES_LDFLAGS "-L${dir}/lib" "-lRestFrames")
  set(RESTFRAMES_INCLUDE "${dir}/inc")
  include_directories(${RESTFRAMES_INCLUDE})
  set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${dir}/lib")
  set(RESTFRAMES_CONFIG_LDFLAGS "-L${CMAKE_BINARY_DIR}/contrib -Wl,-rpath,${CMAKE_BINARY_DIR}/contrib")
  # OpenMP flags don't play nicely with clang and RestFrames' antiquated libtoolized build system.
  set(RESTFRAMES_C_FLAGS "${AUTOTOOLS_C_FLAGS}")
  set(RESTFRAMES_CXX_FLAGS "${AUTOTOOLS_CXX_FLAGS}")
  # Let the RESTFRAMES_QUIET environment variable silence RestFrames' load-time banner (used by CBS).
  set(patch "${PROJECT_SOURCE_DIR}/contrib/patches/${name}/${ver}/patch_${name}_${ver}.dif")
  if (${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
    set(RESTFRAMES_CONFIG_LIBS "${CMAKE_SHARED_LINKER_FLAGS} -lgambit_preload")
  else()
    set(RESTFRAMES_CONFIG_LIBS "${CMAKE_SHARED_LINKER_FLAGS} -Wl,--no-as-needed -lgambit_preload")
  endif()
  # A previous disabled configuration may have removed the checkout while
  # leaving Git's clone-completion stamp behind. Force a new download in that
  # case; otherwise ExternalProject skips cloning and tries to update no repo.
  if(NOT EXISTS "${dir}/.git")
    get_paths(${name} restframes_build_path restframes_clean_stamps restframes_nuke_stamps)
    file(REMOVE ${restframes_clean_stamps} ${restframes_nuke_stamps})
  endif()
  # RestFrames reuses a Git checkout; restore only the file modified by this patch.
  ExternalProject_Add(${name}
    GIT_REPOSITORY https://github.com/crogan/RestFrames
    GIT_TAG v${ver}
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR ${dir}
    BUILD_IN_SOURCE 1
    PATCH_COMMAND git checkout HEAD -- src/RFBase.cc
          COMMAND patch --batch --forward -p1 -i "${patch}"
    CONFIGURE_COMMAND ./configure -prefix=${dir} CC=${CMAKE_C_COMPILER} CFLAGS=${RESTFRAMES_C_FLAGS} CPP=${RESTFRAMES_CPP} CXX=${CMAKE_CXX_COMPILER} CXXFLAGS=${RESTFRAMES_CXX_FLAGS} CXXCPP=${RESTFRAMES_CXXCPP} LDFLAGS=${RESTFRAMES_CONFIG_LDFLAGS} LIBS=${RESTFRAMES_CONFIG_LIBS}
              COMMAND sed ${dashi} -e "s|.(ROOTAUXCXXFLAGS) .(ROOTCXXFLAGS)||" src/Makefile
    BUILD_COMMAND ${MAKE_PARALLEL}
    INSTALL_COMMAND ${MAKE_PARALLEL} install
    )
  # Force the preload library to come before RestFrames
  add_dependencies(${name} gambit_preload)
  # Add install name tool step for OSX
  add_install_name_tool_step(${name} ${dir}/lib libRestFrames.dylib)
  # Add clean-restframes and nuke-restframes
  add_contrib_clean_and_nuke(${name} ${dir} distclean)
endif()

#contrib/LHEF
set(LHEF_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/contrib/LHEF")
include_directories("${LHEF_INCLUDE_DIR}")

#contrib/HepMC3; include only if ColliderBit is in use.
if(";${GAMBIT_BITS};" MATCHES ";ColliderBit;")
  message("   ColliderBit included, so HepMC is included too")
  set(WITH_HEPMC ON)
else()
  set(WITH_HEPMC OFF)
  message("${BoldCyan} X ColliderBit is not in use: excluding HepMC from GAMBIT configuration.${ColourReset}")
endif()

set(name "hepmc")
set(ver "3.2.5")
set(HEPMC_PATH "${PROJECT_SOURCE_DIR}/contrib/HepMC3-${ver}")
if(WITH_HEPMC)
  message("-- HepMC-dependent functions in ColliderBit will be activated.")
  message("   HepMC v${ver} will be downloaded and installed when building GAMBIT.")
  message("   Backends depending on HepMC will be enabled.")
  if(HAVE_PYBIND11)
    message("   ColliderBit Solo (CBS) will be activated.")
  endif()
  if(NOT ROOT_FOUND)
    message("   No ROOT found, ROOT-IO in HepMC will be deactivated.")
    set(HEPMC3_ROOTIO OFF)
  else()
    set(HEPMC3_ROOTIO ON)
  endif()
  set(EXCLUDE_HEPMC FALSE)
else()
  message("   HepMC-dependent functions in ColliderBit will be deactivated.")
  message("   ColliderBit Solo (CBS) will be deactivated.")
  message("   Backends depending on HepMC (e.g. Pythia and Rivet) will be disabled.")
  nuke_ditched_contrib_content(${name} ${HEPMC_PATH})
  set(EXCLUDE_HEPMC TRUE)
endif()

if(NOT EXCLUDE_HEPMC)
  set(lib "HepMC3")
  set(md5 "d3079a7ffcc926b34c5ad2868ed6d8f0")
  set(dl "https://github.com/GambitBSM/archived_backends/raw/refs/heads/main/hepmc_3.2.5.tar.gz")
  set(patch "${PROJECT_SOURCE_DIR}/contrib/patches/hepmc/${ver}/patch_hepmc_${ver}.dif")
  include_directories("${HEPMC_PATH}/local/include")

  set(HEPMC_LDFLAGS "-L${HEPMC_PATH}/local/lib" "-l${lib}")
  set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${HEPMC_PATH}/local/lib")
  set(HEPMC_CXX_FLAGS "${BACKEND_CXX_FLAGS}")

  # Silence some compiler warnings coming from HepMC
  set_compiler_warning("no-unused-parameter" HEPMC_CXX_FLAGS)
  set_compiler_warning("no-deprecated-copy" HEPMC_CXX_FLAGS)
  set_compiler_warning("no-sign-compare" HEPMC_CXX_FLAGS)

  # Determine the C++ standard to use for HepMC3 (use ROOT's if available, otherwise default to 11)
  if(NOT EXCLUDE_ROOT)
    set(HEPMC3_STD "${ROOT_STD}")
  else()
    set(HEPMC3_STD 11)
  endif()

  # HepMC3's project() enables C as well as C++, so pass both compilers
  ExternalProject_Add(${name}
    DOWNLOAD_COMMAND ""
    SOURCE_DIR ${HEPMC_PATH}
    PATCH_COMMAND patch --batch --forward -p1 -i "${patch}"
    CMAKE_COMMAND ${CMAKE_COMMAND} ..
    CMAKE_ARGS -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER} -DCMAKE_CXX_FLAGS=${HEPMC_CXX_FLAGS} -DHEPMC3_CXX_STANDARD=${HEPMC3_STD} -DHEPMC3_ENABLE_ROOTIO=${HEPMC3_ROOTIO} -DCMAKE_INSTALL_PREFIX=${HEPMC_PATH}/local -DCMAKE_INSTALL_LIBDIR=${HEPMC_PATH}/local/lib -DHEPMC3_ENABLE_PYTHON=OFF -DHEPMC3_ENABLE_SEARCH=ON -DHEPMC3_BUILD_STATIC_LIBS=OFF -DCMAKE_POLICY_VERSION_MINIMUM=${CMAKE_POLICY_VERSION_MINIMUM}
    BUILD_COMMAND ${MAKE_PARALLEL} ${lib}
    INSTALL_COMMAND ${CMAKE_INSTALL_COMMAND}
    )

  # Recreate sources before patching, including when the patch changes.
  # An unchanged build retains the prepared sources and installed library.
  ExternalProject_Add_Step(${name} prepare_source
    COMMAND ${CMAKE_COMMAND} -E remove_directory "<SOURCE_DIR>"
    COMMAND ${CMAKE_COMMAND} -E remove_directory "<BINARY_DIR>"
    COMMAND ${CMAKE_COMMAND} -E make_directory "<SOURCE_DIR>" "<BINARY_DIR>"
    COMMAND ${DL_CONTRIB} ${dl} ${md5} ${HEPMC_PATH} ${name} ${ver}
    DEPENDEES update
    DEPENDERS patch
    DEPENDS "${patch}"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Preparing pristine HepMC ${ver} sources"
    )

  # Add clean-hepmc and nuke-hepmc
  add_contrib_clean_and_nuke(${name} ${HEPMC_PATH} clean)
endif()

# contrib/onnxruntime
option(WITH_ONNXRUNTIME "Compile with ONNX Runtime enabled" OFF)
if (WITH_ONNXRUNTIME)
  message("   Using ONNX Runtime - Onnx dependent colliderbit analyses will be included")
  set (EXCLUDE_ONNXRUNTIME FALSE)
else ()
  message("   Not using ONNX Runtime - ONNX dependent colliderbit analyses will be excluded")
  set(EXCLUDE_ONNXRUNTIME TRUE)
endif()

set(name onnxruntime)
set(ver 1.14.1)
set(dir ${PROJECT_SOURCE_DIR}/contrib/${name}-${ver})
if (NOT EXCLUDE_ONNXRUNTIME)
  set(lib onnxruntime)
  if(${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
    set(dl "https://github.com/microsoft/onnxruntime/releases/download/v1.14.1/onnxruntime-osx-universal2-${ver}.tgz")
    set(md5 9725836c49deb09fc352a57dc8a1b806)
  else ()
    set(dl "https://github.com/microsoft/onnxruntime/releases/download/v1.14.1/onnxruntime-linux-x64-${ver}.tgz")
    set(md5 9a3b855e2b22ace4ab110cec10b38b74)
  endif()
  include_directories(${dir}/include)
  set(ONNXRUNTIME_PATH "${dir}")
  set(ONNXRUNTIME_LIB "${dir}/lib")
  set(ONNXRUNTIME_LDFLAGS "-L${ONNXRUNTIME_LIB}" "-l${lib}")

  ExternalProject_Add(${name}
    DOWNLOAD_COMMAND ${DL_CONTRIB} ${dl} ${md5} ${dir} ${name} ${ver}
    SOURCE_DIR ${dir}
    CONFIGURE_COMMAND ""
    BUILD_COMMAND ""
    INSTALL_COMMAND ""
  )
  add_contrib_clean_and_nuke(${name} ${dir} clean)
  set(MODULE_DEPENDENCIES ${MODULE_DEPENDENCIES} ${name})
  set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${ONNXRUNTIME_LIB}")
endif()

#contrib/YODA; include if ColliderBit is in, don't otherwise
if(";${GAMBIT_BITS};" MATCHES ";ColliderBit;")
  message("   ColliderBit included, so YODA is included too")
  set(WITH_YODA ON)
else()
  set(WITH_YODA OFF)
  message("${BoldCyan} X ColliderBit is not in use: excluding YODA from GAMBIT configuration.${ColourReset}")
endif()

set(name "yoda")
set(ver "2.1.0")
set(dir "${PROJECT_SOURCE_DIR}/contrib/YODA-${ver}")
if(WITH_YODA)
  message("-- YODA-dependent functions in ColliderBit will be activated.")
  message("   Backends depending on YODA will be enabled.")
  set(EXCLUDE_YODA FALSE)
else()
  message("   YODA-dependent functions in ColliderBit will be deactivated.")
  message("   Backends depending on Yoda (e.g. Rivet, Contur) will de disabled.")
  nuke_ditched_contrib_content(${name} ${dir})
  set(EXCLUDE_YODA TRUE)
endif()

if(NOT EXCLUDE_YODA)
  set(lib "YODA")
  set(dl "https://github.com/GambitBSM/archived_backends/raw/refs/heads/main/YODA-2.1.0.tar.gz")
  set(md5 "87da674a8e8127b54c408d1b465bf5f7")
  include_directories("${dir}/include")
  set(YODA_PATH "${dir}")
  set(YODA_LIB "${dir}/local/lib")
  set(YODA_LDFLAGS "-L${YODA_LIB}" "-l${lib}")

  # OpenMP flags do not play nicely with clang and YODA's libtool link step.
  set(YODA_C_FLAGS "${AUTOTOOLS_C_FLAGS}")
  set(YODA_CXX_FLAGS "${AUTOTOOLS_CXX_FLAGS} -O3")
  #set(YODA_CXX_FLAGS "${BACKEND_CXX_FLAGS} -O3" )
  set_compiler_warning("no-unused-parameter" YODA_CXX_FLAGS)
  set_compiler_warning("no-deprecated-copy" YODA_CXX_FLAGS)
  set_compiler_warning("no-implicit-fallthrough" YODA_CXX_FLAGS)
  set(YODA_PY_PATH "${dir}/local/lib/python${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}/site-packages")
  #TODO (TP Dec 23): Bodge to cover different forms of python install: would be good to be able to autodetect
  set(YODA_ALT_PY_PATH "${dir}/local/lib/python${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}/dist-packages")
  set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${YODA_LIB}")
  # Let YODA's configure accept the semicolon-separated library list reported by HDF5 2.x
  set(patch "${PROJECT_SOURCE_DIR}/contrib/patches/${name}/${ver}/patch_${name}_${ver}.dif")
  # If cython is not installed disable the python extension
  gambit_find_python_module(cython)
  if(PY_cython_FOUND)
    set(pyext yes)
    message("   Backends depending on YODA's python extension will be enabled.")
  else()
    set(pyext no)
    message("   Backends depending on YODA's python extension (e.g. Contur) will be disabled.")
  endif()
  # Set LDFLAGS for MacOS to find libz
  if(${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
    set(YODA_CONFIG_LDFLAGS "-L${CMAKE_OSX_SYSROOT}/usr/lib")
  else()
    set(YODA_CONFIG_LDFLAGS "")
  endif()
  if(OpenMP_omp_LIBRARY)
    get_filename_component(YODA_OPENMP_LIBDIR "${OpenMP_omp_LIBRARY}" DIRECTORY)
    set(YODA_CONFIG_LDFLAGS "${YODA_CONFIG_LDFLAGS} -L${YODA_OPENMP_LIBDIR} -Wl,-rpath,${YODA_OPENMP_LIBDIR}")
  endif()
  # Patch the freshly extracted archive files during the download step.
  ExternalProject_Add(${name}
    DOWNLOAD_COMMAND ${DL_CONTRIB} ${dl} ${md5} ${dir} ${name} ${ver}
             COMMAND ${CMAKE_COMMAND} -E chdir "<SOURCE_DIR>" patch --batch --forward -p1 -i "${patch}"
             # Re-extraction replaces declarations.pxd but can leave the Cython template stamp behind.
             COMMAND ${CMAKE_COMMAND} -E remove -f "<SOURCE_DIR>/pyext/yoda/.made_pyx_templates"
    SOURCE_DIR ${dir}
    BUILD_IN_SOURCE 1
    PATCH_COMMAND ""
    CONFIGURE_COMMAND ${YODA_PATH}/configure CC=${CMAKE_C_COMPILER} CXX=${CMAKE_CXX_COMPILER} CFLAGS=${YODA_C_FLAGS} CXXFLAGS=${YODA_CXX_FLAGS} LDFLAGS=${YODA_CONFIG_LDFLAGS} PYTHON=${Python3_EXECUTABLE} --prefix=${dir}/local --enable-static --enable-pyext=${pyext}
    BUILD_COMMAND ${MAKE_PARALLEL} CC="${CMAKE_C_COMPILER}" CXX="${CMAKE_CXX_COMPILER}"
    INSTALL_COMMAND ${MAKE_INSTALL_PARALLEL}
  )
  add_contrib_clean_and_nuke(${name} ${dir} clean)
endif()

#contrib/fjcore-3.2.0
# TODO: Temporarily comment while fastjet is a contrib, as there are class name clashes. HEPUtils can automatically switch to use fastjet if the flag -DFJCORE is not set
#set(fjcore_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/contrib/fjcore-3.2.0")
#include_directories("${fjcore_INCLUDE_DIR}")
#add_definitions(-DFJCORE)
#add_definitions(-DFJNS=gambit::fjcore)
#add_gambit_library(fjcore OPTION OBJECT
#                          SOURCES ${PROJECT_SOURCE_DIR}/contrib/fjcore-3.2.0/fjcore.cc
#                          HEADERS ${PROJECT_SOURCE_DIR}/contrib/fjcore-3.2.0/fjcore.hh)
#set(GAMBIT_BASIC_COMMON_OBJECTS "${GAMBIT_BASIC_COMMON_OBJECTS}" $<TARGET_OBJECTS:fjcore>)

#contrib/fastjet-3.5.3; include only if ColliderBit is in use.
if(";${GAMBIT_BITS};" MATCHES ";ColliderBit;")
  message("   ColliderBit included, include fastjet too")
  set(EXCLUDE_FASTJET FALSE)
  set(name "fastjet")
  set(ver "3.5.3")
  set(dl "https://fastjet.fr/repo/fastjet-${ver}.tar.gz")
  set(md5 "ba89ba3f34bd93aea8ba39651b0cbeb3")
  set(fastjet_path "${PROJECT_SOURCE_DIR}/contrib/fastjet-${ver}")
  set(fastjet_DIR "${fastjet_path}/local")
  include_directories("${fastjet_DIR}/include")
  set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${fastjet_DIR}/lib")
  set(fastjet_LDFLAGS "-L${fastjet_DIR}/lib" "-lfastjettools" "-lfastjet"
                     "-lfastjetplugins" "-lsiscone_spherical" "-lsiscone")
  # OpenMP flags don't play nicely with clang and FastJet's libtoolized build system.
  set(FASTJET_C_FLAGS "${AUTOTOOLS_C_FLAGS}")
  set(FASTJET_CXX_FLAGS "${AUTOTOOLS_CXX_FLAGS}")
  set_compiler_warning("no-deprecated-declarations" FASTJET_CXX_FLAGS)
  set_compiler_warning("no-deprecated-copy" FASTJET_CXX_FLAGS)
  # Newer libc++ no longer includes <algorithm> transitively; FastJet and fjcontrib need it.
  set(FASTJET_CXX_FLAGS "${FASTJET_CXX_FLAGS} -include algorithm")
  set(FASTJET_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${NO_FIXUP_CHAINS}")
  # Rivet 4 needs the C++ plugins
  ExternalProject_Add(${name}
    DOWNLOAD_COMMAND ${DL_CONTRIB} ${dl} ${md5} ${fastjet_path} ${name} ${ver}
    SOURCE_DIR ${fastjet_path}
    BUILD_IN_SOURCE 1
    CONFIGURE_COMMAND ./configure FC=${CMAKE_Fortran_COMPILER} FCFLAGS=${BACKEND_Fortran_FLAGS} FFLAGS=${BACKEND_Fortran_FLAGS} CC=${CMAKE_C_COMPILER} CFLAGS=${FASTJET_C_FLAGS} CXX=${CMAKE_CXX_COMPILER} CXXFLAGS=${FASTJET_CXX_FLAGS} LIBS=${FASTJET_LINKER_FLAGS} --prefix=${fastjet_DIR} --enable-silent-rules --enable-shared --disable-auto-ptr --enable-allcxxplugins
    BUILD_COMMAND ${MAKE_PARALLEL}
    INSTALL_COMMAND ${MAKE_INSTALL_PARALLEL}
  )
  add_contrib_clean_and_nuke(${name} ${fastjet_path} clean)
else()
  message("${BoldCyan} X ColliderBit is not in use: excluding fastjet from GAMBIT configuration.${ColourReset}")
  set(EXCLUDE_FASTJET TRUE)
endif()

#contrib/fjcontrib-1.105; include only if ColliderBit is in use.
if(";${GAMBIT_BITS};" MATCHES ";ColliderBit;")
  message("   ColliderBit included, include fjcontrib too")
  set(EXCLUDE_FJCONTRIB FALSE)
  set(name "fjcontrib")
  set(ver "1.105")
  set(dl "https://fastjet.fr/contrib/downloads/fjcontrib-${ver}.tar.gz")
  set(md5 "6b888ad192c1ed1285448d68b670808c")
  set(fjcontrib_path "${PROJECT_SOURCE_DIR}/contrib/fjcontrib-${ver}")
  # Link the fjcontrib libraries needed by ColliderBit analyses
  # RecursiveTools provides SoftDrop and related jet grooming tools
  # Add other libraries here as needed (e.g., -lNsubjettiness -lConstituentSubtractor)
  set(fjcontrib_LDFLAGS "-L${fastjet_DIR}/lib" "-lfastjetcontribfragile"
                      "-lRecursiveTools" "-lEnergyCorrelator" "-lVariableR")
  set(FJCONTRIB_FRAGILE_CXX_FLAGS "${FASTJET_CXX_FLAGS}")
  if(${CMAKE_SYSTEM_NAME} MATCHES "Darwin")
    set(FJCONTRIB_FRAGILE_CXX_FLAGS "${FJCONTRIB_FRAGILE_CXX_FLAGS} -Wl,-headerpad_max_install_names")
  endif()
  ExternalProject_Add(${name}
    DEPENDS fastjet
    DOWNLOAD_COMMAND ${DL_CONTRIB} ${dl} ${md5} ${fjcontrib_path} ${name} ${ver}
    SOURCE_DIR ${fjcontrib_path}
    BUILD_IN_SOURCE 1
    CONFIGURE_COMMAND ./configure CXX=${CMAKE_CXX_COMPILER} CXXFLAGS=${FASTJET_CXX_FLAGS} --fastjet-config=${fastjet_DIR}/bin/fastjet-config --prefix=${fastjet_DIR} --only=Nsubjettiness,RecursiveTools,LundPlane,EnergyCorrelator,VariableR
    BUILD_COMMAND ${MAKE_PARALLEL} CXX="${CMAKE_CXX_COMPILER}"
    INSTALL_COMMAND ${MAKE_INSTALL_PARALLEL} CXX="${CMAKE_CXX_COMPILER}"
            COMMAND ${MAKE_PARALLEL} fragile-shared-install CXX="${CMAKE_CXX_COMPILER}" CXXFLAGS=${FJCONTRIB_FRAGILE_CXX_FLAGS}
  )
  add_contrib_clean_and_nuke(${name} ${fjcontrib_path} clean)
  set(MODULE_DEPENDENCIES ${MODULE_DEPENDENCIES} ${name})

  # Nsubjettiness is compiled into GAMBIT from the fjcontrib sources, which only exist after the download step
  set(fjcontrib_nsubjettiness_dir "${fjcontrib_path}/Nsubjettiness")
  set(fjcontrib_nsubjettiness_sources
      ${fjcontrib_nsubjettiness_dir}/AxesDefinition.cc
      ${fjcontrib_nsubjettiness_dir}/MeasureDefinition.cc
      ${fjcontrib_nsubjettiness_dir}/ExtraRecombiners.cc
      ${fjcontrib_nsubjettiness_dir}/TauComponents.cc
      ${fjcontrib_nsubjettiness_dir}/Njettiness.cc
      ${fjcontrib_nsubjettiness_dir}/Nsubjettiness.cc)
  set_source_files_properties(${fjcontrib_nsubjettiness_sources} PROPERTIES GENERATED TRUE)
  add_gambit_library(fjcontrib_nsubjettiness OPTION OBJECT
                            SOURCES ${fjcontrib_nsubjettiness_sources})
  add_dependencies(fjcontrib_nsubjettiness fastjet fjcontrib)
  set(GAMBIT_BASIC_COMMON_OBJECTS "${GAMBIT_BASIC_COMMON_OBJECTS}" $<TARGET_OBJECTS:fjcontrib_nsubjettiness>)
  add_dependencies(contrib fjcontrib_nsubjettiness)
else()
  message("${BoldCyan} X ColliderBit is not in use: excluding fjcontrib from GAMBIT configuration.${ColourReset}")
  set(EXCLUDE_FJCONTRIB TRUE)
endif()

#contrib/multimin
set(multimin_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/contrib/multimin/include")
include_directories("${multimin_INCLUDE_DIR}")
add_gambit_library(multimin OPTION OBJECT
                          SOURCES ${PROJECT_SOURCE_DIR}/contrib/multimin/src/multimin.cpp
                          HEADERS ${PROJECT_SOURCE_DIR}/contrib/multimin/include/multimin/multimin.hpp)
set(GAMBIT_BASIC_COMMON_OBJECTS "${GAMBIT_BASIC_COMMON_OBJECTS}" $<TARGET_OBJECTS:multimin>)
add_dependencies(contrib multimin)

#contrib/METSignificance
# requires fastjet, and so should not be built without this
if (NOT EXCLUDE_FASTJET)
  set(METSignificance_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/contrib/METSignificance/include")
  include_directories("${METSignificance_INCLUDE_DIR}")
  add_gambit_library(METSignificance OPTION OBJECT
                            SOURCES ${PROJECT_SOURCE_DIR}/contrib/METSignificance/src/METSignificance.cpp
                            HEADERS ${PROJECT_SOURCE_DIR}/contrib/METSignificance/include/METSignificance/METSignificance.hpp)
  add_dependencies(METSignificance fastjet)
  if (NOT EXCLUDE_FJCONTRIB)
    add_dependencies(METSignificance fjcontrib)
  endif()
  set(GAMBIT_BASIC_COMMON_OBJECTS "${GAMBIT_BASIC_COMMON_OBJECTS}" $<TARGET_OBJECTS:METSignificance>)
  add_dependencies(contrib METSignificance)
endif()

#contrib/MassSpectra; include only if SpecBit is in use and if
#BUILD_FS_MODELS is set to something other than "" or "None" or "none"
set (FS_DIR "${PROJECT_SOURCE_DIR}/contrib/MassSpectra/flexiblesusy")
# Set the models (spectrum generators) existing in flexiblesusy (could autogen this, but that would build some things we don't need).
# Doing this out here so that we can use them in messages even when FS is excluded
set(ALL_FS_MODELS MDM CMSSM MSSM MSSMatMGUT MSSM_mAmu MSSMatMSUSY_mAmu MSSMatMGUT_mAmu MSSMEFTHiggs MSSMEFTHiggs_mAmu MSSMatMSUSYEFTHiggs_mAmu MSSMatMGUTEFTHiggs MSSMatMGUTEFTHiggs_mAmu ScalarSingletDM_Z3 ScalarSingletDM_Z2)
if(";${GAMBIT_BITS};" MATCHES ";SpecBit;")
  set (EXCLUDE_FLEXIBLESUSY FALSE)

  # Always use -O2 for flexiblesusy to ensure fast spectrum generation.
  set(FS_CXX_FLAGS "${BACKEND_CXX_FLAGS}")
  set(FS_Fortran_FLAGS "${BACKEND_Fortran_FLAGS}")
  if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(FS_CXX_FLAGS "${FS_CXX_FLAGS} -O2")
    set(FS_Fortran_FLAGS "${FS_Fortran_FLAGS} -O2")
  endif()

  # Determine compiler libraries needed by flexiblesusy.
  if(CMAKE_Fortran_COMPILER MATCHES "gfortran*")
    # External C++ link steps need the full path to the gfortran runtime library.
    execute_process(COMMAND "${CMAKE_Fortran_COMPILER}" "-print-file-name=libgfortran${CMAKE_SHARED_LIBRARY_SUFFIX}"
                    OUTPUT_VARIABLE GFORTRAN_LIBRARY OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT EXISTS "${GFORTRAN_LIBRARY}")
      message(FATAL_ERROR "Could not find libgfortran.")
    endif()
    message(STATUS "Found libgfortran at ${GFORTRAN_LIBRARY}.")
    set(flexiblesusy_compilerlibs "${GFORTRAN_LIBRARY} -lm")
  elseif(CMAKE_Fortran_COMPILER MATCHES "g77" OR CMAKE_Fortran_COMPILER MATCHES "f77")
    set(flexiblesusy_compilerlibs "-lg2c -lm")
  elseif(CMAKE_Fortran_COMPILER MATCHES "ifort")
    set(flexiblesusy_compilerlibs "-lifcore -limf -ldl -lintlc -lsvml")
  endif()
  set(flexiblesusy_LDFLAGS ${flexiblesusy_LDFLAGS} ${flexiblesusy_compilerlibs})

  # Silence the deprecated-declarations warnings coming from Eigen3
  set_compiler_warning("no-deprecated-declarations" FS_CXX_FLAGS)
  set_compiler_warning("no-deprecated-copy" FS_CXX_FLAGS)

  # Silence the mass of compiler warnings coming from FlexibleSUSY
  set_compiler_warning("no-unused-parameter" FS_CXX_FLAGS)
  set_compiler_warning("no-unused-variable" FS_CXX_FLAGS)
  set_compiler_warning("no-unused-private-field" FS_CXX_FLAGS)
  set_compiler_warning("no-unused-lambda-capture" FS_CXX_FLAGS)
  set_compiler_warning("no-missing-field-initializers" FS_CXX_FLAGS)
  set_compiler_warning("no-sign-compare" FS_CXX_FLAGS)
  set_compiler_warning("no-mismatched-tags" FS_CXX_FLAGS)
  set_compiler_warning("no-unneeded-internal-declaration" FS_CXX_FLAGS)

  # Construct the command to create the shared library
  set(FS_SO_LINK_COMMAND "${CMAKE_CXX_COMPILER} ${CMAKE_SHARED_LINKER_FLAGS} ${CMAKE_SHARED_LIBRARY_CREATE_CXX_FLAGS} -o")

  # FlexibleSUSY configure options
  set(FS_OPTIONS ${FS_OPTIONS}
       --with-cxx=${CMAKE_CXX_COMPILER}
       --with-cxxflags=${FS_CXX_FLAGS}
       --with-shared-ldflags=${OpenMP_CXX_FLAGS}
       --with-fc=${CMAKE_Fortran_COMPILER}
       --with-fflags=${FS_Fortran_FLAGS}
       --with-eigen-incdir=${EIGEN3_INCLUDE_DIR}
       --with-boost-libdir=${Boost_LIBRARY_DIR}
       --with-boost-incdir=${Boost_INCLUDE_DIR}
       --with-lapack-libs=${LAPACK_LINKLIBS}
       --with-blas-libs=${LAPACK_LINKLIBS}
       --disable-librarylink
       --enable-shared-libs
       --with-shared-lib-ext=.so
       --with-shared-lib-cmd=${FS_SO_LINK_COMMAND}
       --with-gsl-config=${GSL_CONFIG_EXECUTABLE}
      #--enable-verbose flag causes verbose output at runtime as well. Maybe set it dynamically somehow in future.
     )

  # Check for command line instructions to build ALL models
  if(   ";${BUILD_FS_MODELS};" MATCHES ";ALL;"
     OR ";${BUILD_FS_MODELS};" MATCHES ";All;"
     OR ";${BUILD_FS_MODELS};" MATCHES ";all;"
    )
    set(BUILD_FS_MODELS ${ALL_FS_MODELS})
  elseif(";${BUILD_FS_MODELS};" MATCHES ";None;"
      OR ";${BUILD_FS_MODELS};" MATCHES ";none;"
      OR ";${BUILD_FS_MODELS};" MATCHES ";;"
      )
    set(BUILD_FS_MODELS "")
  endif()

  set(EXCLUDED_FS_MODELS "")

  # Check that all the models the user asked for are in fact valid models
  foreach(MODELNAME ${BUILD_FS_MODELS})
    if(";${ALL_FS_MODELS};" MATCHES ";${MODELNAME};")
      # everything ok
    else()
      message(FATAL_ERROR "Configuring FlexibleSUSY failed. You asked for a model which is not known to GAMBIT! (saw request for ${MODELNAME} via -D BUILD_FS_MODELS=<list> flag).\n The models currently known to GAMBIT are as follows, please make sure your list of choices comes from this list, separated by semicolons: ${ALL_FS_MODELS}")
    endif()
  endforeach()

  # Loop through ALL_FS_MODELS and define C preprocessor tokens which tell us which ones have and haven't been built, so that we can check what models are available within the code.
  foreach(MODELNAME ${ALL_FS_MODELS})
    if(";${BUILD_FS_MODELS};" MATCHES ";${MODELNAME};")
      add_definitions(-DFS_MODEL_${MODELNAME}_IS_BUILT=1) # i.e. it IS available
    else()
      add_definitions(-DFS_MODEL_${MODELNAME}_IS_BUILT=0) # this model is turned off
      list(APPEND EXCLUDED_FS_MODELS ${MODELNAME})
    endif()
  endforeach()

  # Explain how to build each of the flexiblesusy spectrum generators we need.
  string (REPLACE ";" "," BUILD_FS_MODELS_COMMAS "${BUILD_FS_MODELS}")
  string (REPLACE ";" "," EXCLUDED_FS_MODELS_COMMAS "${EXCLUDED_FS_MODELS}")
  set(config_command ./configure ${FS_OPTIONS} --with-models=${BUILD_FS_MODELS_COMMAS})

  # Add FlexibleSUSY as an external project
  ExternalProject_Add(flexiblesusy
    SOURCE_DIR ${FS_DIR}
    BUILD_IN_SOURCE 1
    CONFIGURE_COMMAND ${config_command}
    BUILD_COMMAND $(MAKE) alllib
    INSTALL_COMMAND ""
  )

  # Add clean info
  set(rmstring "${CMAKE_BINARY_DIR}/flexiblesusy-prefix/src/flexiblesusy-stamp/flexiblesusy")
  add_custom_target(clean-flexiblesusy COMMAND ${CMAKE_COMMAND} -E remove -f ${rmstring}-configure ${rmstring}-build ${rmstring}-install ${rmstring}-done
                                       COMMAND [ -e ${FS_DIR} ] && cd ${FS_DIR} && ([ -e makefile ] || [ -e Makefile ] && ${MAKE_SERIAL} clean) || true)
  add_custom_target(distclean-flexiblesusy COMMAND cd ${FS_DIR} && ([ -e makefile ] || [ -e Makefile ] && ${MAKE_SERIAL} distclean) || true)
  add_custom_target(nuke-flexiblesusy)
  add_dependencies(distclean-flexiblesusy clean-flexiblesusy)
  add_dependencies(nuke-flexiblesusy distclean-flexiblesusy)
  add_dependencies(distclean distclean-flexiblesusy)
  add_dependencies(nuke-all nuke-flexiblesusy)

  # Set linking commands.  Link order matters! The core flexiblesusy libraries need to come after the model libraries but before the other link flags.
  set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${FS_DIR}/src")
  set(flexiblesusy_LDFLAGS "-L${FS_DIR}/src -lflexisusy ${flexiblesusy_LDFLAGS}")
  add_install_name_tool_step(flexiblesusy ${FS_DIR}/src libflexisusy.so)
  foreach(_MODEL ${BUILD_FS_MODELS})
    set(CMAKE_INSTALL_RPATH "${CMAKE_INSTALL_RPATH};${FS_DIR}/models/${_MODEL}")
    set(flexiblesusy_LDFLAGS "-L${FS_DIR}/models/${_MODEL} -l${_MODEL} ${flexiblesusy_LDFLAGS}")
    add_install_name_tool_step(flexiblesusy ${FS_DIR}/models/${_MODEL} lib${_MODEL}.so)
  endforeach()

  # Strip out leading and trailing whitespace
  string(STRIP "${flexiblesusy_LDFLAGS}" flexiblesusy_LDFLAGS)

  # Set up include paths
  include_directories("${FS_DIR}/..")
  include_directories("${FS_DIR}/src")
  include_directories("${FS_DIR}/config")
  include_directories("${FS_DIR}/slhaea")
  # Dig through flexiblesusy "models" directory and add all subdirectories to the include list
  # (these contain the headers for the generated spectrum generators)
  foreach(_MODEL ${BUILD_FS_MODELS})
    include_directories("${FS_DIR}/models/${_MODEL}")
  endforeach()

  # Configure now, serially, to prevent parallel build issues.
  if(NOT "${BUILD_FS_MODELS}" STREQUAL "")
      message("${Yellow}-- Configuring FlexibleSUSY for models: ${BoldYellow}${BUILD_FS_MODELS_COMMAS}${ColourReset}")
      if (NOT "${EXCLUDED_FS_MODELS_COMMAS}" STREQUAL "")
          message("${BoldCyan}   Switching OFF FlexibleSUSY support for models: ${EXCLUDED_FS_MODELS_COMMAS}${ColourReset}")
      endif()
  else()
      message("${BoldCyan} X Switching OFF FlexibleSUSY support for ALL models.${ColourReset}")
      message("   If you want to activate support for any model(s) please list them in the cmake flag -DBUILD_FS_MODELS=<list> as a semi-colon separated list.")
      message("   Buildable models are: ${ALL_FS_MODELS}")
      message("   To build ALL models use ALL, All, or all.")
      message("   To build NO models use None or none.")
  endif()
  #message("${Yellow}-- Using configure command \n${config_command}${output}${ColourReset}" )
  execute_process(COMMAND ${config_command}
                  WORKING_DIRECTORY ${FS_DIR}
                  RESULT_VARIABLE result
                  OUTPUT_VARIABLE output
                 )
  if (NOT "${result}" STREQUAL "0")
     message("${BoldRed}-- Configuring FlexibleSUSY failed.  Here's what I tried to do:\n${config_command}\n${output}${ColourReset}" )
     message(FATAL_ERROR "Configuring FlexibleSUSY failed." )
  endif()
  execute_process(COMMAND ${CMAKE_COMMAND} -E touch ${rmstring}-configure)
  message("${Yellow}-- Configuring FlexibleSUSY - done.${ColourReset}")

else()

  set (EXCLUDE_FLEXIBLESUSY TRUE)

endif()



# If ColliderBit is in use, set various dependencies
if(";${GAMBIT_BITS};" MATCHES ";ColliderBit;")
  # If RestFrames is in use, make it a dependency of contrib
  if(NOT EXCLUDE_RESTFRAMES)
    add_dependencies(contrib restframes)
  endif()
  # ONNX headers are fetched at build time; ColliderBit must not compile first.
  if(NOT EXCLUDE_ONNXRUNTIME)
    add_dependencies(contrib onnxruntime)
  endif()
  # contrib depends on HepMC
  if(EXCLUDE_HEPMC)
    message(FATAL_ERROR "\nColliderBit needs HepMC3. Either use -DWITH_HEPMC=ON or ditch ColliderBit with -Ditch=\"ColliderBit\".")
  endif()
  add_dependencies(contrib hepmc)
  # contrib depends on YODA
  if(EXCLUDE_YODA)
    message(FATAL_ERROR "\nColliderBit needs YODA. Either use -DWITH_YODA=ON or ditch ColliderBit with -Ditch=\"ColliderBit\".")
  endif()
  add_dependencies(contrib yoda)
  
  # fastjet and fjcontrib are dependencies of using ColliderBit
  add_dependencies(contrib fastjet)
  add_dependencies(contrib fjcontrib)
endif()
