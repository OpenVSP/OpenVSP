CMAKE_MINIMUM_REQUIRED(VERSION 3.24)

INCLUDE_DIRECTORIES(
    ${CPPTEST_INCLUDE_DIRS}
    ${NANOFLANN_INCLUDE_DIR}
    ${UTIL_INCLUDE_DIR}
    ${UTIL_API_INCLUDE_DIR}
    ${CodeEli_INCLUDE_DIRS}
)

ADD_EXECUTABLE( coincident_pnts_test
    coincident_pnts_test.cpp
)

TARGET_LINK_LIBRARIES( coincident_pnts_test
    util
    util_api
    ${CPPTEST_LIBRARIES}
    ${STEPCODE_LIBRARIES}
    ${LIBIGES_LIBRARIES}
    ${CMINPACK_LIBRARIES}
    ${LIBXML2_LIBRARIES}
    robust
)

ADD_TEST( NAME CoincidentPnts COMMAND $<TARGET_FILE:coincident_pnts_test> )
