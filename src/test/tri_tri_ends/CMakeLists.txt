CMAKE_MINIMUM_REQUIRED(VERSION 3.24)

INCLUDE_DIRECTORIES(
    ${CPPTEST_INCLUDE_DIRS}
    ${TRITRI_INCLUDE_DIR}
    ${ROBUST_INCLUDE_DIR}
)

ADD_EXECUTABLE( tri_tri_ends_test
    tri_tri_ends_test.cpp
)

TARGET_LINK_LIBRARIES( tri_tri_ends_test
    tritri
    robust
    ${CPPTEST_LIBRARIES}
)

ADD_TEST( NAME TriTriEnds COMMAND $<TARGET_FILE:tri_tri_ends_test> )
