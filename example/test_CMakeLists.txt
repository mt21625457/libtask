CMAKE_MINIMUM_REQUIRED(VERSION 3.10)

PROJECT(co_task_tests)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler flags
if (CMAKE_SYSTEM_NAME MATCHES "Darwin")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20")
elseif (CMAKE_SYSTEM_NAME MATCHES "Linux")
    SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -std=c++20 -stdlib=libc++ -Wl,-rpath=../lib -Wno-unused-command-line-argument")
endif ()

# Debug and Release options
SET(CMAKE_CXX_FLAGS_DEBUG "-O0 -g -ggdb -fno-limit-debug-info")
SET(CMAKE_CXX_FLAGS_RELEASE "-O2")

find_package(Threads REQUIRED)
find_package(Boost REQUIRED)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${Boost_INCLUDE_DIRS}
)

# Add error handling test executable
ADD_EXECUTABLE(error_handling_test error_handling_test.cpp)
TARGET_INCLUDE_DIRECTORIES(error_handling_test
    PUBLIC ${Boost_INCLUDE_DIRS}
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../include
)
TARGET_LINK_LIBRARIES(error_handling_test
    PUBLIC ${Boost_LIBRARIES}
    PUBLIC pthread
)

# Add scheduler test executable if it exists
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/scheduler_test.cpp")
    ADD_EXECUTABLE(scheduler_test scheduler_test.cpp)
    TARGET_INCLUDE_DIRECTORIES(scheduler_test
        PUBLIC ${Boost_INCLUDE_DIRS}
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../include
    )
    TARGET_LINK_LIBRARIES(scheduler_test
        PUBLIC ${Boost_LIBRARIES}
        PUBLIC pthread
    )
endif()