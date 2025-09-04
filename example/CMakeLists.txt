CMAKE_MINIMUM_REQUIRED(VERSION 3.5)

PROJECT(example)

# 编译器选项 可以通过环境变量导入也可以cmake传入
SET(CMAKE_C_COMPILER ${CC})
SET(CMAKE_CXX_COMPILER ${CXX})

SET(BUILD_TARGET UniDESStorage)

set(GIT_EXECUTABLE /usr/bin/git)

execute_process(COMMAND
  "${GIT_EXECUTABLE}" log -1 --format=%ad --date=local
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE GIT_COMMIT_DATE
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)

execute_process(COMMAND
  "${GIT_EXECUTABLE}" rev-parse HEAD
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE GIT_COMMIT_SUBJECT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)

string(TIMESTAMP DESSTORAGE_BUILD_TIME)
message(STATUS "DESSTORAGE_BUILD_TIME:           ${DESSTORAGE_BUILD_TIME}")


configure_file("${CMAKE_CURRENT_SOURCE_DIR}/src/Version.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/src/Version.cpp" @ONLY)

#CXXflasg设置
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (CMAKE_SYSTEM_NAME MATCHES "Darwin")
	SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20")
	SET(CMAKE_PREFIX_PATH /Users/yangjianbo/usr/lib/cmake)

