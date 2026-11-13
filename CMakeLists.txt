cmake_minimum_required(VERSION 3.21)
project(MediQueue VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

option(MEDIQUEUE_BUILD_SERVER "Build the Crow HTTP server" ON)
if(MEDIQUEUE_BUILD_SERVER)
  find_package(Crow CONFIG REQUIRED)
  add_executable(mediqueue
    backend/main.cpp
    backend/database.cpp
    backend/patient.cpp
    backend/doctor.cpp
    backend/queue_manager.cpp
    backend/auth.cpp
  )
  target_include_directories(mediqueue PRIVATE backend)
  target_link_libraries(mediqueue PRIVATE Crow::Crow SQLite::SQLite3 OpenSSL::Crypto Threads::Threads ws2_32 mswsock)
  target_compile_definitions(mediqueue PRIVATE MEDIQUEUE_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\")
  if(MSVC)
    target_compile_options(mediqueue PRIVATE /W4 /permissive- /EHsc)
  else()
    target_compile_options(mediqueue PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()

include(CTest)
if(BUILD_TESTING)
  add_executable(mediqueue_tests
    tests/core_tests.cpp
    backend/database.cpp
    backend/patient.cpp
    backend/doctor.cpp
    backend/queue_manager.cpp
    backend/auth.cpp
  )
  target_include_directories(mediqueue_tests PRIVATE backend)
  target_compile_definitions(mediqueue_tests PRIVATE MEDIQUEUE_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\")
  target_link_libraries(mediqueue_tests PRIVATE SQLite::SQLite3 OpenSSL::Crypto Threads::Threads)
  if(MSVC)
    target_compile_options(mediqueue_tests PRIVATE /W4 /permissive- /EHsc)
  else()
    target_compile_options(mediqueue_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME mediqueue_core COMMAND mediqueue_tests)
endif()

file(COPY frontend DESTINATION ${CMAKE_BINARY_DIR})
file(COPY database DESTINATION ${CMAKE_BINARY_DIR})
