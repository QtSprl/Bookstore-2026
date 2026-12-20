cmake_minimum_required(VERSION 3.16)

project(Bookstore)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(code
    src/main.cpp
    src/bookstore.cpp
    src/parser.cpp
    src/account.cpp
    src/book.cpp
    src/journal.cpp
)