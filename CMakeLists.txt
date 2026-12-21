cmake_minimum_required(VERSION 3.20)

project(http_server VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_COMPILER g++-14)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

function(http_server_configure_target target_name usage_requirement)
    target_compile_features(${target_name} ${usage_requirement} cxx_std_23)
    target_include_directories(${target_name} ${usage_requirement}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )

    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target_name} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Werror
            -Wconversion
        )
    endif()
endfunction()


add_executable(http_server
    src/main.cpp
    src/Server.cpp
    src/app/Buffer.cpp
    src/app/Connection.cpp
    src/app/Epoll.cpp
    src/app/Listener.cpp
    src/app/Socket.cpp
    src/http/Header.cpp
    src/http/Parser.cpp
    src/http/Request.cpp
    src/http/Response.cpp
    src/http/Serializer.cpp
    src/http/Session.cpp
    src/net/Router.cpp
)

http_server_configure_target(http_server PRIVATE)

include(CTest)
if(BUILD_TESTING)
    add_executable(parser_tests
        tests/Parser.cpp
        src/app/Buffer.cpp
        src/http/Parser.cpp
        src/http/Request.cpp
    )
    http_server_configure_target(parser_tests PRIVATE)
    add_test(NAME parser COMMAND parser_tests)
endif()
