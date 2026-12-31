CMAKE_MINIMUM_REQUIRED(VERSION 3.24)

PROJECT (VSP)

# Use this to see the command that CMake is using to build code
#SET(CMAKE_VERBOSE_MAKEFILE   ON  CACHE BOOL "" FORCE)

# add the OpenVSP specific cmake files to module path
set(CMAKE_MODULE_PATH ${VSP_SOURCE_DIR}/cmake ${CMAKE_MODULE_PATH})

INCLUDE( VSP_Version )

MESSAGE( STATUS "CMake version: ${CMAKE_VERSION}" )

SET( CMAKE_CXX_STANDARD 17 )

IF(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "amd64")
  SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC")
  SET(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC")
ENDIF()

IF( VSP_LIBRARY_PATH )
	INCLUDE( ${VSP_LIBRARY_PATH}/VSP_Libraries_Config.cmake )
ENDIF( VSP_LIBRARY_PATH )

IF(WIN32)
    # _USE_MATH_DEFINES is what makes math.h declare M_PI and its neighbours on MSVC, and it
    # has to be set before the first include of math.h anywhere in a translation unit.  A
    # header cannot arrange that for itself: math.h has an include guard, so if anything
    # earlier in the unit pulled it in already, a later define arrives too late and the
    # #include is a no-op.  On the command line it is in force before the first token of
    # every unit, which is the only place the guarantee holds.  Same species as NOMINMAX
    # beside it.
    ADD_DEFINITIONS(/D _CRT_SECURE_NO_WARNINGS /D "NOMINMAX" /D _USE_MATH_DEFINES /MP )
ENDIF(WIN32)

IF(WIN32)
  SET( WINSOCK_LIBRARIES
    wsock32
    ws2_32
  )
ELSE()
  SET( WINSOCK_LIBRARIES )
ENDIF()

INCLUDE( Today )
TODAY( VSPDATE )

FIND_PACKAGE( Doxygen )
IF( DOXYGEN_FOUND AND NOT VSP_NO_DOC )
    CONFIGURE_FILE(
        ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in
        ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile @ONLY
    )
    CONFIGURE_FILE(
        ${CMAKE_CURRENT_SOURCE_DIR}/APIReadme.md.in
        ${CMAKE_CURRENT_BINARY_DIR}/APIReadme.md @ONLY
    )
    ADD_CUSTOM_TARGET( doc
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating API documentation with Doxygen" VERBATIM
    )
ENDIF()


CONFIGURE_FILE(
      ${VSP_SOURCE_DIR}/vsp/main.h.in
      ${VSP_BINARY_DIR}/main.h
)
INCLUDE_DIRECTORIES( ${VSP_BINARY_DIR} )

INCLUDE( extLibraryFind )

# Let the sources see VSP_NO_GRAPHICS too, not only the CMake scripts.
IF( VSP_NO_GRAPHICS )
	ADD_COMPILE_DEFINITIONS( VSP_NO_GRAPHICS )
ENDIF()

ADD_SUBDIRECTORY( external )

IF( NOT VSP_NO_GRAPHICS )
	SET ( GUI_AND_DRAW_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/gui_and_draw )
	ADD_SUBDIRECTORY( vsp_text )
	ADD_SUBDIRECTORY( vsp_graphic )
ENDIF()

SET(GEOM_API_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/geom_api)
SET(UTIL_API_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/util_api)
ADD_SUBDIRECTORY( util_api )

MESSAGE( STATUS "UTIL_API_INCLUDE_DIR = ${UTIL_API_INCLUDE_DIR}")


ADD_SUBDIRECTORY( util )
ADD_SUBDIRECTORY( xmlvsp )
ADD_SUBDIRECTORY( geom_core )
ADD_SUBDIRECTORY( cfd_mesh )

IF( NOT VSP_NO_GRAPHICS )
	ADD_SUBDIRECTORY( gui_and_draw )
ENDIF()

ADD_SUBDIRECTORY( geom_api )

IF("${CMAKE_SYSTEM}" MATCHES "Linux")
    SET( LINUX_LIBS
        pthread
    )
ELSE()
    SET ( LINUX_LIBS )
ENDIF()

SET( VSP_COMMON_LIBRARIES
    cfd_mesh
    xmlvsp
    sixseries
    util
    util_api
    tritri
    robust
    wavedragEL
    stb_image
    ${LINUX_LIBS}
    ${ANGELSCRIPT_LIBRARIES}
    ${CPPTEST_LIBRARIES}
    ${LIBXML2_LIBRARIES}
    ${WINSOCK_LIBRARIES}
    ${CMINPACK_LIBRARIES}
    ${STEPCODE_LIBRARIES}
    ${LIBIGES_LIBRARIES}
    ${TRIANGLE_LIBRARIES}
    ${DELABELLA_LIBRARIES}
    ${CLIPPER2_LIBRARIES}
    OpenABF::OpenABF
)

SET( VSP_LIBRARIES_API_FIRST
    geom_api
    geom_core
    ${VSP_COMMON_LIBRARIES}
)

SET( VSP_LIBRARIES_CORE_FIRST
    geom_core
    geom_api
    ${VSP_COMMON_LIBRARIES}
)

SET( VSP_JUST_G_LIBRARIES
    gui_interface_g
    gui_and_draw
    vsp_graphic
    vsp_text
    dejavu
    stb_truetype
    ${GL2PS_LIBRARIES}
    ${EXPRPARSE_LIBRARY}
    cartesian
    ${GLEW_LIBRARY}
    fltk::gl
    fltk::images
    ${OPENGL_LIBRARIES}
    ${OPENAXIS_LIBRARIES}
    ${SPNAVDEV_LIBRARIES}
)

SET( VSP_G_LIBRARIES_API_FIRST
    geom_api_g
    geom_core
    ${VSP_JUST_G_LIBRARIES}
    ${VSP_COMMON_LIBRARIES}
)

SET( VSP_G_LIBRARIES_CORE_FIRST
    geom_core
    geom_api_g
    ${VSP_JUST_G_LIBRARIES}
    ${VSP_COMMON_LIBRARIES}
)

ADD_SUBDIRECTORY( vsp )

set(IS_NUMPY_FOUND FALSE)

IF( NOT VSP_NO_API_WRAPPERS )
    FIND_PACKAGE( SWIG )

    IF( SWIG_FOUND )
        INCLUDE( ${SWIG_USE_FILE})
    ELSE( SWIG_FOUND )
        MESSAGE( "SWIG not found, skipping API configurations" )
    ENDIF( SWIG_FOUND )



    IF( SWIG_FOUND )
        # Find Python with CMake's FindPython3.  To choose an installation, set
        # Python3_EXECUTABLE or Python3_ROOT_DIR (actions/setup-python sets the
        # latter).  The older PYTHON_EXECUTABLE, PYTHON_LIBRARY and
        # PYTHON_INCLUDE_DIR hints are still honored.  Otherwise the Python on the
        # PATH is preferred over macOS frameworks and the Windows registry.
        IF( PYTHON_EXECUTABLE AND NOT Python3_EXECUTABLE )
            SET( Python3_EXECUTABLE ${PYTHON_EXECUTABLE} )
        ENDIF()
        IF( PYTHON_LIBRARY AND NOT Python3_LIBRARY )
            SET( Python3_LIBRARY ${PYTHON_LIBRARY} )
        ENDIF()
        IF( PYTHON_INCLUDE_DIR AND NOT Python3_INCLUDE_DIR )
            SET( Python3_INCLUDE_DIR ${PYTHON_INCLUDE_DIR} )
        ENDIF()
        IF( NOT DEFINED Python3_FIND_FRAMEWORK )
            SET( Python3_FIND_FRAMEWORK LAST )
        ENDIF()
        IF( NOT DEFINED Python3_FIND_REGISTRY )
            SET( Python3_FIND_REGISTRY LAST )
        ENDIF()

        FIND_PACKAGE( Python3 COMPONENTS Interpreter Development )

        # Variables used by the rest of the build.
        IF( Python3_FOUND )
            SET( PYTHONLIBS_FOUND TRUE )
            SET( PYTHON_EXECUTABLE ${Python3_EXECUTABLE} )
            SET( PYTHON_INCLUDE_DIR ${Python3_INCLUDE_DIRS} )
            SET( PYTHON_INCLUDE_PATH ${Python3_INCLUDE_DIRS} )
            SET( PYTHON_LIBRARY ${Python3_LIBRARIES} )
            SET( PYTHON_LIBRARIES ${Python3_LIBRARIES} )
            SET( PYTHON_VERSION ${Python3_VERSION} )
        ENDIF()

        if ( PYTHONLIBS_FOUND )
            execute_process(
                COMMAND ${PYTHON_EXECUTABLE} -c "import numpy"
                RESULT_VARIABLE EXIT_NUMPY
            )

            if ( ${EXIT_NUMPY} EQUAL 0 )
                set(IS_NUMPY_FOUND TRUE)
            endif( ${EXIT_NUMPY} EQUAL 0 )

            if ( IS_NUMPY_FOUND)
                INCLUDE( CreateVirtualEnvironment )
                ADD_SUBDIRECTORY( python_api )
            ELSE( IS_NUMPY_FOUND )
                MESSAGE( STATUS "Numpy not found, Python API will not be compiled" )
            ENDIF( IS_NUMPY_FOUND )
        ELSE(PYTHONLIBS_FOUND)
            MESSAGE( STATUS "Python not found, API will not be compiled" )
        ENDIF( PYTHONLIBS_FOUND )

        # Note that for the MATLAB API to be built successfully, the unreleased
        # MATLAB branch of SWIG must be compiled first. CMAKE must then be pointed
        # the executable using the SWIG_EXECUTABLE entry. Last, MATLAB must be
        # installed. Note, this has only been tested on 64 Bit Windows, so additional
        # modifications may be required for other operating systems. If you find this
        # to be the case, please consider contributing findings to the public repository.

        IF( VSP_ENABLE_MATLAB_API )
            FIND_PACKAGE( Matlab REQUIRED MX_LIBRARY )

            IF(MATLAB_FOUND)
                ADD_SUBDIRECTORY( matlab_api )
            ELSE(MATLAB_FOUND)
                MESSAGE("MATLAB not found... MATLAB API will NOT be built.")
            ENDIF(MATLAB_FOUND)
        ENDIF()

    ENDIF( SWIG_FOUND )
ENDIF( NOT VSP_NO_API_WRAPPERS )

IF( VSP_COPY_API )
    ADD_CUSTOM_TARGET( copy_api ALL
        COMMENT "Copying API files."
    )

    SET( VSP_API_DIR ${CMAKE_BINARY_DIR}/api )
    SET( VSP_LIB )
    FOREACH( T IN ITEMS ${VSP_LIBRARIES_API_FIRST} )
        string( COMPARE EQUAL "${T}" "OpenABF::OpenABF" isOpenABF )
        string( COMPARE EQUAL "${T}" "pthread" ispthread )

        if ( isOpenABF )
            # Header only, do nothing.
        ELSEIF( ispthread )
            # System library.  Do nothing.
        ELSEIF( TARGET ${T} )
            GET_TARGET_PROPERTY( T_PATH ${T} BINARY_DIR )
            SET( T_FILE ${T_PATH}/lib${T}.a )

            GET_FILENAME_COMPONENT( T_FNAME ${T_FILE} NAME )

            ADD_CUSTOM_COMMAND( TARGET copy_api POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                ${T_FILE}
                ${VSP_API_DIR}/lib/${T_FNAME}
            )

            ADD_DEPENDENCIES( copy_api ${T} )

            LIST( APPEND VSP_LIB ${VSP_API_DIR}/lib/lib${T}.a )
        ELSE()
            GET_FILENAME_COMPONENT( T_FNAME ${T} NAME )

            ADD_CUSTOM_COMMAND( TARGET copy_api POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                ${T}
                ${VSP_API_DIR}/lib/${T_FNAME}
            )

            LIST( APPEND VSP_LIB ${VSP_API_DIR}/lib/${T_FNAME} )
        ENDIF()
    ENDFOREACH()

    STRING( REPLACE ";" "\n" VSP_LIB_SPLIT "${VSP_LIB}" )
    STRING( APPEND VSP_LIB_SPLIT "\n" )

    FILE( GENERATE OUTPUT ${VSP_API_DIR}/liblist.txt CONTENT "${VSP_LIB_SPLIT}" )

    FILE( GLOB API_INCLUDES
        ${GEOM_API_INCLUDE_DIR}/*.h
        ${UTIL_API_INCLUDE_DIR}/*.h
    )

    FOREACH( H IN ITEMS ${API_INCLUDES} )
        GET_FILENAME_COMPONENT( H_FNAME  ${H} NAME )

        ADD_CUSTOM_COMMAND( TARGET copy_api POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy
                ${H}
                ${VSP_API_DIR}/include/${H_FNAME}
        )
    ENDFOREACH()
ENDIF()

IF( NOT VSP_NO_VSPAERO )
    ADD_SUBDIRECTORY( vsp_aero )
ENDIF()

IF( NOT VSP_NO_HELP )
    ADD_SUBDIRECTORY( help )
ENDIF()

# INCLUDE( IdentifyLibs )  # Debugging to confirm which libraries are set.

SET( CPACK_PACKAGE_NAME OpenVSP )
SET( CPACK_PACKAGE_VERSION_MAJOR ${VSPVER_MAJOR} )
SET( CPACK_PACKAGE_VERSION_MINOR ${VSPVER_MINOR} )
SET( CPACK_PACKAGE_VERSION_PATCH ${VSPVER_PATCH} )
SET( CPACK_PACKAGE_DESCRIPTION "Parametric aircraft geometry tool" )
SET( CPACK_PACKAGE_HOMEPAGE_URL "http://www.openvsp.org" )

IF ( NOT DEFINED VSP_CPACK_GEN )
  SET( VSP_CPACK_GEN ZIP )
ENDIF()

IF ( ${VSP_CPACK_GEN} STREQUAL ZIP )
  SET( CPACK_GENERATOR ZIP )
ELSEIF ( ${VSP_CPACK_GEN} STREQUAL DEB )
  SET( CPACK_GENERATOR ${VSP_CPACK_GEN} )
  SET( CPACK_DEB_PACKAGE_NAME openvsp )
  SET( CPACK_DEBIAN_PACKAGE_MAINTAINER "Rob McDonald <rob.a.mcdonald@gmail.com>" )
  SET( CPACK_DEBIAN_PACKAGE_SECTION "science" )
  SET( CPACK_DEBIAN_PACKAGE_PRIORITY "optional" )
  SET( CPACK_DEBIAN_PACKAGE_HOMEPAGE ${CPACK_PACKAGE_HOMEPAGE_URL} )
  SET( CPACK_DEBIAN_PACKAGE_DESCRIPTION ${CPACK_PACKAGE_DESCRIPTION} )
  SET( CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON )  # Use dh_shlibs to generate required shared libraries/dependencies automatically
  SET( CPACK_DEBIAN_PACKAGE_GENERATE_SHLIBS ON )
  SET( CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA "${VSP_SOURCE_DIR}/cmake/postinst;${VSP_SOURCE_DIR}/cmake/postrm")
  IF( NOT DEFINED CPACK_PACKAGING_INSTALL_PREFIX )
    SET( CPACK_PACKAGING_INSTALL_PREFIX /opt/OpenVSP )
  ENDIF()
  SET( CPACK_STRIP_FILES true )
  SET( CMAKE_INSTALL_SO_NO_EXE false )
ELSEIF ( ${VSP_CPACK_GEN} STREQUAL RPM )
  SET( CPACK_GENERATOR ${VSP_CPACK_GEN} )
  IF( NOT DEFINED CPACK_PACKAGING_INSTALL_PREFIX )
    SET( CPACK_PACKAGING_INSTALL_PREFIX /opt/OpenVSP )
  ENDIF()
  SET( CPACK_STRIP_FILES true )
ELSEIF ( ${VSP_CPACK_GEN} STREQUAL BUNDLE )
  IF( NOT APPLE )
    MESSAGE( FATAL_ERROR "BUNDLE packaging is only supported on macOS" )
  ENDIF()

  SET( CPACK_GENERATOR Bundle )

  CONFIGURE_FILE( ${VSP_SOURCE_DIR}/cmake/Info.plist.in
                  ${CMAKE_CURRENT_BINARY_DIR}/Info.plist @ONLY )

  SET( CPACK_BUNDLE_NAME "OpenVSP" )
  SET( CPACK_BUNDLE_PLIST ${CMAKE_CURRENT_BINARY_DIR}/Info.plist )
  SET( LAUNCHER_SRC ${VSP_SOURCE_DIR}/cmake/OpenVSP-launcher.m )
  SET( LAUNCHER_BIN ${CMAKE_CURRENT_BINARY_DIR}/OpenVSP-launcher )

  ADD_CUSTOM_COMMAND(
    OUTPUT ${LAUNCHER_BIN}
    COMMAND /usr/bin/clang -framework Cocoa -fobjc-arc -O2
            -o ${LAUNCHER_BIN} ${LAUNCHER_SRC}
    DEPENDS ${LAUNCHER_SRC}
    COMMENT "Compiling OpenVSP macOS launcher"
  )

  ADD_CUSTOM_TARGET( openvsp_launcher ALL DEPENDS ${LAUNCHER_BIN} )

  SET( CPACK_BUNDLE_STARTUP_COMMAND ${LAUNCHER_BIN} )

  # Generate .icns from vspIcon.png using sips and iconutil
  SET( ICON_SRC ${VSP_SOURCE_DIR}/../vspIcon.png )
  SET( ICONSET_DIR ${CMAKE_CURRENT_BINARY_DIR}/OpenVSP.iconset )
  SET( ICNS_OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/OpenVSP.icns )

  FILE( MAKE_DIRECTORY ${ICONSET_DIR} )

  SET( ICON_SIZES 16 32 128 256 512 )
  SET( SIPS_COMMANDS )
  FOREACH( SIZE ${ICON_SIZES} )
    LIST( APPEND SIPS_COMMANDS
      COMMAND sips -z ${SIZE} ${SIZE} ${ICON_SRC} --out ${ICONSET_DIR}/icon_${SIZE}x${SIZE}.png )
  ENDFOREACH()
  # @2x variants
  SET( ICON_SIZES_2X 16 32 128 256 )
  FOREACH( SIZE ${ICON_SIZES_2X} )
    MATH( EXPR DOUBLE "${SIZE} * 2" )
    LIST( APPEND SIPS_COMMANDS
      COMMAND sips -z ${DOUBLE} ${DOUBLE} ${ICON_SRC} --out ${ICONSET_DIR}/icon_${SIZE}x${SIZE}@2x.png )
  ENDFOREACH()
  # 512@2x (1024px, upscaled from 400px source)
  LIST( APPEND SIPS_COMMANDS
    COMMAND sips -z 1024 1024 ${ICON_SRC} --out ${ICONSET_DIR}/icon_512x512@2x.png )

  ADD_CUSTOM_COMMAND(
    OUTPUT ${ICNS_OUTPUT}
    ${SIPS_COMMANDS}
    COMMAND iconutil -c icns ${ICONSET_DIR} -o ${ICNS_OUTPUT}
    DEPENDS ${ICON_SRC}
    COMMENT "Generating OpenVSP.icns from vspIcon.png"
  )

  ADD_CUSTOM_TARGET( openvsp_icns ALL DEPENDS ${ICNS_OUTPUT} )

  SET( CPACK_BUNDLE_ICON ${ICNS_OUTPUT} )

  # Without a signature over the whole bundle, the launcher's own linker signature
  # does not cover the bundle's resources, and Gatekeeper calls a downloaded copy
  # damaged.  Sign it ad hoc unless a certificate is given.
  IF( NOT CPACK_BUNDLE_APPLE_CERT_APP )
    SET( CPACK_BUNDLE_APPLE_CERT_APP "-" )
  ENDIF()
ENDIF()

IF( APPLE )
     SET( CPACK_SYSTEM_NAME MacOS )
ENDIF( APPLE )

INCLUDE( CPack )

INSTALL( DIRECTORY ../examples/airfoil/ DESTINATION airfoil )
INSTALL( DIRECTORY ../examples/CCE/ DESTINATION CCE )
INSTALL( DIRECTORY ../examples/CustomScripts/ DESTINATION CustomScripts )
INSTALL( DIRECTORY ../examples/matlab/ DESTINATION matlab )
INSTALL( DIRECTORY ../examples/scripts/ DESTINATION scripts )
INSTALL( DIRECTORY ../examples/textures/ DESTINATION textures )
INSTALL( DIRECTORY ../examples/vspaero_ex/ DESTINATION vspaero_ex )
INSTALL( FILES ../LICENSE DESTINATION . )
INSTALL( FILES ../THIRD_PARTY.md DESTINATION licenses )
# Notices for the code in external.
INSTALL( FILES external/GeometricTools/GeometricTools/LICENSE DESTINATION licenses/GeometricTools )
INSTALL( FILES external/libigl/libigl/LICENSE.MPL2 external/libigl/LICENSE.svd3x3 DESTINATION licenses/libigl )
INSTALL( FILES external/nanoflann/COPYING DESTINATION licenses/nanoflann )
INSTALL( FILES external/pcg-cpp/LICENSE-MIT.txt DESTINATION licenses/pcg-cpp )
INSTALL( FILES external/sixseries/Notice.txt DESTINATION licenses/f2c )
INSTALL( FILES external/tinydir/COPYING DESTINATION licenses/tinydir )
IF( NOT VSP_NO_GRAPHICS )
    INSTALL( FILES external/cartesian/COPYING DESTINATION licenses/cartesian )
    INSTALL( FILES external/dejavu/LICENSE DESTINATION licenses/dejavu )
ENDIF()
# Notices for the libraries linked into OpenVSP.  A library of the system's has no source directory here.
MACRO( INSTALL_LIBRARY_LICENSE NAME SOURCE_DIR )
    IF( NOT "${SOURCE_DIR}" STREQUAL "" )
        FOREACH( LICENSE_FILE ${ARGN} )
            INSTALL( FILES "${SOURCE_DIR}/${LICENSE_FILE}" DESTINATION licenses/${NAME} )
        ENDFOREACH()
    ENDIF()
ENDMACRO()
INSTALL_LIBRARY_LICENSE( angelscript "${ANGELSCRIPT_SOURCE_DIR}" LICENSE.md )
INSTALL_LIBRARY_LICENSE( clipper2 "${CLIPPER2_SOURCE_DIR}" LICENSE )
INSTALL_LIBRARY_LICENSE( cminpack "${CMINPACK_SOURCE_DIR}" CopyrightMINPACK.txt )
INSTALL_LIBRARY_LICENSE( code-eli "${CODEELI_SOURCE_DIR}" LICENSE.txt )
INSTALL_LIBRARY_LICENSE( delabella "${DELABELLA_SOURCE_DIR}" LICENSE )
INSTALL_LIBRARY_LICENSE( eigen "${EIGEN_SOURCE_DIR}" COPYING.README COPYING.MPL2 COPYING.BSD COPYING.APACHE COPYING.MINPACK )
INSTALL_LIBRARY_LICENSE( libiges "${LIBIGES_SOURCE_DIR}" LICENSE )
INSTALL_LIBRARY_LICENSE( libxml2 "${LIBXML2_SOURCE_DIR}" Copyright )
INSTALL_LIBRARY_LICENSE( openabf "${OPENABF_SOURCE_DIR}" LICENSE NOTICE )
INSTALL_LIBRARY_LICENSE( stepcode "${STEPCODE_SOURCE_DIR}" COPYING )
INSTALL_LIBRARY_LICENSE( triangle "${TRIANGLE_SOURCE_DIR}" LICENSE )
IF( NOT VSP_NO_GRAPHICS )
    INSTALL_LIBRARY_LICENSE( exprparse "${EXPRPARSE_SOURCE_DIR}" LICENSE )
    INSTALL_LIBRARY_LICENSE( fltk "${FLTK_SOURCE_DIR}" COPYING )
    INSTALL_LIBRARY_LICENSE( gl2ps "${GL2PS_SOURCE_DIR}" COPYING.GL2PS )
    INSTALL_LIBRARY_LICENSE( glew "${GLEW_SOURCE_DIR}" LICENSE.txt )
    INSTALL_LIBRARY_LICENSE( glm "${GLM_SOURCE_DIR}" copying.txt )
ENDIF()
IF( VSP_ENABLE_OPENAXIS AND NOT VSP_NO_GRAPHICS )
    # Notices for the device support linked into OpenVSP.
    INSTALL( FILES ${OPENAXIS_SOURCE_DIR}/LICENSE DESTINATION licenses/openaxis )
    INSTALL( FILES ${OPENAXIS_SOURCE_DIR}/LEGAL.md DESTINATION licenses/openaxis )
    INSTALL( FILES ${OPENAXIS_SOURCE_DIR}/cpp/third_party/ixwebsocket/LICENSE.txt DESTINATION licenses/ixwebsocket )
    INSTALL( FILES ${NLOHMANN_JSON_SOURCE_DIR}/LICENSE.MIT DESTINATION licenses/nlohmann_json )
    IF( NOT WIN32 )
        INSTALL( FILES ${LIBRESSL_SOURCE_DIR}/COPYING DESTINATION licenses/libressl )
    ENDIF()
ENDIF()
IF( VSP_ENABLE_SPNAVDEV AND NOT VSP_NO_GRAPHICS )
    INSTALL( FILES ${SPNAVDEV_SOURCE_DIR}/COPYING DESTINATION licenses/libspnavdev )
    INSTALL( FILES ${HIDAPI_SOURCE_DIR}/LICENSE.txt ${HIDAPI_SOURCE_DIR}/LICENSE-bsd.txt DESTINATION licenses/hidapi )
    IF( CMAKE_SYSTEM_NAME STREQUAL "Linux" )
        # The udev rule that lets users read a SpaceMouse, and a script that installs it.  The
        # DEB's postinst installs the rule itself.  Copied beside vsp in the build tree too.
        INSTALL( FILES udev/70-openvsp-spacemouse.rules DESTINATION udev )
        INSTALL( PROGRAMS udev/install_spacemouse_rule.sh DESTINATION udev )
        FILE( COPY udev DESTINATION ${VSP_BINARY_DIR}/vsp )
    ENDIF()
ENDIF()
INSTALL( FILES ../README.md DESTINATION . )
INSTALL( FILES ../CHANGELOG.md DESTINATION . )
INSTALL( FILES ../vspIcon.png DESTINATION .)

# Potentially redundant, but needed if src is used as project root.
INCLUDE( CTest )
ADD_SUBDIRECTORY( test )