elseif (CMAKE_SYSTEM_NAME MATCHES "Linux")
	SET(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -std=c++20 -stdlib=libc++ -Wl,-rpath=../lib -Wno-unused-command-line-argument")
	SET(CMAKE_PREFIX_PATH  "${MLIBS_PREFIX_PATH}/lib/cmake")
	message(STATUS "CMAKE_PREFIX_PATH:     ${CMAKE_PREFIX_PATH}")
endif ()

# debug 和 release 选项
# SET(CMAKE_CXX_FLAGS_DEBUG   "-O0 -Wall -Wno-unused-command-line-argument -Wno-unknown-pragmas -g -ggdb -fsanitize=address -fno-omit-frame-pointer")
# SET(CMAKE_CXX_FLAGS_RELEASE "-O2 -Wall -Wno-unused-command-line-argument -Wno-unknown-pragmas ")
# add_link_options("-fuse-ld=lld")
SET(CMAKE_CXX_FLAGS_DEBUG "-O0  -g -ggdb -fno-limit-debug-info")
SET(CMAKE_CXX_FLAGS_RELEASE "-O2 ")

find_package(Threads REQUIRED)

ADD_SUBDIRECTORY(src/protos)

set(protobuf_MODULE_COMPATIBLE TRUE)

find_package(Protobuf CONFIG REQUIRED)

set(_PROTOBUF_LIBPROTOBUF protobuf::libprotobuf)
set(_REFLECTION gRPC::grpc++_reflection)
if (CMAKE_CROSSCOMPILING)
	find_program(_PROTOBUF_PROTOC protoc)
else ()
	set(_PROTOBUF_PROTOC $<TARGET_FILE:protobuf::protoc>)
endif ()

# Find gRPC installation
# Looks for gRPCConfig.cmake file installed by gRPC's cmake installation.

find_package(gRPC CONFIG REQUIRED)
set(_GRPC_GRPCPP gRPC::grpc++)
if (CMAKE_CROSSCOMPILING)
	find_program(_GRPC_CPP_PLUGIN_EXECUTABLE grpc_cpp_plugin)
else ()
	set(_GRPC_CPP_PLUGIN_EXECUTABLE $<TARGET_FILE:gRPC::grpc_cpp_plugin>)
endif ()

find_program(_PROTOBUF_PROTOC protoc)


#find_package(ZLIB REQUIRED)
find_package(Boost REQUIRED COMPONENTS filesystem container)
find_package(absl CONFIG REQUIRED)
find_package(Protobuf CONFIG REQUIRED)
find_package(gRPC CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(leveldb CONFIG REQUIRED)
find_package(ZeroMQ REQUIRED)

message(STATUS "Using absl      ${absl_VERSION}")
message(STATUS "Using Boost     ${Boost_VERSION}")
message(STATUS "Using protobuf  ${Protobuf_VERSION}")
message(STATUS "Using gRPC      ${gRPC_VERSION}")
message(STATUS "Using fmt       ${fmt_VERSION}")

LINK_DIRECTORIES(
	${MLIBS_PREFIX_PATH}/lib
)

set(SRC_MAIN
	src/main.cpp
	src/DESStorage.hpp
	src/DESStorage.cpp
	src/operation_method.hpp
	src/operation_method.cpp
	src/service_manage.hpp
	src/service_manage.cpp
	src/working_environment.hpp
	src/working_environment.cpp
	src/operation_handler.hpp
	src/operation_handler.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/src/Version.cpp
	src/Version.hpp
	)


SET(SRC_BACKUP
	src/backup/file_record.hpp
	src/backup/file_record.cpp
	src/backup/policy.hpp
	src/backup/policy.cpp
	src/backup/fbackup.hpp
	src/backup/fbackup.cpp
	src/backup/storage.hpp
	src/backup/storage.cpp
	src/ec/error_code.hpp
	src/ec/error_code.cpp
	src/backup/fclean.cpp
	src/backup/fclean.cpp
	)

SET(SRC_LE
	src/le/error_code.hpp
	src/le/error_code.cpp
	src/le/event_processing.hpp
	src/le/event_processing.cpp
	src/le/fanotify_event.hpp
	src/le/fanotify_event.cpp
	src/le/filesystem_event_impl.hpp
	src/le/filesystem_event_impl.cpp
	src/le/landing_encryption_interface.hpp
	src/le/landing_encryption_policy.hpp
	src/le/landing_encryption_policy.cpp
	src/le/landing_encryption.hpp
	src/le/landing_encryption.cpp
	src/le/zeromq_sub_event.hpp
	src/le/zeromq_sub_event.cpp
	)

SET(SRC_DB
	src/db/KvDB.hpp
	src/db/KvDB.cpp
	src/db/table_sql.hpp
	src/db/database.hpp
	src/db/database.cpp
	src/db/backup_operation_sqlite.hpp
	src/db/backup_operation_sqlite.cpp
	src/db/encrypt_file_operation_sqlite.hpp
	src/db/encrypt_file_operation_sqlite.cpp
	src/db/filemonitor_operation_sqlite.hpp
	src/db/filemonitor_operation_sqlite.cpp
	src/db/encrypt_file_operation_sqlite.cpp
	src/db/encrypt_file_operation_sqlite.hpp
	src/db/dev_operation_sqlite.cpp
	src/db/dev_operation_sqlite.hpp
	src/db/process_monitor_sqlite.cpp
	src/db/process_monitor_sqlite.hpp
	src/db/policy_operation_sqlite.cpp
	src/db/policy_operation_sqlite.hpp
	)

SET(SRC_SERVER
	src/server/grpc_service.hpp
	src/server/grpc_service.cpp
	src/server/async_server.hpp
	src/server/async_server.cpp
	src/server/backup_service.hpp
	src/server/backup_service.cpp
	src/server/pub_mq_service.hpp
	src/server/pub_mq_service.cpp
	src/server/audit_mq_service.hpp
	src/server/audit_mq_service.cpp
	src/server/sub_mq_service.hpp
	src/server/sub_mq_service.cpp
	src/server/zmq_server.hpp
	src/server/zmq_server.cpp
	src/server/dev_sub_service.hpp
	src/server/dev_sub_service.cpp
	src/server/audit_client.hpp
	src/server/audit_client.cpp
	)

SET(SRC_DATA_ANA
	src/data_analysis/data_analysis.cpp
	src/data_analysis/data_analysis.hpp
	src/data_analysis/uni_message_base.h
	src/data_analysis/uni_message_base.cpp
	src/data_analysis/uni_core_error.cpp
	src/data_analysis/uni_core_error.h
	src/data_analysis/uni_core_global.h
	src/data_analysis/uni_docsafe_policy.hpp
	src/data_analysis/uni_docsafe_policy.cpp
)

SET(SRC_DRIVER
	src/driver/kdriver.hpp
	src/driver/kdriver.cpp
	src/driver/kevent_open_handler.hpp
	src/driver/kevent_open_handler.cpp
	)

SET(SRC_HTTP
	src/http/http_server.hpp
	src/http/http_server.cpp
	)


SET(SRC_EVENT
	src/driver/kopen_event.hpp
	)

SET(SRC_JSON
	src/nlohmann/json.hpp
	src/nlohmann/json_fwd.hpp
	)

SET(SRC_SQLITE
	src/sqlite/sqlite3.h
	src/sqlite/sqlite3.c
	src/sqlite/Assertion.h
	src/sqlite/Backup.cpp
	src/sqlite/Backup.h
	src/sqlite/Column.cpp
	src/sqlite/Column.h
	src/sqlite/Database.cpp
	src/sqlite/Database.h
	src/sqlite/Exception.cpp
	src/sqlite/Exception.h
	src/sqlite/ExecuteMany.h
	src/sqlite/Savepoint.cpp
	src/sqlite/Savepoint.h
	src/sqlite/SQLiteCpp.h
	src/sqlite/Statement.cpp
	src/sqlite/Statement.h
	src/sqlite/Transaction.cpp
	src/sqlite/Transaction.h
	src/sqlite/Utils.h
	src/sqlite/VariadicBind.h
	)

SET(SRC_UTIL
	src/util/base_logger.hpp
	src/util/logger.hpp
	src/util/util.hpp
	src/util/util.cpp
	src/util/filesystem.hpp
	src/util/filesystem.cpp
	src/util/cmdline.h
	src/util/fanotify.hpp
	src/util/fanotify.cpp
	src/util/task_pool.hpp
	src/util/filesystem_event.hpp
	)

SET(SRC_SYS
	src/sys/system.hpp
	src/sys/system.cpp
	)


SET(SRC_POLICY 
	src/policy/des_policy.cpp
	src/policy/des_policy.hpp
	src/policy/encrypt.c
	src/policy/encrypt.h
	src/policy/mefs_key.h
	src/policy/mefs_sm4.c
	src/policy/mefs_sm4.h
)

SET(SRC_UWEBSOCKETS
	src/uWebSockets/uSockets/crypto/openssl.c
	src/uWebSockets/uSockets/crypto/sni_tree.cpp

	src/uWebSockets/uSockets/eventing/asio.cpp
	src/uWebSockets/uSockets/eventing/epoll_kqueue.c
	src/uWebSockets/uSockets/eventing/libuv.c
	src/uWebSockets/uSockets/eventing/gcd.c

	src/uWebSockets/uSockets/bsd.c
	src/uWebSockets/uSockets/context.c
	src/uWebSockets/uSockets/loop.c
	src/uWebSockets/uSockets/quic.c
	src/uWebSockets/uSockets/socket.c
	src/uWebSockets/uSockets/udp.c
)

SET(SRC_VERSION5
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPApproval.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPApproval.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDocSafe.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDocSafe.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerMain.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerMain.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyBase.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyBase.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPBasic.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPBasic.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPHardware.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPHardware.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPHostInfo.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPHostInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyEncry.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyEncry.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyGlobal.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyGlobal.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyNAC.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyNAC.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniAgentMain.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniAgentMain.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerT.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerT.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerR.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerR.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyMD5Mgr.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyMD5Mgr.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerRemote.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerRemote.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerD.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPUniServerD.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPEInfo.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPEInfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicySoftWareMall.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicySoftWareMall.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPXGet.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPXGet.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/UniARC_PortalClient.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/UniARC_PortalClient.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDLPKeywordDefine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDLPKeywordDefine.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDLPKeywordMatcher.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDLPKeywordMatcher.h
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDLPKeywordReport.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Version5Protocol/LVPPolicyDLPKeywordReport.h
)

LIST(APPEND DESSTORAGE_SRC
	${SRC_MAIN}
	${SRC_BACKUP}
	${SRC_DB}
	${SRC_JSON}
	${SRC_SQLITE}
	${SRC_UTIL}
	${SRC_SERVER}
	${SRC_DATA_ANA}
	${SRC_POLICY}
	${SRC_VERSION5}
	${SRC_SYS}
	${SRC_HTTP}
	${SRC_UWEBSOCKETS}
	${SRC_LE}
	)

include_directories(
	third_party/AsyncGrpc/inc
	${CMAKE_CURRENT_SOURCE_DIR}/third_party/AsyncGrpc/inc
	third_party/DESSharedMemory/src
	third_party/BlowSnow/source
	third_party/Version5Protocol
	${ZeroMQ_INCLUDE_DIRS}
	${CMAKE_CURRENT_SOURCE_DIR}/src
	third_party/libtask/include
)

link_directories(
	${MLIBS_PREFIX_PATH}/lib
)

# Add scheduler test executable
ADD_EXECUTABLE(scheduler_test scheduler_test.cpp)
TARGET_INCLUDE_DIRECTORIES(scheduler_test
    PUBLIC ${Boost_INCLUDE_DIRS}
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../include
)
TARGET_LINK_LIBRARIES(scheduler_test
    PUBLIC ${Boost_LIBRARIES}
    PUBLIC pthread
)
SET_PROPERTY(TARGET scheduler_test PROPERTY COMPILE_OPTIONS -std=c++20)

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
SET_PROPERTY(TARGET error_handling_test PROPERTY COMPILE_OPTIONS -std=c++20)

# Add context test executable
ADD_EXECUTABLE(context_test context_test.cpp)
TARGET_INCLUDE_DIRECTORIES(context_test
    PUBLIC ${Boost_INCLUDE_DIRS}
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../include
)
TARGET_LINK_LIBRARIES(context_test
    PUBLIC ${Boost_LIBRARIES}
    PUBLIC pthread
)
SET_PROPERTY(TARGET context_test PROPERTY COMPILE_OPTIONS -std=c++20)

ADD_EXECUTABLE(${BUILD_TARGET} ${DESSTORAGE_SRC})

SET_PROPERTY(TARGET ${BUILD_TARGET} PROPERTY COMPILE_OPTIONS -DHUAA_CCINFO_ONLY_READ
    -DUAA_DC_SOURCE_LINK -DUNIARC_OTHER_EXE -DUNIARC_SOURCE_LINK -DHUTIL_SOURCE_LINK -DHUTIL_NO_ICE_LIB -DMOZART_SERIES)

TARGET_INCLUDE_DIRECTORIES(${BUILD_TARGET}
	PUBLIC ${Boost_INCLUDE_DIRS}   #boost  include目录
	)

TARGET_LINK_LIBRARIES(${BUILD_TARGET}
	PUBLIC ${absl_LIBRARIES}
	PUBLIC ${Boost_LIBRARIES}
	PUBLIC ${_GRPC_GRPCPP}
	PUBLIC ${fmt_LIBRARIES}
	PUBLIC ${_PROTOBUF_LIBPROTOBUF}
	PUBLIC pthread
	PUBLIC leveldb::leveldb
	PUBLIC fmt::fmt
	PUBLIC dl DESStorageGrpcService
	PUBLIC ${ZeroMQ_STATIC_LIBRARY}
	PUBLIC  blowsnow
	)
